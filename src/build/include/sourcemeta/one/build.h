#ifndef SOURCEMETA_ONE_BUILD_H_
#define SOURCEMETA_ONE_BUILD_H_

#ifndef SOURCEMETA_ONE_BUILD_EXPORT
#include <sourcemeta/one/build_export.h>
#endif

#include <sourcemeta/one/build_error.h>
#include <sourcemeta/one/build_state.h>

#include <algorithm> // std::ranges::all_of, std::ranges::any_of, std::ranges::none_of, std::max
#include <array>      // std::array
#include <cstdint>    // std::uint8_t, std::uint32_t, std::uint64_t, std::size_t
#include <filesystem> // std::filesystem::path, std::filesystem::file_time_type
#include <functional> // std::function
#include <limits>     // std::numeric_limits
#include <span>       // std::span
#include <string>     // std::string
#include <string_view> // std::string_view
#include <utility>     // std::pair

namespace sourcemeta::one {

// How a build is run. The engine plans and the caller executes, in this order:
//
// 1. Load the state the previous build left beside its outputs, or configure an
//    empty one, with the same rules and a fingerprint of the inputs being
//    applied. The features a build has are among its inputs. Plan
//    incrementally only where the state was built from these inputs
// 2. Plan the produce phase and execute it
// 3. Plan the dependents phase against the same state and execute it, as it
//    reads the edges between leaves that the produce phase recorded. A rule
//    set with no rule reading the leaves that reach a leaf has nothing to plan
//    here
// 4. Save the state once every phase finished, since a state saved any earlier
//    vouches for outputs that were never written
//
// Executing a plan runs its waves in order. The actions of a wave are
// independent of each other and may run at once, and no wave starts before the
// one before it finished. A removal deletes its destination and everything
// under it and then has the state forget it. Any other action writes its
// destination and then commits it with the dependencies the plan gave it and
// every file it reported reading. Concurrent actions commit, forget and read
// the state only while holding its lock
//
// A dependency an action reports on another leaf's artifact must be in the tree
// leaves are identified by, which is the only tree the graph between leaves is
// read from

// What an action reports reading, beyond the dependencies its plan gave it
using BuildDynamicCallback = std::function<void(const std::filesystem::path &)>;

struct BuildLimits {
  std::uint64_t maximum_direct_directory_entries{0};
};

enum class BuildPhase : std::uint8_t { Produce, Dependents };

struct LeafView {
  const std::filesystem::path *path;
  const std::filesystem::path *relative_path;
  std::filesystem::file_time_type mtime;
  // The key of the leaf this one declares, where it declares one. What a
  // declaration means is the caller's, and all the engine does with it is
  // gather the leaves that name each key
  std::string_view declares{};
  // The selection bits this leaf sets
  std::uint32_t selected{0};
  // What this leaf holds, which decides which rules write for it
  LeafClass kind{0};
};

using LeafSet = std::span<const std::pair<std::string_view, LeafView>>;

template <std::size_t S, std::size_t D, std::size_t G, std::size_t B>
struct DeltaRuleSet {
  // Every leaf rule is numbered for the artifact it writes, and that numbering
  // is held per rule, so more rules than it has room for would read past it.
  // What the target bitmap bounds is the artifact count rather than this, since
  // rules sharing an artifact share a bit, and delta() asserts that separately
  static_assert(S <= MAX_LEAF_RULES,
                "Too many leaf rules for the artifact numbering");
  std::array<LeafRule, S> leaves;
  std::array<ContainerRule, D> containers;
  std::array<GlobalRule, G> globals;
  std::array<DirectoryRule, B> directories;
  std::string_view sentinel;
  BuildPlan::Action::Type remove_action;
};

// The answer for a role no rule carries. A rule set is free to leave one out
// where nothing it declares ever reads it, so the absence is recorded rather
// than rejected, and asserted at the point that would have read it
inline constexpr std::size_t MISSING_RULE{
    std::numeric_limits<std::size_t>::max()};

// Every reference to a template parameter of reference type below is reported
// as a parenthesised expression, where the source holds no parentheses at all
// NOLINTBEGIN(readability-redundant-parentheses)

template <const auto &RuleSet>
[[nodiscard]] consteval auto find_root_leaf_index() -> std::size_t {
  for (std::size_t index{0}; index < RuleSet.leaves.size(); index++) {
    if (RuleSet.leaves[index].is_root) {
      return index;
    }
  }

  return MISSING_RULE;
}

template <const auto &RuleSet>
[[nodiscard]] consteval auto find_container_target_leaf_index() -> std::size_t {
  for (std::size_t index{0}; index < RuleSet.leaves.size(); index++) {
    if (RuleSet.leaves[index].container_target) {
      return index;
    }
  }

  return MISSING_RULE;
}

template <const auto &RuleSet>
[[nodiscard]] consteval auto find_dependency_tracking_leaf_index()
    -> std::size_t {
  for (std::size_t index{0}; index < RuleSet.leaves.size(); index++) {
    if (RuleSet.leaves[index].tracks_dependencies) {
      return index;
    }
  }

  return MISSING_RULE;
}

// Which tree a leaf is identified by. Exactly one is, which is checked where
// the rule set is applied rather than here
template <const auto &RuleSet>
[[nodiscard]] consteval auto find_identity_directory_index() -> std::size_t {
  for (std::size_t index{0}; index < RuleSet.directories.size(); index++) {
    if (RuleSet.directories[index].identity) {
      return index;
    }
  }

  return MISSING_RULE;
}

// Whether exactly one tree is the one a leaf is identified by. Without one
// there is nothing to read a leaf's identity off, and with two there is no
// answer to which of them to believe
template <const auto &RuleSet>
[[nodiscard]] consteval auto one_identity_directory() -> bool {
  std::size_t count{0};
  for (const auto &directory : RuleSet.directories) {
    if (directory.identity) {
      count++;
    }
  }

  return count == 1;
}

// Whether the tree a leaf is identified by holds one answer. A leaf is the same
// leaf to every caller, so the tree its identity is read off cannot hold a copy
// per view
template <const auto &RuleSet>
[[nodiscard]] consteval auto identity_directory_unnamespaced() -> bool {
  return std::ranges::none_of(
      RuleSet.directories, [](const DirectoryRule &directory) -> bool {
        return directory.identity && directory.namespaced;
      });
}

// Whether every rule depends only on trees its own tree can be composed
// against. A rule in a tree holding one answer has no view to resolve a
// dependency on a tree holding one per view, so naming one is not a dependency
// the engine can settle
template <const auto &RuleSet>
[[nodiscard]] consteval auto tree_dependencies_resolvable() -> bool {
  for (const auto &rule : RuleSet.leaves) {
    if (RuleSet.directories[rule.base].namespaced) {
      continue;
    }

    for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
      const auto &dependency{rule.dependencies[index]};
      if (dependency.source == DependencySource::Base &&
          RuleSet.directories[dependency.base].namespaced) {
        return false;
      }
    }
  }

  for (const auto &rule : RuleSet.containers) {
    if (RuleSet.directories[rule.base].namespaced) {
      continue;
    }

    for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
      const auto kind{rule.dependencies[index].kind};
      if (kind == ContainerDependencyKind::LeafMetadata) {
        for (const auto &leaf : RuleSet.leaves) {
          if (leaf.container_target &&
              RuleSet.directories[leaf.base].namespaced) {
            return false;
          }
        }
      } else if (kind == ContainerDependencyKind::ChildContainers ||
                 kind == ContainerDependencyKind::AllContainerListings) {
        for (const auto &listing : RuleSet.containers) {
          if (listing.is_listing &&
              RuleSet.directories[listing.base].namespaced) {
            return false;
          }
        }
      }
    }
  }

  return true;
}

// Whether every dependency on the leaves declaring a leaf names the tree leaves
// are identified by, which is the only tree they are read from
template <const auto &RuleSet>
[[nodiscard]] consteval auto declaring_leaves_read_identity() -> bool {
  const auto identity{find_identity_directory_index<RuleSet>()};
  for (const auto &rule : RuleSet.leaves) {
    for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
      const auto &dependency{rule.dependencies[index]};
      if (dependency.source == DependencySource::DeclaringLeaves &&
          dependency.base != identity) {
        return false;
      }
    }
  }

  return true;
}

// Whether a rule reads the leaves that reach its leaf, which is what the edges
// between leaves are recorded for
template <const auto &RuleSet>
[[nodiscard]] consteval auto reads_dependents() -> bool {
  return std::ranges::any_of(RuleSet.leaves, [](const LeafRule &rule) -> bool {
    return rule.from_dependents;
  });
}

// Whether the edges between leaves are recorded where they are read from. They
// are read off the identity tree alone, and only where a rule derives
// anything from them
template <const auto &RuleSet>
[[nodiscard]] consteval auto leaf_graph_in_identity_tree() -> bool {
  if (!reads_dependents<RuleSet>()) {
    return true;
  }

  for (const auto &rule : RuleSet.leaves) {
    if (rule.tracks_dependencies &&
        rule.base != find_identity_directory_index<RuleSet>()) {
      return false;
    }
  }

  return true;
}

// Which wave a global is written in, relative to the others. A global reading
// no other global is written first, and any other one after every global it
// reads, so the globals of a layer are written at once. A global reaching
// itself through others has no layer, which an answer past every global says
[[nodiscard]] constexpr auto
global_layer(const std::span<const GlobalRule> rules, const std::size_t index,
             const std::size_t depth = 0) -> std::size_t {
  if (depth > rules.size()) {
    return depth;
  }

  std::size_t layer{0};
  const auto &rule{rules[index]};
  for (std::uint8_t dependency_index{0};
       dependency_index < rule.dependency_count; dependency_index++) {
    const auto &dependency{rule.dependencies[dependency_index]};
    if (dependency.source != DependencySource::GlobalOutput) {
      continue;
    }

    for (std::size_t other{0}; other < rules.size(); other++) {
      if (std::string_view{rules[other].filename} ==
          std::string_view{dependency.filename}) {
        layer = std::max(layer, global_layer(rules, other, depth + 1) + 1);
      }
    }
  }

  return layer;
}

// Whether no global reads itself, through any number of others
template <const auto &RuleSet>
[[nodiscard]] consteval auto globals_acyclic() -> bool {
  for (std::size_t index{0}; index < RuleSet.globals.size(); index++) {
    if (global_layer(RuleSet.globals, index) >= RuleSet.globals.size()) {
      return false;
    }
  }

  return true;
}

template <const auto &RuleSet>
[[nodiscard]] consteval auto find_listing_container_index() -> std::size_t {
  for (std::size_t index{0}; index < RuleSet.containers.size(); index++) {
    if (RuleSet.containers[index].is_listing) {
      return index;
    }
  }

  return MISSING_RULE;
}

constexpr auto fingerprint_mix(std::uint32_t &hash, const std::uint8_t byte)
    -> void {
  hash ^= byte;
  hash *= 0x01000193U;
}

constexpr auto fingerprint_text(std::uint32_t &hash, const char *text) -> void {
  if (text == nullptr) {
    fingerprint_mix(hash, 0);
    return;
  }

  for (const char *cursor{text}; *cursor != '\0'; cursor++) {
    fingerprint_mix(hash, static_cast<std::uint8_t>(*cursor));
  }
}

// What a rule produces follows from more than the action naming it, so
// everything deciding that is read here. A recorded state whose rules differ
// from these was built by a different set of them, and reusing what it holds
// would keep whatever those produced. What a rule depends on is the case that
// brought this about: a rule that grew one produces something else from the
// same action, and a build noticing only the action would serve the old answer
// until something unrelated forced it to look again
template <const auto &RuleSet>
[[nodiscard]] consteval auto rules_fingerprint() -> std::uint32_t {
  std::uint32_t hash{0x811c9dc5U};
  for (const auto &rule : RuleSet.leaves) {
    fingerprint_mix(hash, rule.action);
    fingerprint_mix(hash, rule.base);
    fingerprint_text(hash, rule.filename);
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.gate));
    fingerprint_mix(hash, rule.selector);
    fingerprint_mix(hash, rule.feature);
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.kind));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.is_root));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.from_dependents));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.container_target));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.tracks_dependencies));
    fingerprint_mix(hash, rule.dependency_count);
    for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
      const auto &dependency{rule.dependencies[index]};
      fingerprint_mix(hash, static_cast<std::uint8_t>(dependency.source));
      fingerprint_mix(hash, dependency.base);
      fingerprint_text(hash, dependency.filename);
    }
  }
  for (const auto &rule : RuleSet.containers) {
    fingerprint_mix(hash, rule.action);
    fingerprint_mix(hash, rule.base);
    fingerprint_text(hash, rule.filename);
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.gate));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.scope));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.only_full_rebuild));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.is_listing));
    fingerprint_mix(hash, rule.feature);
    fingerprint_mix(hash, rule.dependency_count);
    for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
      const auto &dependency{rule.dependencies[index]};
      fingerprint_mix(hash, static_cast<std::uint8_t>(dependency.kind));
      fingerprint_text(hash, dependency.filename);
    }
  }
  for (const auto &rule : RuleSet.directories) {
    for (const auto character : rule.name) {
      fingerprint_mix(hash, static_cast<std::uint8_t>(character));
    }

    fingerprint_mix(hash, 0);
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.namespaced));
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.identity));
  }
  for (const auto &rule : RuleSet.globals) {
    fingerprint_mix(hash, rule.action);
    fingerprint_text(hash, rule.filename);
    fingerprint_mix(hash, static_cast<std::uint8_t>(rule.trigger));
    fingerprint_mix(hash, rule.token);
    fingerprint_mix(hash, rule.dependency_count);
    for (std::uint8_t index{0}; index < rule.dependency_count; index++) {
      const auto &dependency{rule.dependencies[index]};
      fingerprint_mix(hash, static_cast<std::uint8_t>(dependency.source));
      fingerprint_mix(hash, dependency.base);
      fingerprint_text(hash, dependency.filename);
    }
  }

  return hash;
}

// How many rules carry a role the engine reads by name. More than one may,
// since two rules writing one artifact under disjoint gates share its role, but
// none at all leaves the lookup answering with the first rule of the set, which
// writes something else entirely
template <const auto &RuleSet>
[[nodiscard]] consteval auto count_leaf_role(bool LeafRule::*role)
    -> std::size_t {
  std::size_t count{0};
  for (const auto &rule : RuleSet.leaves) {
    if (rule.*role) {
      count++;
    }
  }

  return count;
}

template <const auto &RuleSet>
[[nodiscard]] consteval auto count_listing_containers() -> std::size_t {
  std::size_t count{0};
  for (const auto &rule : RuleSet.containers) {
    if (rule.is_listing) {
      count++;
    }
  }

  return count;
}

struct DeltaRuleIndices {
  std::size_t identity_directory;
  std::size_t root;
  std::size_t metadata;
  std::size_t container_list;
  std::size_t dependencies;
};

// Whether a view holds the artifacts describing a leaf. A build emits them only
// where this says so, which is what makes every count derived from them true of
// that view without anything downstream knowing why. It is answered by whoever
// asks for a build rather than worked out here, since what decides it is known
// where the policies are read and nowhere else
using ViewFilter = std::function<bool(std::size_t, std::string_view)>;

// What a caller asks a build for. Everything here outlives the call it is
// handed to
struct DeltaRequest {
  BuildPhase phase;
  // The feature bits this build sets
  std::uint32_t features;
  const BuildState &entries;
  const std::filesystem::path &output;
  LeafSet leaves;
  // Whether what the state records of a previous build may be reused
  bool incremental;
  // What the globals that write a token are handed, by the token they name
  std::span<const std::string_view> tokens;
  BuildLimits limits;
  // The views a namespaced tree holds one copy per
  std::span<const std::string_view> views;
  const ViewFilter &visible;
};

// The rule set a build is planned against, as the engine reads it once the
// invariants of its shape are settled
struct DeltaRules {
  std::span<const LeafRule> leaves;
  std::span<const ContainerRule> containers;
  std::span<const GlobalRule> globals;
  std::span<const DirectoryRule> directories;
  std::string_view sentinel;
  BuildPlan::Action::Type remove_action;
};

SOURCEMETA_ONE_BUILD_EXPORT
auto delta_engine(const DeltaRequest &request, const DeltaRules &rules,
                  const DeltaRuleIndices &indices) -> BuildPlan;

template <const auto &RuleSet>
auto delta(const DeltaRequest &request) -> BuildPlan {
  // A bit per artifact, so this bounds the rules only where each writes one of
  // its own
  static_assert(leaf_artifacts(RuleSet.leaves).count <= MAX_LEAF_ARTIFACTS,
                "Too many leaf artifacts for the target bitmap width");
  static_assert(leaf_artifacts_agree(RuleSet.leaves),
                "Rules writing one leaf artifact must agree about it");
  static_assert(one_identity_directory<RuleSet>(),
                "Exactly one output tree must be the one leaves are "
                "identified by");
  static_assert(identity_directory_unnamespaced<RuleSet>(),
                "The output tree leaves are identified by must hold one "
                "answer rather than one per view");
  static_assert(tree_dependencies_resolvable<RuleSet>(),
                "A rule in a tree holding one answer cannot depend on a tree "
                "holding one per view");
  static_assert(declaring_leaves_read_identity<RuleSet>(),
                "The leaves declaring a leaf are read from the output tree "
                "leaves are identified by");
  static_assert(leaf_graph_in_identity_tree<RuleSet>(),
                "The leaf recording what a leaf reaches must be in the output "
                "tree leaves are identified by");
  static_assert(globals_acyclic<RuleSet>(),
                "A global cannot read itself through other globals");
  // The roles every build reads, whatever the rule set describes. Without one
  // the lookup would answer with whichever rule comes first, which writes a
  // different artifact and would be served quietly
  static_assert(count_leaf_role<RuleSet>(&LeafRule::is_root) >= 1,
                "A leaf rule must be the one a leaf is marked by");
  // And the record of what a leaf reaches, wherever a rule reads it
  static_assert(!reads_dependents<RuleSet>() ||
                    count_leaf_role<RuleSet>(&LeafRule::tracks_dependencies) >=
                        1,
                "A leaf rule must be the one recording what a leaf reaches");
  // And the listing, wherever there are containers for it to describe
  static_assert(RuleSet.containers.empty() ||
                    count_listing_containers<RuleSet>() >= 1,
                "A container rule must be the one listing what a container "
                "holds");
  // A class is a bit of the bitmap the container rules read, so one numbered
  // past its width would set a bit nothing can see
  static_assert(std::ranges::all_of(RuleSet.leaves,
                                    [](const LeafRule &rule) -> bool {
                                      return rule.kind < MAX_LEAF_CLASSES;
                                    }),
                "A leaf class must fit the bitmap the container rules read");
  static_assert(std::ranges::all_of(RuleSet.leaves,
                                    [](const LeafRule &rule) -> bool {
                                      return rule.feature < MAX_FEATURES;
                                    }) &&
                    std::ranges::all_of(RuleSet.containers,
                                        [](const ContainerRule &rule) -> bool {
                                          return rule.feature < MAX_FEATURES;
                                        }),
                "A feature must fit the bits a build is handed");

  constexpr DeltaRuleIndices INDICES{
      .identity_directory = find_identity_directory_index<RuleSet>(),
      .root = find_root_leaf_index<RuleSet>(),
      .metadata = find_container_target_leaf_index<RuleSet>(),
      .container_list = find_listing_container_index<RuleSet>(),
      .dependencies = find_dependency_tracking_leaf_index<RuleSet>()};

  return delta_engine(request,
                      {.leaves = RuleSet.leaves,
                       .containers = RuleSet.containers,
                       .globals = RuleSet.globals,
                       .directories = RuleSet.directories,
                       .sentinel = RuleSet.sentinel,
                       .remove_action = RuleSet.remove_action},
                      INDICES);
}

// NOLINTEND(readability-redundant-parentheses)

} // namespace sourcemeta::one

#endif // SOURCEMETA_ONE_BUILD_H_
