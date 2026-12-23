#include <sourcemeta/one/build.h>

#include <algorithm> // std::ranges::sort, std::ranges::all_of, std::ranges::any_of, std::ranges::none_of, std::max
#include <cassert>   // assert
#include <cstdint>   // std::size_t, std::uint32_t
#include <filesystem>    // std::filesystem::path, std::filesystem::exists
#include <span>          // std::span
#include <string>        // std::string
#include <string_view>   // std::string_view
#include <system_error>  // std::error_code
#include <unordered_map> // std::unordered_map
#include <unordered_set> // std::unordered_set
#include <vector>        // std::vector

namespace sourcemeta::one {

static constexpr std::array<std::string_view, 1> UNNAMESPACED{
    {std::string_view{}}};

static auto make_base_string(const std::string &output,
                             const std::string_view directory,
                             const std::string_view view,
                             const std::string &relative_path,
                             const std::string_view sentinel) -> std::string {
  std::string result;
  result.reserve(output.size() + directory.size() + view.size() +
                 relative_path.size() + sentinel.size() + 16);
  result += output;
  result += '/';
  result += directory;
  if (!view.empty()) {
    result += '/';
    result += view;
  }
  result += '/';
  result += relative_path;
  result += '/';
  result += sentinel;
  return result;
}

static auto append_filename(const std::string_view base, const char *filename)
    -> std::string {
  std::string result;
  result.reserve(base.size() + std::char_traits<char>::length(filename) + 1);
  result += base;
  result += '/';
  result += filename;
  return result;
}

static auto global_rule_dependencies(const GlobalRule &rule,
                                     const std::filesystem::path &output)
    -> BuildPlan::Action::Dependencies {
  BuildPlan::Action::Dependencies dependencies;
  dependencies.reserve(rule.dependency_count);
  for (std::uint8_t dependency_index{0};
       dependency_index < rule.dependency_count; dependency_index++) {
    const auto &dependency{rule.dependencies[dependency_index]};
    switch (dependency.source) {
      case DependencySource::GlobalOutput:
        dependencies.push_back(output / dependency.filename);
        break;
      case DependencySource::Base:
      case DependencySource::ExternalSource:
      case DependencySource::DeclaringLeaves:
        break;
    }
  }

  return dependencies;
}

static auto global_token(const GlobalRule &rule,
                         const std::span<const std::string_view> tokens)
    -> std::string_view {
  return rule.token == GLOBAL_NO_TOKEN ? std::string_view{}
                                       : tokens[rule.token];
}

static auto
missing_independent_global_wave(const std::vector<bool> &missing_globals,
                                std::span<const GlobalRule> global_rules,
                                const std::filesystem::path &output,
                                const std::span<const std::string_view> tokens)
    -> std::vector<BuildPlan::Action> {
  std::vector<BuildPlan::Action> wave;
  for (std::size_t index{0}; index < global_rules.size(); index++) {
    const auto &rule{global_rules[index]};
    if (!missing_globals[index] ||
        rule.trigger == GlobalTrigger::OnModeChange ||
        rule.dependency_count > 0) {
      continue;
    }

    wave.push_back({.type = rule.action,
                    .destination = output / rule.filename,
                    .dependencies = {},
                    .data = global_token(rule, tokens)});
  }

  return wave;
}

static auto
missing_mode_global_wave(const std::vector<bool> &missing_globals,
                         std::span<const GlobalRule> global_rules,
                         const std::filesystem::path &output,
                         const std::span<const std::string_view> tokens)
    -> std::vector<BuildPlan::Action> {
  std::vector<BuildPlan::Action> wave;
  for (std::size_t index{0}; index < global_rules.size(); index++) {
    const auto &rule{global_rules[index]};
    if (!missing_globals[index] ||
        rule.trigger != GlobalTrigger::OnModeChange) {
      continue;
    }

    wave.push_back({.type = rule.action,
                    .destination = output / rule.filename,
                    .dependencies = global_rule_dependencies(rule, output),
                    .data = global_token(rule, tokens)});
  }

  return wave;
}

// Whether a global reads what an earlier wave of the plan writes or removes
static auto reads_rewritten_global(
    const GlobalRule &rule, const std::filesystem::path &output,
    const std::span<const std::vector<BuildPlan::Action>> earlier_waves)
    -> bool {
  for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
    const auto &dependency{rule.dependencies[index]};
    if (dependency.source != DependencySource::GlobalOutput) {
      continue;
    }

    const auto path{output / dependency.filename};
    for (const auto &wave : earlier_waves) {
      if (std::ranges::any_of(wave,
                              [&path](const BuildPlan::Action &action) -> bool {
                                return action.destination == path;
                              })) {
        return true;
      }
    }
  }

  return false;
}

// The globals reading another global that this plan owes a write, which is all
// of them on a full rebuild, and otherwise those missing and those reading a
// global an earlier wave rewrites
static auto dependent_global_wave(
    const std::vector<bool> &missing_globals, const bool everything,
    std::span<const GlobalRule> global_rules,
    const std::filesystem::path &output,
    const std::span<const std::string_view> tokens,
    const std::span<const std::vector<BuildPlan::Action>> earlier_waves)
    -> std::vector<BuildPlan::Action> {
  std::vector<BuildPlan::Action> wave;
  for (std::size_t index{0}; index < global_rules.size(); index++) {
    const auto &rule{global_rules[index]};
    if (rule.trigger != GlobalTrigger::FullRebuild ||
        rule.dependency_count == 0) {
      continue;
    }

    if (!everything && !missing_globals[index] &&
        !reads_rewritten_global(rule, output, earlier_waves)) {
      continue;
    }

    wave.push_back({.type = rule.action,
                    .destination = output / rule.filename,
                    .dependencies = global_rule_dependencies(rule, output),
                    .data = global_token(rule, tokens)});
  }

  return wave;
}

// Whether a view holds anything at all beneath a directory. A listing exists
// for a directory a view can see into and for no other, so a wholly governed
// one disappears because it is empty rather than because it is governed, and a
// mixed one survives holding the part that is visible
static auto
holds_visible_leaf(const std::vector<std::filesystem::path> &relative_paths,
                   const std::filesystem::path &directory,
                   const std::size_t view, const ViewFilter &visible) -> bool {
  const auto is_root{directory == "."};
  for (const auto &leaf : relative_paths) {
    if (!visible(view, leaf.native())) {
      continue;
    }

    if (is_root) {
      return true;
    }

    for (auto current{leaf.parent_path()}; !current.empty();
         current = current.parent_path()) {
      if (current == directory) {
        return true;
      }

      if (current.parent_path() == current) {
        break;
      }
    }
  }

  return false;
}

struct Target {
  BuildPlan::Action::Type action;
  std::vector<std::string> dependencies;
  std::string_view data;
  std::string_view view;
};

using TargetMap = std::unordered_map<std::string, Target>;

static auto declare_target(TargetMap &targets, BuildPlan::Action::Type action,
                           std::string destination,
                           std::vector<std::string> dependencies,
                           const std::string_view data = {},
                           const std::string_view view = {}) -> void {
  auto iterator{targets.try_emplace(std::move(destination)).first};
  iterator->second = Target{.action = action,
                            .dependencies = std::move(dependencies),
                            .data = data,
                            .view = view};
}

static auto
declare_target_direct(TargetMap &targets, BuildPlan::Action::Type action,
                      std::string destination, const std::string_view data = {},
                      const std::string_view view = {}) -> Target & {
  auto iterator{targets.try_emplace(std::move(destination)).first};
  iterator->second.action = action;
  iterator->second.dependencies.clear();
  iterator->second.data = data;
  iterator->second.view = view;
  return iterator->second;
}

// Whether a leaf leaves out a rule that only the leaves selecting it get
static auto is_deselected(const LeafRule &rule, const std::uint32_t selected)
    -> bool {
  return rule.gate == TargetGate::IfSelected &&
         (selected & (std::uint32_t{1} << rule.selector)) == 0;
}

// Which kinds of leaf hold the artifact a listing is built from, as a bit per
// kind. Asked of the rules rather than of one of them, since an artifact two
// kinds share is written by a rule per kind
static auto container_target_kinds(std::span<const LeafRule> rules)
    -> std::uint32_t {
  std::uint32_t result{0};
  for (const auto &rule : rules) {
    if (rule.container_target) {
      result |= std::uint32_t{1} << rule.kind;
    }
  }

  return result;
}

static auto holds_kind(const std::uint32_t kinds, const LeafClass kind)
    -> bool {
  return (kinds & (std::uint32_t{1} << kind)) != 0;
}

// The rule a leaf of the given kind derives its reverse edges by, or nothing at
// all for a kind no rule derives any for. Asked per leaf rather than once,
// since an artifact two kinds share is written by a rule per kind and what
// those differ in is the action writing it
static auto combine_only_rule(std::span<const LeafRule> rules,
                              const LeafClass kind) -> const LeafRule * {
  for (const auto &rule : rules) {
    if (rule.combine_only && rule.kind == kind) {
      return &rule;
    }
  }

  return nullptr;
}

// What one tree holds for one leaf in one of its views. Called once per tree
// and once per view within a namespaced one, so a rule is reached exactly where
// its own tree is being planned and the trees are independent of each other
static auto declare_leaf_targets(
    TargetMap &targets, std::span<const std::string_view> bases,
    const std::string &output_string, const std::string &source_string,
    const std::uint32_t selected, const LeafClass kind,
    const BuildPlan::Type build_type, const BuildPlan::Type full_mode,
    const std::string_view uri, const BuildPhase phase,
    std::span<const LeafRule> leaf_rules,
    const std::string_view identity_directory, const std::string_view sentinel,
    const std::span<const std::filesystem::path *const> declaring_leaves,
    const std::string_view view, const std::size_t tree) -> void {
  for (std::size_t index{0}; index < leaf_rules.size(); index++) {
    const auto &rule{leaf_rules[index]};

    if (rule.base != tree) {
      continue;
    }

    if (rule.kind != kind) {
      continue;
    }

    if (is_deselected(rule, selected)) {
      continue;
    }

    if (rule.gate == TargetGate::OnlyInFullMode && build_type != full_mode) {
      continue;
    }

    if (rule.combine_only && phase == BuildPhase::Produce) {
      continue;
    }

    const auto base{bases[rule.base]};
    auto &target{declare_target_direct(
        targets, rule.action, append_filename(base, rule.filename), uri, view)};
    target.dependencies.reserve(rule.dependency_count);
    for (std::uint8_t dependency_index{0};
         dependency_index < rule.dependency_count; dependency_index++) {
      const auto &dependency{rule.dependencies[dependency_index]};
      switch (dependency.source) {
        case DependencySource::Base:
          target.dependencies.push_back(
              append_filename(bases[dependency.base], dependency.filename));
          break;
        case DependencySource::GlobalOutput:
          target.dependencies.push_back(
              append_filename(output_string, dependency.filename));
          break;
        case DependencySource::ExternalSource:
          target.dependencies.push_back(source_string);
          break;
        case DependencySource::DeclaringLeaves:
          // What a declaration says is the same whoever asks, so every view
          // reads every one of them, including those it cannot see
          for (const auto *dependent : declaring_leaves) {
            target.dependencies.push_back(append_filename(
                make_base_string(output_string, identity_directory, {},
                                 dependent->native(), sentinel),
                dependency.filename));
          }
          break;
      }
    }
  }
}

static auto
compute_wave(const std::string &path, const TargetMap &targets,
             const std::unordered_set<std::string> &dirty_set,
             std::unordered_map<std::string_view, std::size_t> &cache)
    -> std::size_t {
  const std::string_view path_view{path};
  const auto cached{cache.find(path_view)};
  if (cached != cache.end()) {
    return cached->second;
  }

  cache[path_view] = 0;

  const auto target_match{targets.find(path)};
  if (target_match == targets.end()) {
    return 0;
  }

  std::size_t max_dependency_wave{0};
  for (const auto &dependency : target_match->second.dependencies) {
    if (dirty_set.contains(dependency)) {
      const auto dependency_wave{
          compute_wave(dependency, targets, dirty_set, cache)};
      max_dependency_wave = std::max(dependency_wave + 1, max_dependency_wave);
    }
  }

  cache[path_view] = max_dependency_wave;
  return max_dependency_wave;
}

static auto collect_affected_directories(
    const std::filesystem::path &identity_path,
    const std::vector<std::filesystem::path> &affected_relative_paths)
    -> std::vector<std::filesystem::path> {
  std::unordered_set<std::string> directory_set;
  directory_set.insert(identity_path.string());

  for (const auto &relative_path : affected_relative_paths) {
    auto current{(identity_path / relative_path).parent_path()};
    while (current != identity_path) {
      directory_set.insert(current.string());
      current = current.parent_path();
    }
  }

  std::vector<std::filesystem::path> result;
  result.reserve(directory_set.size());
  for (const auto &entry : directory_set) {
    result.emplace_back(entry);
  }

  std::ranges::sort(
      result,
      [](const std::filesystem::path &left,
         const std::filesystem::path &right) -> bool {
        const auto left_depth{std::distance(left.begin(), left.end())};
        const auto right_depth{std::distance(right.begin(), right.end())};
        if (left_depth == right_depth) {
          return left < right;
        }

        return left_depth > right_depth;
      });

  return result;
}

// Which other leaves a leaf's recorded dependencies reach, named by the
// relative path each of them is served under
static auto cross_leaf_references(const BuildState::Entry *state_entry,
                                  const std::string_view owner_base,
                                  const std::string &identity_prefix,
                                  const std::string &sentinel_separator)
    -> std::unordered_set<std::string> {
  std::unordered_set<std::string> result;
  if (state_entry == nullptr) {
    return result;
  }

  for (const auto &dependency : state_entry->dependencies) {
    const auto &dependency_path{dependency.native()};
    if (!dependency_path.starts_with(identity_prefix)) {
      continue;
    }

    const auto sentinel_position{dependency_path.find(sentinel_separator)};
    if (sentinel_position == std::string::npos) {
      continue;
    }

    const auto relative{dependency_path.substr(
        identity_prefix.size(), sentinel_position - identity_prefix.size())};
    if (relative != owner_base) {
      result.insert(std::string{relative});
    }
  }

  return result;
}

struct ActiveLeaf {
  std::string_view uri;
  const LeafView *info;
  // Every tree's bases for this leaf, laid out in tree order, and within a
  // namespaced tree in view order. One run rather than one per tree, so that a
  // leaf costs one allocation however many trees describe it. A base is empty
  // where the view it belongs to does not hold the leaf
  std::vector<std::string> bases;
  std::string root_path;
};

// What a phase of the plan is settled against, which is every input the build
// was handed plus the few values a phase would otherwise derive again
struct DeltaScope {
  BuildPlan::Type build_type;
  const BuildState &entries;
  const std::filesystem::path &output;
  const LeafSet &leaves;
  std::span<const LeafRule> leaf_rules;
  std::span<const DirectoryRule> directories;
  const ViewFilter &visible;
  std::string_view sentinel;
  // The tree a leaf is identified by, which is the frame every key is read
  // against and the one the container hierarchy is composed in
  std::size_t identity_tree{0};
  std::string_view identity_directory;
  // The views each tree holds, one entry per tree. A tree that is not
  // namespaced holds one whose name is nothing, which is the same shape as a
  // tree holding one answer per caller, so every tree is iterated alike
  std::vector<std::span<const std::string_view>> tree_views;
  // Where each tree's run begins in a leaf's bases, and in the roots below.
  // One more entry than there are trees, so the last names the end
  std::vector<std::uint32_t> base_offsets;
  std::string sentinel_separator;
  std::string dependencies_suffix;
  std::string output_string;
  std::string identity_prefix;
  // What every tree's artifacts share, one per tree, since the views of a
  // namespaced tree sit underneath it
  std::vector<std::string> tree_prefixes;
  std::size_t owner_start;
  // What each tree holds only in the full mode, one entry per tree, since a
  // filename names an artifact only within the tree it is written into
  std::vector<std::unordered_set<std::string_view>> mode_only_filenames{};
  // Settled once the produce phase is the one being planned, as the combine
  // phase answers before any of it is worth deriving
  bool is_full{false};
  BuildPlan::Type full_mode{};
  std::span<const ContainerRule> container_rules{};
  std::span<const GlobalRule> global_rules{};
  const BuildLimits *limits{nullptr};
  const DeltaRuleIndices *indices{nullptr};
  LeafArtifacts artifacts{};
  std::uint32_t metadata_kinds{0};
  // The root of the identity tree, which is what a relative path is composed
  // against and what the container hierarchy is read back relative to
  std::filesystem::path identity_path{};
  // Every tree's roots, laid out exactly as a leaf's bases are
  std::vector<std::filesystem::path> tree_paths{};
  BuildPhase phase{};
  std::span<const std::string_view> tokens{};
  BuildPlan::Action::Type remove_action{};
  std::vector<bool> missing_globals{};
  bool has_missing_globals{false};
};

// What the globals tracking a token ask of the plan. Each is written while its
// token is set and disposed of once it is not, so what the output holds answers
// to the token rather than to the state
struct TokenGlobals {
  std::vector<BuildPlan::Action> writes;
  std::vector<BuildPlan::Action> removals;

  [[nodiscard]] auto empty() const -> bool {
    return this->writes.empty() && this->removals.empty();
  }
};

static auto settle_token_globals(const DeltaScope &scope) -> TokenGlobals {
  TokenGlobals result;
  for (const auto &rule : scope.global_rules) {
    if (rule.trigger != GlobalTrigger::OnTokenPresence) {
      continue;
    }

    auto destination{scope.output / rule.filename};
    const auto token{global_token(rule, scope.tokens)};
    if (!token.empty()) {
      result.writes.push_back(
          {.type = rule.action,
           .destination = std::move(destination),
           .dependencies = global_rule_dependencies(rule, scope.output),
           .data = token});
    } else if (scope.entries.contains(destination.native())) {
      result.removals.push_back({.type = scope.remove_action,
                                 .destination = std::move(destination),
                                 .dependencies = {},
                                 .data = {}});
    }
  }

  return result;
}

// Which tree a path belongs to and the leaf it describes. A path outside every
// tree describes no leaf, which is what an empty relative path says
struct PathOwner {
  std::size_t tree{0};
  std::string_view relative_path;
  std::string_view filename;
};

// How many bases one tree holds, which is one for a tree holding a single
// answer and one per view for a namespaced one
static auto tree_width(const DeltaScope &scope, const std::size_t tree)
    -> std::size_t {
  return scope.base_offsets[tree + 1] - scope.base_offsets[tree];
}

// One tree's bases for a leaf, in view order
static auto tree_bases(const DeltaScope &scope, const ActiveLeaf &leaf,
                       const std::size_t tree) -> std::span<const std::string> {
  return std::span<const std::string>{leaf.bases}.subspan(
      scope.base_offsets[tree], tree_width(scope, tree));
}

// The root one tree holds for one of its views
static auto tree_path(const DeltaScope &scope, const std::size_t tree,
                      const std::size_t view) -> const std::filesystem::path & {
  return scope.tree_paths[scope.base_offsets[tree] + view];
}

// Which of a tree's views answers for the view being planned. A tree holding
// one answer holds it for every caller, so it answers with its only base
static auto tree_view_index(const DeltaScope &scope, const std::size_t tree,
                            const std::size_t view) -> std::size_t {
  return scope.directories[tree].namespaced ? view : 0;
}

static auto split_path_owner(const DeltaScope &scope,
                             const std::string_view path) -> PathOwner {
  for (std::size_t tree{0}; tree < scope.tree_prefixes.size(); tree++) {
    const auto &prefix{scope.tree_prefixes[tree]};
    if (!path.starts_with(prefix)) {
      continue;
    }

    auto rest{path.substr(prefix.size())};
    // The segment naming the view sits between the tree and the leaf, so
    // stepping over it is what leaves the relative path a leaf occupies in
    // every view rather than one prefixed by the view it was found in
    if (scope.directories[tree].namespaced) {
      const auto separator{rest.find('/')};
      if (separator == std::string_view::npos) {
        return {};
      }

      rest = rest.substr(separator + 1);
    }

    const auto sentinel{rest.find(scope.sentinel_separator)};
    if (sentinel == std::string_view::npos) {
      return {};
    }

    return {.tree = tree,
            .relative_path = rest.substr(0, sentinel),
            .filename =
                rest.substr(sentinel + scope.sentinel_separator.size())};
  }

  return {};
}

// Whether a recorded key is an artifact only the full mode writes
static auto is_mode_only_artifact(const DeltaScope &scope,
                                  const std::string_view key) -> bool {
  const auto last_slash{key.rfind('/')};
  if (last_slash == std::string_view::npos) {
    return false;
  }

  const auto filename{key.substr(last_slash + 1)};
  for (std::size_t tree{0}; tree < scope.tree_prefixes.size(); tree++) {
    if (key.starts_with(scope.tree_prefixes[tree])) {
      return scope.mode_only_filenames[tree].contains(filename);
    }
  }

  return false;
}

// The wave that answers for every leaf a changed leaf is reached from,
// which is what a combine rule reads rather than the leaf it sits on
static auto
settle_dependents_wave(const DeltaScope &scope,
                       const std::unordered_set<std::string> &affected_leaves,
                       BuildPlan &plan) -> void {
  std::unordered_map<std::string, std::vector<std::string>>
      reverse_dependency_index;
  for (const auto dependency_key : scope.entries.keys()) {
    if (!dependency_key.ends_with(scope.dependencies_suffix)) {
      continue;
    }

    const auto *dependency_entry{scope.entries.entry(dependency_key)};
    if (dependency_entry == nullptr) {
      continue;
    }

    for (const auto &dependency : dependency_entry->dependencies) {
      const auto &dependency_path{dependency.native()};
      if (!dependency_path.starts_with(scope.identity_prefix)) {
        continue;
      }

      const auto sentinel_position{
          dependency_path.find(scope.sentinel_separator, scope.owner_start)};
      if (sentinel_position == std::string::npos) {
        continue;
      }

      auto referenced_leaf{dependency_path.substr(
          scope.owner_start, sentinel_position - scope.owner_start)};
      if (affected_leaves.contains(referenced_leaf)) {
        reverse_dependency_index[std::move(referenced_leaf)].emplace_back(
            dependency_key);
      }
    }
  }

  for (auto &[leaf, dependency_keys] : reverse_dependency_index) {
    std::ranges::sort(dependency_keys);
    const auto [first, last] = std::ranges::unique(dependency_keys);
    dependency_keys.erase(first, last);
  }

  std::vector<BuildPlan::Action> dependents_wave;
  for (const auto &[uri, info] : scope.leaves) {
    const auto *rule{combine_only_rule(scope.leaf_rules, info.kind)};
    if (rule == nullptr) {
      continue;
    }

    const auto &dependents_rule{*rule};
    const auto destination_tree{std::size_t{dependents_rule.base}};
    const auto namespaced{scope.directories[destination_tree].namespaced};
    const auto destination_directory{scope.directories[destination_tree].name};
    const auto destination_views{scope.tree_views[destination_tree]};

    const auto &relative_string{info.relative_path->native()};
    if (!affected_leaves.contains(relative_string)) {
      continue;
    }

    for (std::size_t view{0}; view < destination_views.size(); view++) {
      if (namespaced && !scope.visible(view, relative_string)) {
        continue;
      }

      auto destination_base{make_base_string(
          scope.output_string, destination_directory, destination_views[view],
          relative_string, scope.sentinel)};
      auto destination{std::filesystem::path{
          append_filename(destination_base, dependents_rule.filename)}};

      BuildPlan::Action::Dependencies action_dependencies;
      const auto reverse_iterator{
          reverse_dependency_index.find(relative_string)};
      if (reverse_iterator != reverse_dependency_index.end()) {
        action_dependencies.reserve(reverse_iterator->second.size());
        for (const auto &dependency_key : reverse_iterator->second) {
          // A view is told who points at something out of what it holds, so
          // a referrer it is without contributes nothing here. Choosing the
          // inputs is what leaves the handler with nothing to decide
          const auto referrer_sentinel{
              dependency_key.find(scope.sentinel_separator, scope.owner_start)};
          if (namespaced && referrer_sentinel != std::string::npos &&
              !scope.visible(view,
                             dependency_key.substr(scope.owner_start,
                                                   referrer_sentinel -
                                                       scope.owner_start))) {
            continue;
          }

          action_dependencies.emplace_back(dependency_key);
        }
      }

      // What this reads beyond the graph it is derived from, named by the
      // rule rather than assumed here, and last so that whatever walks the
      // graph reaches the same entries it always did
      for (std::uint8_t index{0}; index < dependents_rule.dependency_count;
           index++) {
        const auto &dependency{dependents_rule.dependencies[index]};
        if (dependency.source == DependencySource::GlobalOutput) {
          action_dependencies.emplace_back(scope.output / dependency.filename);
        }
      }

      dependents_wave.push_back({.type = dependents_rule.action,
                                 .destination = std::move(destination),
                                 .dependencies = std::move(action_dependencies),
                                 .data = uri,
                                 .view = destination_views[view]});
    }
  }

  std::ranges::sort(dependents_wave,
                    [](const BuildPlan::Action &left,
                       const BuildPlan::Action &right) -> bool {
                      return left.destination < right.destination;
                    });
  plan.size = dependents_wave.size();
  plan.waves.push_back(std::move(dependents_wave));
}

// Whether every edge a leaf records into another leaf lands in the tree leaves
// are identified by, which is the only tree the graph between leaves is read
// from. An edge anywhere else would be dropped without a word
[[maybe_unused]] static auto
edges_stay_in_identity_tree(const DeltaScope &scope,
                            const BuildState::Entry &entry,
                            const std::string_view owner_base) -> bool {
  return std::ranges::all_of(
      entry.dependencies,
      [&scope, owner_base](const std::filesystem::path &dependency) -> bool {
        const auto owner{split_path_owner(scope, dependency.native())};
        return owner.relative_path.empty() ||
               owner.tree == scope.identity_tree ||
               owner.relative_path == owner_base;
      });
}

// The combine phase settles one wave, over the rules that read what other
// leaves produced rather than what their own leaf holds
static auto settle_combine_plan(const DeltaScope &scope) -> BuildPlan {
  std::unordered_set<std::string> affected_leaves;
  for (const auto key : scope.entries.keys()) {
    if (!key.ends_with(scope.dependencies_suffix)) {
      continue;
    }

    if (!scope.entries.committed_this_run(key)) {
      continue;
    }

    const auto *new_entry{scope.entries.entry(key)};
    const auto *old_entry{scope.entries.previous_entry(key)};

    const auto owner_sentinel{
        key.find(scope.sentinel_separator, scope.owner_start)};
    if (owner_sentinel == std::string_view::npos) {
      continue;
    }

    const auto owner_base{
        key.substr(scope.owner_start, owner_sentinel - scope.owner_start)};
    assert(new_entry == nullptr ||
           edges_stay_in_identity_tree(scope, *new_entry, owner_base));
    const auto old_references{cross_leaf_references(old_entry, owner_base,
                                                    scope.identity_prefix,
                                                    scope.sentinel_separator)};
    const auto new_references{cross_leaf_references(new_entry, owner_base,
                                                    scope.identity_prefix,
                                                    scope.sentinel_separator)};

    for (const auto &reference : new_references) {
      if (!old_references.contains(reference)) {
        affected_leaves.insert(reference);
      }
    }

    for (const auto &reference : old_references) {
      if (!new_references.contains(reference)) {
        affected_leaves.insert(reference);
      }
    }

    if (old_entry == nullptr) {
      affected_leaves.insert(std::string{owner_base});
    }
  }

  for (const auto &deleted_key : scope.entries.forgotten_keys()) {
    if (!deleted_key.ends_with(scope.dependencies_suffix)) {
      continue;
    }

    if (!deleted_key.starts_with(scope.identity_prefix)) {
      continue;
    }

    const auto *old_entry{scope.entries.forgotten_entry(deleted_key)};
    if (old_entry == nullptr) {
      continue;
    }

    const auto owner_sentinel{
        deleted_key.find(scope.sentinel_separator, scope.owner_start)};
    if (owner_sentinel == std::string::npos) {
      continue;
    }

    const auto owner_base{deleted_key.substr(
        scope.owner_start, owner_sentinel - scope.owner_start)};
    for (const auto &reference :
         cross_leaf_references(old_entry, owner_base, scope.identity_prefix,
                               scope.sentinel_separator)) {
      affected_leaves.insert(reference);
    }
  }

  BuildPlan plan;
  plan.output = scope.output;
  plan.type = scope.build_type;

  {
    // A view that appeared since the last build holds no artifact for any
    // leaf, and the graph it would be derived from did not move, so nothing
    // above notices it. The same is true of a view that keeps its name but
    // widens, since a leaf it could not reach before arrives with no
    // artifact behind it either
    for (const auto &[uri, info] : scope.leaves) {
      const auto *missing_rule{combine_only_rule(scope.leaf_rules, info.kind)};
      // A tree holding one answer gains nothing from a view arriving, so only
      // a rule writing into a namespaced tree can be behind one
      if (missing_rule == nullptr ||
          !scope.directories[missing_rule->base].namespaced) {
        continue;
      }

      const auto &relative_string{info.relative_path->native()};
      if (affected_leaves.contains(relative_string)) {
        continue;
      }

      const auto tree{std::size_t{missing_rule->base}};
      for (std::size_t view{0}; view < scope.tree_views[tree].size(); view++) {
        if (scope.visible(view, relative_string) &&
            !scope.entries.contains(append_filename(
                make_base_string(scope.output.native(),
                                 scope.directories[tree].name,
                                 scope.tree_views[tree][view], relative_string,
                                 scope.sentinel),
                missing_rule->filename))) {
          affected_leaves.insert(relative_string);
          break;
        }
      }
    }
  }

  if (!affected_leaves.empty()) {
    settle_dependents_wave(scope, affected_leaves, plan);
  }

  return plan;
}

// The root of the tree the listing is written into, for the view being planned
static auto listing_path(const DeltaScope &scope, const std::size_t view)
    -> const std::filesystem::path & {
  const auto listing_tree{
      std::size_t{scope.container_rules[scope.indices->container_list].base}};
  return tree_path(scope, listing_tree,
                   tree_view_index(scope, listing_tree, view));
}

// What one view of one directory asks of the plan
static auto declare_container_view(
    const DeltaScope &scope, const ContainerRule &rule, std::size_t view,
    const std::filesystem::path &directory, const std::string &relative,
    bool is_root_directory,
    const std::vector<std::filesystem::path> &affected_directories,
    const std::vector<std::filesystem::path> &all_directories,
    const std::vector<std::filesystem::path> &all_relative_paths,
    const std::vector<LeafClass> &all_relative_kinds, TargetMap &targets,
    std::unordered_set<std::string> &dirty_set) -> void {
  if (rule.scope == ContainerScope::RootOnlyOnce && view != 0) {
    return;
  }

  // A tree holding one answer holds it for every caller, so what it lists is
  // never narrowed to what one view can see
  const auto filtered{scope.directories[rule.base].namespaced};

  // The root answers every view, since a caller shown nothing is still
  // shown that, beside whatever refuses them
  if (filtered && !is_root_directory &&
      !holds_visible_leaf(all_relative_paths, relative, view, scope.visible)) {
    return;
  }

  const auto &container_path{tree_path(scope, rule.base, view)};
  auto destination{(container_path / relative / scope.sentinel / rule.filename)
                       .lexically_normal()
                       .string()};

  std::vector<std::string> rule_dependencies;
  std::size_t global_dependency_count{0};

  for (std::uint8_t dependency_index{0};
       dependency_index < rule.dependency_count; dependency_index++) {
    const auto &dependency{rule.dependencies[dependency_index]};
    switch (dependency.kind) {
      case ContainerDependencyKind::LeafMetadata:
        for (std::size_t leaf_index{0}; leaf_index < all_relative_paths.size();
             leaf_index++) {
          const auto &leaf_relative{all_relative_paths[leaf_index]};
          // A listing is built from what its view holds, so a leaf the
          // view is without is not read here either. Naming one anyway
          // would have this wait on something nothing produces, and so
          // would naming a leaf of a kind no rule describes
          if ((filtered && !scope.visible(view, leaf_relative.native())) ||
              !holds_kind(scope.metadata_kinds,
                          all_relative_kinds[leaf_index])) {
            continue;
          }

          if (leaf_relative.parent_path() == relative ||
              (is_root_directory && !leaf_relative.has_parent_path())) {
            // A container built from what its leaves hold needs a rule writing
            // that, which a rule set declaring this dependency has to carry
            assert(scope.indices->metadata != MISSING_RULE);
            const auto &metadata_rule{
                scope.leaf_rules[scope.indices->metadata]};
            const auto metadata_tree{std::size_t{metadata_rule.base}};
            rule_dependencies.push_back(append_filename(
                make_base_string(
                    scope.output_string, scope.directories[metadata_tree].name,
                    scope.tree_views[metadata_tree][tree_view_index(
                        scope, metadata_tree, view)],
                    leaf_relative.native(), scope.sentinel),
                metadata_rule.filename));
          }
        }
        break;
      case ContainerDependencyKind::ChildContainers:
        assert(scope.indices->container_list != MISSING_RULE);
        for (const auto &other_directory : affected_directories) {
          auto other_relative{
              other_directory.lexically_relative(scope.identity_path)};
          if (other_relative == relative) {
            continue;
          }

          auto other_parent{other_relative.parent_path()};
          if (other_parent.empty()) {
            other_parent = ".";
          }

          if (other_parent == relative &&
              (!filtered ||
               holds_visible_leaf(all_relative_paths, other_relative, view,
                                  scope.visible))) {
            rule_dependencies.push_back(
                (listing_path(scope, view) / other_relative / scope.sentinel /
                 scope.container_rules[scope.indices->container_list].filename)
                    .lexically_normal()
                    .string());
          }
        }
        break;
      case ContainerDependencyKind::AllContainerListings:
        assert(scope.indices->container_list != MISSING_RULE);
        for (const auto &any_directory : all_directories) {
          const auto directory_relative{
              any_directory.lexically_relative(scope.identity_path)};
          if (filtered && directory_relative != "." &&
              !holds_visible_leaf(all_relative_paths, directory_relative, view,
                                  scope.visible)) {
            continue;
          }

          rule_dependencies.push_back(
              (directory_relative == "."
                   ? listing_path(scope, view) / scope.sentinel /
                         scope.container_rules[scope.indices->container_list]
                             .filename
                   : listing_path(scope, view) / directory_relative /
                         scope.sentinel /
                         scope.container_rules[scope.indices->container_list]
                             .filename)
                  .lexically_normal()
                  .string());
        }
        break;
      case ContainerDependencyKind::SameContainerTarget:
        rule_dependencies.push_back(
            (container_path / relative / scope.sentinel / dependency.filename)
                .lexically_normal()
                .string());
        break;
      case ContainerDependencyKind::Global:
        rule_dependencies.push_back(
            (scope.output / dependency.filename).lexically_normal().string());
        global_dependency_count += 1;
        break;
    }
  }

  const auto directory_entry_count{rule_dependencies.size() -
                                   global_dependency_count};
  if (rule.action ==
          scope.container_rules[scope.indices->container_list].action &&
      scope.limits->maximum_direct_directory_entries > 0 &&
      directory_entry_count > scope.limits->maximum_direct_directory_entries) {
    throw BuildTooManyDirectoryEntriesError(directory, directory_entry_count);
  }

  declare_target(targets, rule.action, destination,
                 std::move(rule_dependencies), {},
                 scope.tree_views[rule.base][view]);
  dirty_set.insert(std::move(destination));
}

// What the directories holding this build's leaves ask of the plan, which
// every view answers separately
static auto settle_container_work(
    const DeltaScope &scope,
    const std::vector<std::filesystem::path> &affected_directories,
    const std::vector<std::filesystem::path> &all_directories,
    const std::vector<std::filesystem::path> &all_relative_paths,
    const std::vector<LeafClass> &all_relative_kinds, TargetMap &targets,
    std::unordered_set<std::string> &dirty_set) -> void {
  for (const auto &rule : scope.container_rules) {
    if (rule.gate == TargetGate::OnlyInFullMode &&
        scope.build_type != scope.full_mode) {
      continue;
    }

    for (const auto &directory : affected_directories) {
      const auto relative{directory.lexically_relative(scope.identity_path)};
      const auto is_root_directory{relative == "."};

      if ((rule.scope == ContainerScope::RootOnly ||
           rule.scope == ContainerScope::RootOnlyOnce) &&
          !is_root_directory) {
        continue;
      }

      if (rule.scope == ContainerScope::NonRoot && is_root_directory) {
        continue;
      }

      if (rule.only_full_rebuild && !scope.is_full) {
        continue;
      }

      // One container artifact per view of the tree it is written into, each
      // naming only its own view's children, since a listing in one view is
      // built from that view's children rather than from another's
      for (std::size_t view{0}; view < tree_width(scope, rule.base); view++) {
        declare_container_view(scope, rule, view, directory, relative,
                               is_root_directory, affected_directories,
                               all_directories, all_relative_paths,
                               all_relative_kinds, targets, dirty_set);
      }
    }
  }
}

// What every leaf of this build asks of the plan, and what the directories
// holding them ask in turn
static auto settle_leaf_work(
    const DeltaScope &scope, const std::vector<ActiveLeaf> &active_leaves,
    const std::vector<std::filesystem::path> &all_relative_paths,
    const std::vector<LeafClass> &all_relative_kinds,
    std::vector<std::filesystem::path> &affected_relative_paths,
    TargetMap &targets, std::unordered_set<std::string> &dirty_set) -> void {
  for (const auto &leaf : active_leaves) {
    if (scope.is_full) {
      affected_relative_paths.emplace_back(*leaf.info->relative_path);
      continue;
    }

    if (dirty_set.contains(leaf.root_path)) {
      affected_relative_paths.emplace_back(*leaf.info->relative_path);
    }
  }

  auto has_graph_change{false};
  if (!has_graph_change) {
    for (const auto &leaf : active_leaves) {
      if (!scope.entries.contains(leaf.root_path)) {
        has_graph_change = true;
        break;
      }
    }
  }

  for (const auto &leaf : active_leaves) {
    const auto leaf_is_dirty{dirty_set.contains(leaf.root_path)};

    for (std::size_t index{0}; index < scope.leaf_rules.size(); index++) {
      const auto &rule{scope.leaf_rules[index]};
      if (rule.dirty == DirtyOverride::Normal) {
        continue;
      }

      if (rule.gate == TargetGate::OnlyInFullMode &&
          scope.build_type != scope.full_mode) {
        continue;
      }

      // Each view holds its own copy, so each is asked about separately and
      // one being absent does not speak for the rest
      for (const auto &base : tree_bases(scope, leaf, rule.base)) {
        if (base.empty()) {
          continue;
        }

        auto target_path_string{append_filename(base, rule.filename)};
        auto should_force{scope.is_full || leaf_is_dirty ||
                          !scope.entries.contains(target_path_string)};

        if (!should_force && has_graph_change &&
            (rule.dirty == DirtyOverride::ForceOnGraphChange ||
             rule.dirty == DirtyOverride::ForceIfAffected)) {
          should_force = true;
        }

        if (should_force) {
          dirty_set.insert(std::move(target_path_string));
        }
      }
    }
  }

  const auto affected_directories{collect_affected_directories(
      scope.identity_path, affected_relative_paths)};
  const auto all_directories{
      collect_affected_directories(scope.identity_path, all_relative_paths)};

  settle_container_work(scope, affected_directories, all_directories,
                        all_relative_paths, all_relative_kinds, targets,
                        dirty_set);
}

// The leaves an earlier build left behind, which nothing of this one claims
static auto
settle_stale_removals(const DeltaScope &scope,
                      const std::vector<ActiveLeaf> &active_leaves,
                      const std::vector<std::string> &container_roots,
                      const BuildPlan::Action::Type remove_action,
                      std::vector<BuildPlan::Action> &remove_wave) -> void {
  std::unordered_set<std::string> known_bases;
  known_bases.reserve((active_leaves.size() * 2) + 1);
  for (const auto &leaf : active_leaves) {
    // Only the views holding this leaf know it, so a view without it leaves
    // nothing here to account for and nothing on disk to keep
    for (const auto &base : leaf.bases) {
      if (!base.empty()) {
        known_bases.insert(base);
      }
    }

    auto current{*leaf.info->relative_path};
    while (current.has_parent_path() && current.parent_path() != current) {
      current = current.parent_path();
      for (const auto &container_root : container_roots) {
        known_bases.insert(container_root + '/' + current.string() + '/' +
                           std::string{scope.sentinel});
      }
    }
  }

  for (const auto &container_root : container_roots) {
    known_bases.insert(container_root + '/' + std::string{scope.sentinel});
  }

  std::unordered_set<std::string> known_ancestors;
  known_ancestors.reserve(known_bases.size() * 3);
  for (const auto &base : known_bases) {
    auto slash_position{base.rfind('/')};
    while (slash_position != std::string::npos && slash_position > 0) {
      const auto ancestor{base.substr(0, slash_position)};
      if (!known_ancestors.insert(ancestor).second) {
        break;
      }
      slash_position = ancestor.rfind('/');
    }
  }

  const auto output_prefix{scope.output_string + "/"};

  std::unordered_set<std::string> global_skip_paths;
  for (const auto &rule : scope.global_rules) {
    global_skip_paths.insert(scope.output_string + '/' + rule.filename);
  }

  std::unordered_set<std::string> stale_roots;
  for (const auto entry_key : scope.entries.keys()) {
    const std::string entry_path{entry_key};
    if (!entry_path.starts_with(output_prefix)) {
      continue;
    }

    if (global_skip_paths.contains(entry_path)) {
      continue;
    }

    bool is_known{false};
    const auto sentinel_position{entry_path.find(scope.sentinel_separator)};
    if (sentinel_position != std::string::npos) {
      is_known =
          known_bases.contains(entry_path.substr(0, sentinel_position + 2));
    }

    if (!is_known) {
      is_known = known_bases.contains(entry_path) ||
                 known_ancestors.contains(entry_path);
    }

    if (!is_known) {
      auto stale_end{entry_path.size()};
      while (true) {
        const auto slash_position{entry_path.rfind('/', stale_end - 1)};
        if (slash_position == std::string::npos ||
            slash_position < output_prefix.size()) {
          break;
        }
        const auto parent{entry_path.substr(0, slash_position)};
        if (known_bases.contains(parent) || known_ancestors.contains(parent)) {
          break;
        }
        stale_end = slash_position;
      }

      stale_roots.insert(entry_path.substr(0, stale_end));
    }
  }

  for (const auto &root : stale_roots) {
    remove_wave.push_back({.type = remove_action,
                           .destination = std::filesystem::path{root},
                           .dependencies = {},
                           .data = {}});
  }
}

// What every leaf of the inputs contributes, which is where this build
// learns which of them it still has work for
static auto collect_active_leaves(
    const DeltaScope &scope,
    const std::unordered_map<std::string_view,
                             std::vector<const std::filesystem::path *>>
        &declaring_leaves,
    const std::unordered_set<std::string_view> &changed_declarations,
    std::unordered_set<std::string> &dirty_relative_paths,
    std::vector<ActiveLeaf> &active_leaves,
    std::vector<std::filesystem::path> &all_relative_paths,
    std::vector<LeafClass> &all_relative_kinds, TargetMap &targets) -> void {
  for (const auto &[uri, info] : scope.leaves) {
    const auto &relative_string{info.relative_path->native()};
    all_relative_paths.emplace_back(*info.relative_path);
    all_relative_kinds.push_back(info.kind);

    // A leaf has a place only in the views holding it, so what it has bases in
    // is what the build was told can see it. An entry left empty here is a view
    // this leaf is absent from, which is what everything downstream reads. A
    // tree holding one answer holds it for every caller, so it is never absent
    std::vector<std::string> bases;
    bases.reserve(scope.base_offsets.back());
    for (std::size_t tree{0}; tree < scope.directories.size(); tree++) {
      const auto namespaced{scope.directories[tree].namespaced};
      for (std::size_t view{0}; view < scope.tree_views[tree].size(); view++) {
        bases.push_back((!namespaced || scope.visible(view, relative_string))
                            ? make_base_string(scope.output_string,
                                               scope.directories[tree].name,
                                               scope.tree_views[tree][view],
                                               relative_string, scope.sentinel)
                            : std::string{});
      }
    }

    auto root_path{
        append_filename(bases[scope.base_offsets[scope.identity_tree]],
                        scope.leaf_rules[scope.indices->root].filename)};

    const auto *cached_leaf_state{
        scope.is_full
            ? nullptr
            : scope.entries.leaf_state(scope.output_string, relative_string)};

    bool leaf_dirty{scope.is_full || cached_leaf_state == nullptr};
    if (!leaf_dirty) {
      leaf_dirty = info.mtime > cached_leaf_state->root_mtime;
    }

    bool has_missing_targets{false};
    if (!leaf_dirty && cached_leaf_state != nullptr) {
      std::uint32_t expected_bitmap{0};
      for (std::size_t rule_index{0}; rule_index < scope.leaf_rules.size();
           rule_index++) {
        const auto &rule{scope.leaf_rules[rule_index]};
        if (rule.kind != info.kind) {
          continue;
        }
        if (is_deselected(rule, info.selected)) {
          continue;
        }
        if (rule.gate == TargetGate::OnlyInFullMode &&
            scope.build_type != scope.full_mode) {
          continue;
        }
        expected_bitmap |= scope.artifacts.mask(rule_index);
      }
      has_missing_targets = (cached_leaf_state->target_bitmap &
                             expected_bitmap) != expected_bitmap;

      // What a leaf is selected for can stop holding without the leaf itself
      // changing, as when another leaf starts declaring it.
      // Treating that as a change is what disposes of what the leaf no longer
      // has
      if ((cached_leaf_state->target_bitmap & ~expected_bitmap) != 0) {
        leaf_dirty = true;
      }
    }

    // A leaf that a changed leaf declares is reconsidered even when nothing
    // of its own changed, since what it reads may have
    const bool needs_targets{leaf_dirty || has_missing_targets ||
                             (cached_leaf_state != nullptr &&
                              cached_leaf_state->has_cross_leaf_deps) ||
                             changed_declarations.contains(uri)};

    if (leaf_dirty) {
      dirty_relative_paths.insert(relative_string);
    }

    if (needs_targets) {
      const auto dependents_match{declaring_leaves.find(uri)};
      const std::span<const std::filesystem::path *const> leaf_declaring_leaves{
          dependents_match == declaring_leaves.end()
              ? std::span<const std::filesystem::path *const>{}
              : std::span<const std::filesystem::path *const>{
                    dependents_match->second}};
      // Each tree is asked separately, and within a namespaced tree each of
      // its views, so a tree the leaf is absent from everywhere takes nothing
      // away from the trees that do hold it
      std::vector<std::string_view> context(scope.directories.size());
      for (std::size_t tree{0}; tree < scope.directories.size(); tree++) {
        for (std::size_t view{0}; view < scope.tree_views[tree].size();
             view++) {
          const auto &base{bases[scope.base_offsets[tree] + view]};
          if (base.empty()) {
            continue;
          }

          // What a rule of this tree composes a dependency on another tree
          // against. A tree holding one answer answers with it, and a
          // namespaced one with the base of the view being planned, which a
          // rule set naming an unresolvable pair cannot reach
          for (std::size_t other{0}; other < scope.directories.size();
               other++) {
            context[other] = bases[scope.base_offsets[other] +
                                   tree_view_index(scope, other, view)];
          }

          declare_leaf_targets(
              targets, context, scope.output_string, info.path->native(),
              info.selected, info.kind, scope.build_type, scope.full_mode, uri,
              scope.phase, scope.leaf_rules, scope.identity_directory,
              scope.sentinel, leaf_declaring_leaves,
              scope.tree_views[tree][view], tree);
        }
      }
    }

    active_leaves.push_back({.uri = uri,
                             .info = &info,
                             .bases = std::move(bases),
                             .root_path = std::move(root_path)});
  }
}

// The plan an incremental build settles on when nothing of the inputs
// themselves changed, which answers with nothing where that is not the case
static auto settle_fast_path(const DeltaScope &scope)
    -> std::optional<BuildPlan> {
  bool fast_path_dirty{false};

  const auto mode_global_string{
      (scope.output / scope.global_rules[scope.indices->mode_global].filename)
          .string()};
  const auto had_full_mode{scope.entries.contains(mode_global_string)};
  const auto needs_full_mode{scope.build_type == scope.full_mode};
  if (had_full_mode != needs_full_mode) {
    fast_path_dirty = true;
  }

  std::string base_buffer;
  base_buffer.reserve(scope.output_string.size() + 64);
  std::vector<std::string> current_bases;
  current_bases.reserve(scope.leaves.size());

  if (!fast_path_dirty) {
    for (const auto &[uri, info] : scope.leaves) {
      const auto &relative_string{info.relative_path->native()};

      base_buffer.clear();
      base_buffer += scope.output_string;
      base_buffer += '/';
      base_buffer += scope.identity_directory;
      base_buffer += '/';
      base_buffer += relative_string;
      base_buffer += '/';
      base_buffer += scope.sentinel;
      current_bases.push_back(base_buffer);

      const auto *leaf_entry{
          scope.entries.leaf_state(scope.output_string, relative_string)};
      if (leaf_entry == nullptr) {
        fast_path_dirty = true;
        break;
      }

      if (info.mtime > leaf_entry->root_mtime) {
        fast_path_dirty = true;
        break;
      }

      std::uint32_t expected_bitmap{0};
      for (std::size_t rule_index{0}; rule_index < scope.leaf_rules.size();
           rule_index++) {
        const auto &rule{scope.leaf_rules[rule_index]};
        if (rule.kind != info.kind) {
          continue;
        }

        if (is_deselected(rule, info.selected)) {
          continue;
        }

        if (rule.gate == TargetGate::OnlyInFullMode &&
            scope.build_type != scope.full_mode) {
          continue;
        }

        expected_bitmap |= scope.artifacts.mask(rule_index);
      }

      if ((leaf_entry->target_bitmap & expected_bitmap) != expected_bitmap) {
        fast_path_dirty = true;
        break;
      }
    }
  }

  if (!fast_path_dirty) {
    std::unordered_set<std::string_view> base_set;
    base_set.reserve(current_bases.size());
    for (const auto &base : current_bases) {
      base_set.insert(base);
    }

    for (const auto entry_path : scope.entries.keys()) {
      if (!entry_path.starts_with(scope.identity_prefix)) {
        continue;
      }

      const auto sentinel_position{entry_path.find(scope.sentinel_separator)};
      if (sentinel_position == std::string_view::npos) {
        continue;
      }

      if (!base_set.contains(entry_path.substr(0, sentinel_position + 2))) {
        fast_path_dirty = true;
        break;
      }
    }
  }

  if (!fast_path_dirty) {
    BuildPlan plan;
    plan.output = scope.output;
    plan.type = scope.build_type;
    auto token_globals{settle_token_globals(scope)};
    if (!token_globals.writes.empty()) {
      plan.waves.push_back(std::move(token_globals.writes));
    }

    if (!token_globals.removals.empty()) {
      plan.waves.push_back(std::move(token_globals.removals));
    }

    if (scope.has_missing_globals) {
      auto independent_wave{missing_independent_global_wave(
          scope.missing_globals, scope.global_rules, scope.output,
          scope.tokens)};
      if (!independent_wave.empty()) {
        plan.waves.push_back(std::move(independent_wave));
      }

      auto mode_wave{missing_mode_global_wave(scope.missing_globals,
                                              scope.global_rules, scope.output,
                                              scope.tokens)};
      if (!mode_wave.empty()) {
        plan.waves.push_back(std::move(mode_wave));
      }
    }

    auto dependent_wave{dependent_global_wave(scope.missing_globals, false,
                                              scope.global_rules, scope.output,
                                              scope.tokens, plan.waves)};
    if (!dependent_wave.empty()) {
      plan.waves.push_back(std::move(dependent_wave));
    }

    for (auto &wave : plan.waves) {
      std::ranges::sort(wave,
                        [](const BuildPlan::Action &left,
                           const BuildPlan::Action &right) -> bool {
                          return left.destination < right.destination;
                        });
      plan.size += wave.size();
    }

    return plan;
  }

  return std::nullopt;
}

// Whether an incremental build has anything left to do, and the plan it
// settles on where it has not
static auto
settle_unchanged_plan(const DeltaScope &scope,
                      const std::vector<ActiveLeaf> &active_leaves,
                      const std::unordered_set<std::string> &dirty_set,
                      const std::unordered_set<std::string> &removed_entries,
                      bool &has_missing_mode_outputs, bool &has_potential_stale)
    -> std::optional<BuildPlan> {
  if (scope.build_type == scope.full_mode && dirty_set.empty() &&
      !scope.is_full) {
    for (const auto &leaf : active_leaves) {
      for (const auto &rule : scope.leaf_rules) {
        if (rule.gate != TargetGate::OnlyInFullMode) {
          continue;
        }

        // Missing in any view is missing, since each holds its own copy
        for (const auto &base : tree_bases(scope, leaf, rule.base)) {
          if (!base.empty() &&
              !scope.entries.contains(append_filename(base, rule.filename))) {
            has_missing_mode_outputs = true;
            break;
          }
        }

        if (has_missing_mode_outputs) {
          break;
        }
      }

      if (has_missing_mode_outputs) {
        break;
      }
    }
  }

  bool has_stale_mode_outputs{false};
  if (scope.build_type != scope.full_mode && dirty_set.empty() &&
      !scope.is_full) {
    has_stale_mode_outputs = std::ranges::any_of(
        scope.entries.keys(),
        [&scope](const std::string_view entry_path) -> bool {
          return is_mode_only_artifact(scope, entry_path);
        });
  }

  has_potential_stale = !removed_entries.empty();

  if (!scope.is_full && dirty_set.empty() && !has_missing_mode_outputs &&
      !has_stale_mode_outputs && !has_potential_stale &&
      !scope.has_missing_globals) {
    auto token_globals{settle_token_globals(scope)};
    if (!token_globals.empty()) {
      BuildPlan plan;
      plan.output = scope.output;
      plan.type = scope.build_type;
      if (!token_globals.writes.empty()) {
        plan.waves.push_back(std::move(token_globals.writes));
      }

      if (!token_globals.removals.empty()) {
        plan.waves.push_back(std::move(token_globals.removals));
      }

      auto dependent_wave{dependent_global_wave(
          scope.missing_globals, false, scope.global_rules, scope.output,
          scope.tokens, plan.waves)};
      if (!dependent_wave.empty()) {
        plan.waves.push_back(std::move(dependent_wave));
      }

      for (const auto &wave : plan.waves) {
        plan.size += wave.size();
      }

      return plan;
    }

    return BuildPlan{.output = scope.output,
                     .type = scope.build_type,
                     .waves = {},
                     .size = 0};
  }

  return std::nullopt;
}

// The waves the dirty targets of this build compose into, ordered so that
// nothing runs before what it reads
static auto compute_dag_waves(TargetMap &targets,
                              const std::unordered_set<std::string> &dirty_set)
    -> std::vector<std::vector<BuildPlan::Action>> {
  std::unordered_map<std::string_view, std::size_t> wave_cache;
  std::size_t max_wave{0};
  std::vector<std::vector<BuildPlan::Action>> dag_waves;

  for (const auto &target_path : dirty_set) {
    if (!targets.contains(target_path)) {
      continue;
    }

    const auto wave{compute_wave(target_path, targets, dirty_set, wave_cache)};
    max_wave = std::max(wave, max_wave);
  }

  if (!dirty_set.empty()) {
    dag_waves.resize(max_wave + 1);
    for (const auto &target_path : dirty_set) {
      auto target_iterator{targets.find(target_path)};
      if (target_iterator == targets.end()) {
        continue;
      }

      auto &target{target_iterator->second};
      const auto wave_iterator{wave_cache.find(target_path)};
      const auto wave{wave_iterator != wave_cache.end() ? wave_iterator->second
                                                        : std::size_t{0}};
      BuildPlan::Action::Dependencies action_dependencies;
      action_dependencies.reserve(target.dependencies.size());
      for (auto &dependency : target.dependencies) {
        action_dependencies.emplace_back(std::move(dependency));
      }

      dag_waves[wave].push_back(
          {.type = target.action,
           .destination = std::filesystem::path{target_path},
           .dependencies = std::move(action_dependencies),
           .data = target.data,
           .view = target.view});
    }
  }

  return dag_waves;
}

// What a leaf no longer gets, which goes away whether the leaf stopped
// selecting it, changed kind, or left the inputs
static auto
collect_leaf_removals(const DeltaScope &scope,
                      const std::vector<ActiveLeaf> &active_leaves,
                      const std::unordered_set<std::string> &dirty_set,
                      std::vector<BuildPlan::Action> &remove_wave) -> void {
  for (const auto &leaf : active_leaves) {
    const auto leaf_dirty{dirty_set.contains(leaf.root_path)};
    if (!leaf_dirty && !scope.is_full) {
      continue;
    }

    // What a leaf no longer gets goes away, whether it stopped selecting it or
    // it is held by a kind the leaf no longer is. Asked of the artifact rather
    // than of the rule, since two rules may write one artifact under disjoint
    // kinds, and a rule that does not apply is then no evidence that what it
    // would have written is not there to stay
    std::uint32_t retained{0};
    for (std::size_t rule_index{0}; rule_index < scope.leaf_rules.size();
         rule_index++) {
      const auto &rule{scope.leaf_rules[rule_index]};
      if (rule.kind != leaf.info->kind ||
          is_deselected(rule, leaf.info->selected)) {
        continue;
      }

      retained |= scope.artifacts.mask(rule_index);
    }

    std::uint32_t disposed{0};
    for (std::size_t rule_index{0}; rule_index < scope.leaf_rules.size();
         rule_index++) {
      const auto mask{scope.artifacts.mask(rule_index)};
      if ((retained & mask) != 0 || (disposed & mask) != 0) {
        continue;
      }

      disposed |= mask;
      const auto &rule{scope.leaf_rules[rule_index]};
      for (const auto &target_base : tree_bases(scope, leaf, rule.base)) {
        if (target_base.empty()) {
          continue;
        }

        auto target_path{append_filename(target_base, rule.filename)};
        if (scope.entries.contains(target_path)) {
          remove_wave.push_back(
              {.type = scope.remove_action,
               .destination = std::filesystem::path{std::move(target_path)},
               .dependencies = {},
               .data = {}});
        }
      }
    }
  }
}

// The plan the targets of this build compose into, wave by wave, with the
// globals and the removals the build also owes
static auto assemble_plan(const DeltaScope &scope, TargetMap &targets,
                          const std::unordered_set<std::string> &dirty_set,
                          const std::vector<ActiveLeaf> &active_leaves,
                          const std::vector<std::string> &container_roots,
                          const bool has_potential_stale) -> BuildPlan {
  auto dag_waves{compute_dag_waves(targets, dirty_set)};

  std::vector<BuildPlan::Action> remove_wave;

  collect_leaf_removals(scope, active_leaves, dirty_set, remove_wave);

  if (has_potential_stale || scope.is_full) {
    settle_stale_removals(scope, active_leaves, container_roots,
                          scope.remove_action, remove_wave);
  }

  bool mode_removed{false};
  if (scope.build_type != scope.full_mode) {
    for (const auto entry_path : scope.entries.keys()) {
      if (is_mode_only_artifact(scope, entry_path)) {
        remove_wave.push_back({.type = scope.remove_action,
                               .destination = std::filesystem::path{entry_path},
                               .dependencies = {},
                               .data = {}});
        mode_removed = true;
      }
    }
  }

  bool mode_added{false};
  if (scope.build_type == scope.full_mode && !scope.is_full) {
    mode_added = std::ranges::none_of(
        scope.entries.keys(),
        [&scope](const std::string_view entry_path) -> bool {
          return is_mode_only_artifact(scope, entry_path);
        });
  }

  BuildPlan plan;
  plan.output = scope.output;
  plan.type = scope.build_type;

  auto token_globals{settle_token_globals(scope)};
  for (auto &removal : token_globals.removals) {
    remove_wave.push_back(std::move(removal));
  }

  if (scope.is_full) {
    // Globals that answer to a full rebuild and depend on nothing regenerate
    // together, which is exactly when the inputs they are derived from change.
    // A global that depends on another global's output cannot run in this wave,
    // so it is scheduled after the dependency below
    std::vector<BuildPlan::Action> initialization_wave;
    for (const auto &rule : scope.global_rules) {
      if (rule.trigger != GlobalTrigger::FullRebuild ||
          rule.dependency_count > 0) {
        continue;
      }

      initialization_wave.push_back(
          {.type = rule.action,
           .destination = scope.output / rule.filename,
           .dependencies = {},
           .data = global_token(rule, scope.tokens)});
    }

    for (auto &write : token_globals.writes) {
      initialization_wave.push_back(std::move(write));
    }

    plan.waves.push_back(std::move(initialization_wave));
  } else if (!token_globals.writes.empty()) {
    plan.waves.push_back(std::move(token_globals.writes));
  }

  if (scope.has_missing_globals) {
    auto independent_wave{missing_independent_global_wave(
        scope.missing_globals, scope.global_rules, scope.output, scope.tokens)};
    if (!independent_wave.empty()) {
      plan.waves.push_back(std::move(independent_wave));
    }
  }

  if (scope.is_full || mode_added || mode_removed) {
    std::vector<BuildPlan::Action> global_wave;
    for (const auto &rule : scope.global_rules) {
      if (rule.trigger != GlobalTrigger::OnModeChange) {
        continue;
      }

      global_wave.push_back(
          {.type = rule.action,
           .destination = scope.output / rule.filename,
           .dependencies = global_rule_dependencies(rule, scope.output),
           .data = global_token(rule, scope.tokens)});
    }

    if (!global_wave.empty()) {
      plan.waves.push_back(std::move(global_wave));
    }
  } else if (scope.has_missing_globals) {
    auto global_wave{missing_mode_global_wave(
        scope.missing_globals, scope.global_rules, scope.output, scope.tokens)};
    if (!global_wave.empty()) {
      plan.waves.push_back(std::move(global_wave));
    }
  }

  // Globals that depend on another global's output run after it, in their own
  // wave between the globals above and the per-leaf work below
  auto dependent_wave{dependent_global_wave(
      scope.missing_globals, scope.is_full, scope.global_rules, scope.output,
      scope.tokens, plan.waves)};
  if (!dependent_wave.empty()) {
    plan.waves.push_back(std::move(dependent_wave));
  }

  for (auto &wave : dag_waves) {
    if (!wave.empty()) {
      plan.waves.push_back(std::move(wave));
    }
  }

  if (!remove_wave.empty()) {
    std::ranges::sort(remove_wave,
                      [](const BuildPlan::Action &left,
                         const BuildPlan::Action &right) -> bool {
                        return left.destination < right.destination;
                      });
    std::vector<BuildPlan::Action> deduplicated_removals;
    deduplicated_removals.reserve(remove_wave.size());
    for (auto &entry : remove_wave) {
      const auto &path{entry.destination.string()};
      // The wave is sorted and kept entries form an antichain, so a child's
      // only possible kept ancestor is the most recently kept entry
      bool is_child{false};
      if (!deduplicated_removals.empty()) {
        const auto &parent{deduplicated_removals.back().destination.string()};
        is_child = path.size() > parent.size() && path[parent.size()] == '/' &&
                   path.starts_with(parent);
      }

      if (!is_child) {
        deduplicated_removals.push_back(std::move(entry));
      }
    }

    plan.waves.push_back(std::move(deduplicated_removals));
  }
  for (auto &wave : plan.waves) {
    std::ranges::sort(wave,
                      [](const BuildPlan::Action &left,
                         const BuildPlan::Action &right) -> bool {
                        return left.destination < right.destination;
                      });
    plan.size += wave.size();
  }

  return plan;
}

// Which targets this build owes work for, which spreads from the leaves
// that changed to everything recorded as reading them
static auto collect_dirty_targets(
    const DeltaScope &scope, const std::vector<ActiveLeaf> &active_leaves,
    const std::unordered_set<std::string_view> &force_dirty,
    const std::unordered_set<std::string> &removed_entries, TargetMap &targets,
    std::unordered_set<std::string> &dirty_set) -> void {
  for (const auto &leaf : active_leaves) {
    if (!force_dirty.contains(leaf.root_path)) {
      continue;
    }

    for (std::size_t index{0}; index < scope.leaf_rules.size(); index++) {
      const auto &rule{scope.leaf_rules[index]};
      if (is_deselected(rule, leaf.info->selected)) {
        continue;
      }

      if (rule.gate == TargetGate::OnlyInFullMode &&
          scope.build_type != scope.full_mode) {
        continue;
      }

      for (const auto &base : tree_bases(scope, leaf, rule.base)) {
        if (!base.empty()) {
          dirty_set.insert(append_filename(base, rule.filename));
        }
      }
    }
  }

  std::unordered_map<std::string_view, std::vector<std::string_view>>
      reverse_adjacency;
  std::unordered_map<std::string, std::vector<std::string>>
      reverse_state_dependencies;
  for (const auto &[target_path, target] : targets) {
    for (const auto &dependency : target.dependencies) {
      reverse_adjacency[dependency].push_back(target_path);
    }

    if (dirty_set.contains(target_path)) {
      continue;
    }

    const auto owner{split_path_owner(scope, target_path)};
    if (!owner.relative_path.empty()) {
      const auto *leaf_entry{scope.entries.leaf_state(
          scope.output_string, std::string{owner.relative_path})};
      if (leaf_entry != nullptr && !leaf_entry->has_cross_leaf_deps) {
        bool target_known{false};
        for (std::size_t rule_index{0}; rule_index < scope.leaf_rules.size();
             rule_index++) {
          const auto &rule{scope.leaf_rules[rule_index]};
          if (owner.filename == rule.filename && rule.base == owner.tree) {
            target_known = (leaf_entry->target_bitmap &
                            scope.artifacts.mask(rule_index)) != 0;
            break;
          }
        }

        if (!target_known) {
          dirty_set.insert(target_path);
        }

        continue;
      }
    }

    const auto *state_entry{scope.entries.entry(target_path)};
    if (state_entry == nullptr) {
      dirty_set.insert(target_path);
      continue;
    }

    for (const auto &dependency : state_entry->dependencies) {
      reverse_state_dependencies[dependency.native()].push_back(target_path);
    }
  }

  // Snapshot the dirty set before propagating: inserting into an
  // unordered_set while range-iterating it invalidates the iterator on
  // rehash. This mirrors the one-level propagation the removed-entries pass
  // below performs, while the transitive closure over the current plan's
  // graph happens in the worklist that follows
  const std::vector<std::string> dirty_snapshot{dirty_set.begin(),
                                                dirty_set.end()};
  for (const auto &dirty_path : dirty_snapshot) {
    const auto match{reverse_state_dependencies.find(dirty_path)};
    if (match != reverse_state_dependencies.end()) {
      for (const auto &dependent : match->second) {
        dirty_set.insert(dependent);
      }
    }
  }

  for (const auto &removed_path : removed_entries) {
    const auto match{reverse_state_dependencies.find(removed_path)};
    if (match != reverse_state_dependencies.end()) {
      for (const auto &dependent : match->second) {
        dirty_set.insert(dependent);
      }
    }
  }

  std::vector<std::string_view> worklist;
  worklist.reserve(dirty_set.size());
  for (const auto &dirty_path : dirty_set) {
    worklist.push_back(dirty_path);
  }

  for (std::size_t index{0}; index < worklist.size(); index++) {
    const auto match{reverse_adjacency.find(worklist[index])};
    if (match == reverse_adjacency.end()) {
      continue;
    }

    for (const auto &dependent : match->second) {
      if (dirty_set.insert(std::string{dependent}).second) {
        worklist.push_back(dependent);
      }
    }
  }
}

// The plan is settled in one pass over every rule kind, since what a wave holds
// depends on what the waves before it decided
// NOLINTNEXTLINE(google-readability-function-size,hicpp-function-size,readability-function-size)
auto delta_engine(const DeltaRequest &request, const DeltaRules &rules,
                  const DeltaRuleIndices &indices) -> BuildPlan {
  const auto phase{request.phase};
  const auto build_type{request.build_type};
  const auto &entries{request.entries};
  const auto &output{request.output};
  const auto &leaves{request.leaves};
  const auto incremental{request.incremental};
  const auto tokens{request.tokens};
  const auto &limits{request.limits};
  const auto views{request.views};
  const auto &visible{request.visible};
  const auto leaf_rules{rules.leaves};
  const auto container_rules{rules.containers};
  const auto global_rules{rules.globals};
  const auto directories{rules.directories};
  const auto sentinel{rules.sentinel};
  const auto remove_action{rules.remove_action};
  const auto full_mode{rules.full_mode};
  assert(output.is_absolute());
  assert(std::ranges::all_of(leaves, [](const auto &entry) -> bool {
    return entry.second.path->is_absolute() &&
           !entry.second.relative_path->is_absolute();
  }));
  // A rule naming a token a build was not handed would read past what it was
  // given, and what a token holds is the caller's to decide rather than this
  assert(std::ranges::all_of(global_rules, [tokens](const auto &rule) -> bool {
    return rule.token == GLOBAL_NO_TOKEN || rule.token < tokens.size();
  }));
  assert(!directories.empty());
  // Emitting one action per view is what turns a namespaced tree into several.
  // A tree that is not namespaced holds one answer whoever asks, which is the
  // same thing as holding one view whose name is nothing, so the rest of this
  // iterates a list either way rather than asking which kind of tree it has
  assert(!views.empty());
  const auto identity_tree{indices.identity_directory};
  const auto identity_directory{directories[identity_tree].name};
  std::vector<std::span<const std::string_view>> tree_views;
  tree_views.reserve(directories.size());
  std::vector<std::uint32_t> base_offsets;
  base_offsets.reserve(directories.size() + 1);
  base_offsets.push_back(0);
  for (const auto &directory : directories) {
    tree_views.push_back(directory.namespaced
                             ? views
                             : std::span<const std::string_view>{UNNAMESPACED});
    base_offsets.push_back(base_offsets.back() + static_cast<std::uint32_t>(
                                                     tree_views.back().size()));
  }

  const std::string sentinel_separator{std::string{"/"} +
                                       std::string{sentinel} + "/"};
  const std::string dependencies_suffix{
      sentinel_separator + leaf_rules[indices.dependencies].filename};
  const auto artifacts{leaf_artifacts(leaf_rules)};
  const auto metadata_kinds{container_target_kinds(leaf_rules)};

  std::vector<std::string> tree_prefixes;
  tree_prefixes.reserve(directories.size());
  for (const auto &directory : directories) {
    tree_prefixes.push_back((output / directory.name).string() + "/");
  }

  auto scope_identity_prefix{output.native() + "/" +
                             std::string{identity_directory} + "/"};
  const auto scope_owner_start{scope_identity_prefix.size()};
  DeltaScope scope{.build_type = build_type,
                   .entries = entries,
                   .output = output,
                   .leaves = leaves,
                   .leaf_rules = leaf_rules,
                   .directories = directories,
                   .visible = visible,
                   .sentinel = sentinel,
                   .identity_tree = identity_tree,
                   .identity_directory = identity_directory,
                   .tree_views = std::move(tree_views),
                   .base_offsets = std::move(base_offsets),
                   .sentinel_separator = sentinel_separator,
                   .dependencies_suffix = dependencies_suffix,
                   .output_string = output.native(),
                   .identity_prefix = std::move(scope_identity_prefix),
                   .tree_prefixes = std::move(tree_prefixes),
                   .owner_start = scope_owner_start};

  if (phase == BuildPhase::Combine) {
    return settle_combine_plan(scope);
  }

  scope.phase = phase;
  scope.tokens = tokens;
  scope.remove_action = remove_action;
  scope.full_mode = full_mode;
  scope.container_rules = container_rules;
  scope.global_rules = global_rules;
  scope.limits = &limits;
  scope.indices = &indices;
  scope.artifacts = artifacts;
  scope.metadata_kinds = metadata_kinds;

  const auto is_full{!incremental};
  // One root per tree, and within a namespaced tree one per view, which is what
  // every destination is composed against. Laid out exactly as a leaf's bases
  // are, so one offset addresses both
  std::vector<std::filesystem::path> tree_paths;
  tree_paths.reserve(scope.base_offsets.back());
  for (std::size_t tree{0}; tree < directories.size(); tree++) {
    for (const auto view : scope.tree_views[tree]) {
      tree_paths.push_back(view.empty()
                               ? output / directories[tree].name
                               : output / directories[tree].name / view);
    }
  }

  scope.is_full = is_full;
  scope.identity_path = output / identity_directory;
  scope.tree_paths = std::move(tree_paths);
  scope.mode_only_filenames.resize(directories.size());
  for (const auto &rule : leaf_rules) {
    if (rule.gate == TargetGate::OnlyInFullMode) {
      scope.mode_only_filenames[rule.base].insert(rule.filename);
    }
  }

  for (const auto &rule : container_rules) {
    if (rule.gate == TargetGate::OnlyInFullMode) {
      scope.mode_only_filenames[rule.base].insert(rule.filename);
    }
  }

  // The state records that a build produced each of these, not that the file
  // is still on disk, so a recorded global gone since must be produced again
  // rather than trusted into a hole. Only the globals are examined: a missing
  // one takes the whole output out, while a missing per-leaf artifact costs
  // one leaf, and probing every recorded output is what a cached
  // rebuild cannot afford. A global tracking a token is passed over, since
  // what it holds answers to that token rather than to the state
  std::vector<bool> missing_globals(global_rules.size(), false);
  bool has_missing_globals{false};
  // Filled just below, and read by the phases that answer off it
  if (!is_full) {
    for (std::size_t index{0}; index < global_rules.size(); index++) {
      const auto &rule{global_rules[index]};
      if (rule.trigger == GlobalTrigger::OnTokenPresence) {
        continue;
      }

      // Probed without throwing, since a global this build cannot examine,
      // whatever the reason, is one to produce again rather than trust
      std::error_code existence_error;
      const auto path{output / rule.filename};
      if (entries.contains(path.native()) &&
          !std::filesystem::exists(path, existence_error)) {
        missing_globals[index] = true;
        has_missing_globals = true;
      }
    }
  }

  scope.missing_globals = missing_globals;
  scope.has_missing_globals = has_missing_globals;

  if (!is_full) {
    auto fast_path{settle_fast_path(scope)};
    if (fast_path.has_value()) {
      return std::move(fast_path).value();
    }
  }

  TargetMap targets;
  targets.reserve(leaves.size() * leaf_rules.size());
  const auto &output_string{output.native()};
  std::vector<std::string> container_roots;
  for (const auto &rule : container_rules) {
    for (std::size_t view{0}; view < tree_width(scope, rule.base); view++) {
      auto root{tree_path(scope, rule.base, view).string()};
      if (std::ranges::find(container_roots, root) == container_roots.cend()) {
        container_roots.push_back(std::move(root));
      }
    }
  }

  std::vector<ActiveLeaf> active_leaves;
  active_leaves.reserve(leaves.size());
  std::vector<std::filesystem::path> all_relative_paths;
  all_relative_paths.reserve(leaves.size());
  // Positionally alongside the above, so that a listing can tell whether a
  // leaf holds the artifact it is built from
  std::vector<LeafClass> all_relative_kinds;
  all_relative_kinds.reserve(leaves.size());

  // Which leaves declare each leaf, and which keys a changed leaf declares,
  // gathered only when some rule reads them
  const auto reads_declaring_leaves{
      std::ranges::any_of(leaf_rules, [](const LeafRule &rule) -> bool {
        return std::ranges::any_of(
            std::span{rule.dependencies.data(), rule.dependency_count},
            [](const DependencyReference &dependency) -> bool {
              return dependency.source == DependencySource::DeclaringLeaves;
            });
      })};
  std::unordered_map<std::string_view,
                     std::vector<const std::filesystem::path *>>
      declaring_leaves;
  std::unordered_set<std::string_view> changed_declarations;
  if (reads_declaring_leaves) {
    for (const auto &leaf : leaves) {
      const auto &info{leaf.second};
      if (info.declares.empty()) {
        continue;
      }

      declaring_leaves[info.declares].push_back(info.relative_path);
      if (is_full) {
        continue;
      }

      const auto *cached_leaf_state{
          entries.leaf_state(output_string, info.relative_path->native())};
      if (cached_leaf_state == nullptr ||
          info.mtime > cached_leaf_state->root_mtime) {
        changed_declarations.insert(info.declares);
      }
    }
  }

  std::unordered_set<std::string> dirty_relative_paths;
  collect_active_leaves(scope, declaring_leaves, changed_declarations,
                        dirty_relative_paths, active_leaves, all_relative_paths,
                        all_relative_kinds, targets);

  std::unordered_set<std::string_view> force_dirty;
  for (const auto &leaf : active_leaves) {
    if (dirty_relative_paths.contains(leaf.info->relative_path->native())) {
      force_dirty.insert(leaf.root_path);
    }
  }

  // Which leaves this build holds, named the one way every tree agrees on
  std::unordered_set<std::string_view> current_relative_paths;
  current_relative_paths.reserve(active_leaves.size());
  for (const auto &leaf : active_leaves) {
    current_relative_paths.insert(leaf.info->relative_path->native());
  }

  std::unordered_set<std::string> removed_entries;
  {
    const auto state_leaves{entries.leaf_relative_paths(output_string)};
    for (const auto &state_relative : state_leaves) {
      if (current_relative_paths.contains(state_relative)) {
        continue;
      }

      // A leaf that left the inputs took its artifacts in every tree and
      // every view with it, so each copy is named here rather than only one
      for (const auto &rule : leaf_rules) {
        const auto tree{std::size_t{rule.base}};
        for (const auto view : scope.tree_views[tree]) {
          removed_entries.insert(append_filename(
              make_base_string(output_string, directories[tree].name, view,
                               state_relative, sentinel),
              rule.filename));
        }
      }
    }
  }

  std::unordered_set<std::string> dirty_set;
  collect_dirty_targets(scope, active_leaves, force_dirty, removed_entries,
                        targets, dirty_set);

  bool has_missing_mode_outputs{false};
  bool has_potential_stale{false};
  {
    auto unchanged{
        settle_unchanged_plan(scope, active_leaves, dirty_set, removed_entries,
                              has_missing_mode_outputs, has_potential_stale)};
    if (unchanged.has_value()) {
      return std::move(unchanged).value();
    }
  }

  const auto has_leaf_work{is_full || !dirty_set.empty() ||
                           has_missing_mode_outputs || has_potential_stale};

  std::vector<std::filesystem::path> affected_relative_paths;
  if (has_leaf_work) {
    settle_leaf_work(scope, active_leaves, all_relative_paths,
                     all_relative_kinds, affected_relative_paths, targets,
                     dirty_set);
  }

  return assemble_plan(scope, targets, dirty_set, active_leaves,
                       container_roots, has_potential_stale);
}

} // namespace sourcemeta::one
