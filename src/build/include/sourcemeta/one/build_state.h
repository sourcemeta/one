#ifndef SOURCEMETA_ONE_BUILD_STATE_H_
#define SOURCEMETA_ONE_BUILD_STATE_H_

#ifndef SOURCEMETA_ONE_BUILD_EXPORT
#include <sourcemeta/one/build_export.h>
#endif

#include <sourcemeta/core/io.h>

#include <array>       // std::array
#include <cstddef>     // std::size_t
#include <cstdint>     // std::uint8_t, std::uint16_t, std::uint32_t
#include <filesystem>  // std::filesystem::path, std::filesystem::file_time_type
#include <limits>      // std::numeric_limits
#include <memory>      // std::unique_ptr
#include <mutex>       // std::mutex, std::unique_lock
#include <span>        // std::span
#include <string>      // std::string
#include <string_view> // std::string_view
#include <unordered_map> // std::unordered_map
#include <unordered_set> // std::unordered_set
#include <vector>        // std::vector

namespace sourcemeta::one {

// Which class of input a rule writes for. The engine treats this as an opaque
// index into the bitmap the container rules read, and never reads its meaning,
// so a caller numbers the classes of its own domain from zero
using LeafClass = std::uint8_t;

struct BuildPlan {
  struct Action {
    using Type = std::uint8_t;
    using Dependencies = std::vector<std::filesystem::path>;

    Type type;
    std::filesystem::path destination;
    Dependencies dependencies;
    std::string_view data;
    // Which view this was built for, named as the tree it lands in names it.
    // Empty wherever what is written is one artifact whoever asks, so a
    // handler that does not care never has to ask
    std::string_view view{};
  };

  std::filesystem::path output;
  std::vector<std::vector<Action>> waves;
  std::size_t size{0};
};

enum class TargetGate : std::uint8_t {
  Always,
  // Only for the builds setting the feature bit the rule reads
  IfFeature,
  // Only for the leaves setting the selection bit the rule reads
  IfSelected
};

// A feature is a bit of what a build is handed, so the features a caller may
// number are bounded by its width
inline constexpr std::size_t MAX_FEATURES =
    std::numeric_limits<std::uint32_t>::digits;

enum class DependencySource : std::uint8_t {
  Base,
  GlobalOutput,
  ExternalSource,
  // The given file of every leaf declaring this leaf
  DeclaringLeaves
};

struct DependencyReference {
  DependencySource source;
  std::uint8_t base;
  const char *filename;
};

inline constexpr std::size_t MAX_DEPENDENCIES_PER_RULE = 6;

struct LeafRule {
  BuildPlan::Action::Type action;
  std::uint8_t base;
  const char *filename;
  TargetGate gate;
  bool is_root;
  // Whether this rule reads the leaves that reach its leaf rather than its leaf
  bool from_dependents;
  bool container_target;
  bool tracks_dependencies;
  std::array<DependencyReference, MAX_DEPENDENCIES_PER_RULE> dependencies;
  std::uint8_t dependency_count;
  // Which selection bit a rule gated on selection reads
  std::uint8_t selector{0};
  // Which class of leaf this rule writes for, which is a dimension of its own
  // rather than one of the gates above, since a rule may be gated on both
  LeafClass kind{0};
  // Which feature bit a rule gated on a feature reads
  std::uint8_t feature{0};
};

inline constexpr std::size_t MAX_LEAF_RULES = 64;
inline constexpr std::size_t MAX_LEAF_ARTIFACTS =
    std::numeric_limits<std::uint32_t>::digits;
// A class is a bit of the bitmap the container rules read, so the classes a
// caller may number are bounded by its width
inline constexpr std::size_t MAX_LEAF_CLASSES =
    std::numeric_limits<std::uint32_t>::digits;

// Which bit of a leaf's target bitmap every rule answers to. More than one rule
// may write one artifact, as two rules sharing a filename under disjoint kind
// gates do, and the bitmap says which artifacts a leaf holds rather than which
// rules ran for it. Those rules therefore share a bit, which is what keeps the
// two ways of reading the bitmap in agreement: what a walk of the tree records
// from a filename, and what a walk of the rules expects of a leaf
struct LeafArtifacts {
  std::array<std::uint8_t, MAX_LEAF_RULES> bit{};
  std::size_t count{0};

  [[nodiscard]] constexpr auto mask(const std::size_t rule_index) const
      -> std::uint32_t {
    return std::uint32_t{1} << this->bit[rule_index];
  }
};

// An artifact is what a filename in a base names, so the rules writing one are
// those agreeing on both. Numbered by first appearance, which is the same
// answer a walk of the tree arrives at by stopping at the first rule matching a
// filename
[[nodiscard]] constexpr auto leaf_artifacts(std::span<const LeafRule> rules)
    -> LeafArtifacts {
  LeafArtifacts result{};
  for (std::size_t index{0}; index < rules.size(); index++) {
    std::size_t canonical{index};
    for (std::size_t other{0}; other < index; other++) {
      if (rules[other].base == rules[index].base &&
          std::string_view{rules[other].filename} ==
              std::string_view{rules[index].filename}) {
        canonical = other;
        break;
      }
    }

    result.bit[index] = (canonical == index)
                            ? static_cast<std::uint8_t>(result.count++)
                            : result.bit[canonical];
  }

  return result;
}

// Whether every rule writing one artifact agrees about what that artifact is to
// the build. A walk of the output tree reads these off the first rule matching
// a filename, since a filename on disk says which artifact it is and nothing
// about which rule wrote it, so rules sharing one disagreeing here would have
// the build read the wrong answer for whichever of them did not come first
[[nodiscard]] constexpr auto
leaf_artifacts_agree(std::span<const LeafRule> rules) -> bool {
  for (std::size_t index{0}; index < rules.size(); index++) {
    for (std::size_t other{0}; other < index; other++) {
      if (rules[other].base != rules[index].base ||
          std::string_view{rules[other].filename} !=
              std::string_view{rules[index].filename}) {
        continue;
      }

      if (rules[other].is_root != rules[index].is_root ||
          rules[other].from_dependents != rules[index].from_dependents ||
          rules[other].container_target != rules[index].container_target ||
          rules[other].tracks_dependencies !=
              rules[index].tracks_dependencies) {
        return false;
      }
    }
  }

  return true;
}

enum class ContainerScope : std::uint8_t {
  AllContainers,
  NonRoot,
  RootOnly,
  // The root, written once rather than once per view, for an artifact that is
  // the same answer whoever asks. Nothing for a tree holding one answer
  // already, which has only the one view to write for
  RootOnlyOnce
};

enum class ContainerDependencyKind : std::uint8_t {
  LeafMetadata,
  ChildContainers,
  AllContainerListings,
  SameContainerTarget,
  // The named file at the output root
  Global
};

struct ContainerDependency {
  ContainerDependencyKind kind;
  const char *filename;
};

inline constexpr std::size_t MAX_CONTAINER_DEPENDENCIES = 4;

struct ContainerRule {
  BuildPlan::Action::Type action;
  std::uint8_t base;
  const char *filename;
  TargetGate gate;
  ContainerScope scope;
  bool only_full_rebuild;
  bool is_listing;
  std::array<ContainerDependency, MAX_CONTAINER_DEPENDENCIES> dependencies;
  std::uint8_t dependency_count;
  // Which feature bit a rule gated on a feature reads
  std::uint8_t feature{0};
};

// What a global answers to, which is what decides when it is written again
enum class GlobalTrigger : std::uint8_t {
  // Written whenever the build is not incremental, whenever it is missing, and
  // whenever a global it reads is written again
  FullRebuild,
  // Written while the token it carries is set, and disposed of once it is not,
  // so what it holds answers to that token rather than to the state. The state
  // cannot vouch for it either way, so it is left out of the probe for globals
  // a build must produce again
  OnTokenPresence
};

// A global carrying no token is derived from its dependencies alone, so there
// is nothing a caller has to hand it
inline constexpr std::uint8_t GLOBAL_NO_TOKEN =
    std::numeric_limits<std::uint8_t>::max();

struct GlobalRule {
  BuildPlan::Action::Type action;
  const char *filename;
  GlobalTrigger trigger;
  // Which of the tokens a build was handed this global writes. What any of them
  // means is settled where they are collected and nowhere here, so a build
  // carrying a version, a label or a note describes all three the same way
  std::uint8_t token{GLOBAL_NO_TOKEN};
  std::array<DependencyReference, MAX_DEPENDENCIES_PER_RULE> dependencies;
  std::uint8_t dependency_count;
};

// One output tree. A namespaced tree holds a segment naming the view an
// artifact was built for between the tree and the path it describes, so that
// one location can hold an answer per kind of caller. A tree that is not
// namespaced holds one answer, which is why the segment is a property of the
// tree rather than of each rule that writes into it
struct DirectoryRule {
  std::string_view name;
  bool namespaced;
  // Whether this is the tree a leaf is identified by. Exactly one tree is, and
  // its paths are what the build reads a leaf's identity and its edges to other
  // leaves off, so a leaf is the same leaf to every tree that describes it
  bool identity{false};
};

// Which tree a recorded key belongs to, the leaf it describes, and which
// artifact of that leaf it is. A key outside every tree names no leaf, which is
// what an empty relative path says
struct LeafBase {
  std::size_t tree;
  std::string_view relative_path;
  std::string_view filename;
};

// Where one tree's artifacts for a leaf begin, as a key is read back against it
struct TreePrefix {
  std::string prefix;
  bool namespaced;
};

class SOURCEMETA_ONE_BUILD_EXPORT BuildState {
public:
  // A fingerprint of everything a build was asked to apply. Not a
  // cryptographic digest: this decides whether an output may be reused, and
  // anybody able to craft colliding inputs can already write to the
  // output directory, so the only collisions worth ruling out are accidental
  // ones. It is the same hash the state keys its own table by, which keeps a
  // cryptography backend off the indexing path, where initialising one costs
  // more than the rest of a cached rebuild put together
  using InputsFingerprint = std::uint64_t;

  // The fingerprint of what a build is applying, over any text describing it
  [[nodiscard]] static auto fingerprint(std::string_view inputs)
      -> InputsFingerprint;

  struct Entry {
    std::filesystem::file_time_type file_mark;
    std::vector<std::filesystem::path> dependencies;
  };

  // How many fields a sidecar entry holds. Fixed, so that an entry costs
  // nothing beyond the fields themselves, and bounded like every other shape
  // the rules are written in
  static constexpr std::size_t SIDECAR_FIELDS{6};

  // What a caller remembers about a source file, beside the record of what was
  // produced from it. The state keeps the fields and hands them back without
  // reading any of them, so which field holds what is settled where they are
  // packed and nowhere here
  struct SidecarEntry {
    std::filesystem::file_time_type file_mark;
    std::array<std::string, SIDECAR_FIELDS> fields;
  };

  BuildState() = default;
  ~BuildState() = default;
  BuildState(BuildState &&) = delete;
  auto operator=(BuildState &&) -> BuildState & = delete;
  BuildState(const BuildState &) = delete;
  auto operator=(const BuildState &) -> BuildState & = delete;

  [[nodiscard]] auto take_lock() const -> std::unique_lock<std::mutex>;

  auto configure(std::span<const LeafRule> leaf_rules,
                 std::span<const DirectoryRule> directories,
                 std::uint32_t rules_fingerprint,
                 const InputsFingerprint &inputs_fingerprint,
                 std::string_view sentinel) -> void;
  auto load(const std::filesystem::path &path,
            std::span<const LeafRule> leaf_rules,
            std::span<const DirectoryRule> directories,
            std::uint32_t rules_fingerprint,
            const InputsFingerprint &inputs_fingerprint,
            std::string_view sentinel) -> void;
  auto save(const std::filesystem::path &path) const -> void;

  [[nodiscard]] auto empty() const -> bool {
    return this->entry_count_ == 0;
  }

  // Whether the state on disk was built from the same inputs this build is
  // applying, which is what makes anything derived from them reusable rather
  // than merely present
  [[nodiscard]] auto built_from_these_inputs() const -> bool {
    return this->inputs_match_;
  }

  [[nodiscard]] auto size() const -> std::size_t {
    return this->entry_count_;
  }

  [[nodiscard]] auto contains(std::string_view key) const -> bool;
  [[nodiscard]] auto entry(std::string_view key) const -> const Entry *;
  auto commit(const std::filesystem::path &path,
              std::vector<std::filesystem::path> dependencies) -> void;
  auto commit(const std::string &source_path, SidecarEntry entry) -> void;
  auto forget(const std::string &key) -> void;
  auto emplace(const std::filesystem::path &path, Entry entry) -> void;
  [[nodiscard]] auto keys() const -> const std::vector<std::string_view> &;

  // What was recorded about a source file, where the record is no older than
  // the file itself
  [[nodiscard]] auto sidecar(const std::string &source_path,
                             std::filesystem::file_time_type mtime) const
      -> const SidecarEntry *;

  // Whether this run committed the key
  [[nodiscard]] auto committed_this_run(std::string_view key) const -> bool;
  // What the previous build recorded for the key, unless this run forgot it
  [[nodiscard]] auto previous_entry(std::string_view key) const
      -> const Entry *;
  // What the previous build recorded for a key this run forgot
  [[nodiscard]] auto forgotten_entry(std::string_view key) const
      -> const Entry *;

  struct TransparentHash {
    using is_transparent = void;

    auto operator()(std::string_view value) const noexcept -> std::size_t {
      return std::hash<std::string_view>{}(value);
    }
  };

  struct TransparentEqual {
    using is_transparent = void;

    auto operator()(std::string_view left,
                    std::string_view right) const noexcept -> bool {
      return left == right;
    }
  };

  [[nodiscard]] auto forgotten_keys() const -> const
      std::unordered_set<std::string, TransparentHash, TransparentEqual> &;

  struct LeafStateEntry {
    std::filesystem::file_time_type root_mtime;
    std::uint32_t target_bitmap;
    bool has_cross_leaf_deps;
  };

  [[nodiscard]] auto leaf_state(const std::string &output,
                                const std::string &relative_path) const
      -> const LeafStateEntry *;

  [[nodiscard]] auto leaf_relative_paths(const std::string &output) const
      -> std::vector<std::string>;

private:
  auto reset_loaded_state() -> void;
  // Reusing the table a previous build wrote, and building one afresh,
  // which answer for the same values either way
  auto
  patch_table(std::vector<std::uint8_t> &slots, std::uint32_t &capacity,
              std::uint32_t &old_pool_size,
              std::unordered_set<std::string, TransparentHash, TransparentEqual>
                  &overlay_updates,
              std::unordered_set<std::string, TransparentHash, TransparentEqual>
                  &sidecar_updates) const -> void;

  // Where a key or a string of the pool is read from, as a patched table
  // addresses what it kept apart from what this build appended
  struct PoolView {
    const std::string &pool;
    std::uint32_t old_pool_size;
    bool can_patch;
  };

  [[nodiscard]] auto patched_slot_key(const std::uint8_t *slot,
                                      const PoolView &view) const
      -> std::string_view;
  [[nodiscard]] auto patched_pool_string(std::size_t &offset,
                                         const PoolView &view) const
      -> std::string;
  // What every leaf of the output holds, read back from the table a previous
  // build wrote where that one may be reused
  auto collect_leaf_index(
      const std::string &pool, std::uint32_t old_pool_size, bool can_patch,
      const std::vector<std::uint8_t> &slots, std::uint32_t capacity,
      std::span<const TreePrefix> trees,
      std::unordered_map<std::string, LeafStateEntry, TransparentHash,
                         TransparentEqual> &save_leaf_index) const -> void;
  // Writing the table and the pool out, which is the whole of the file a
  // build leaves behind
  auto write_table(const std::filesystem::path &path, const std::string &pool,
                   const std::vector<std::uint8_t> &slots,
                   std::uint32_t capacity, std::uint32_t old_pool_size,
                   std::uint32_t total_pool_size, std::uint32_t output_count,
                   std::uint32_t sidecar_count, bool can_patch) const -> void;
  auto rebuild_table(std::string &pool, std::vector<std::uint8_t> &slots,
                     std::uint32_t &capacity, std::uint32_t total_count) const
      -> void;
  // What every tree holds for a leaf begins with one of these, which is what a
  // recorded key is read back against
  [[nodiscard]] auto tree_prefixes(const std::string &output) const
      -> std::vector<TreePrefix>;
  auto index_leaf_target(std::filesystem::file_time_type mtime,
                         std::size_t tree, std::string_view relative_path,
                         std::string_view filename) const -> void;
  auto flag_cross_leaf_dependencies(
      std::string_view owner_relative,
      const std::vector<std::filesystem::path> &dependencies,
      std::span<const TreePrefix> trees) const -> void;
  auto build_leaf_index(const std::string &output) const -> void;
  auto probe_slot(std::string_view key, std::uint8_t kind) const
      -> const std::uint8_t *;
  auto parse_slot_entry(const std::uint8_t *slot) const -> const Entry &;
  auto parse_slot_sidecar_entry(const std::uint8_t *slot) const
      -> const SidecarEntry &;

  std::unique_ptr<sourcemeta::core::FileView> view_;
  const std::uint8_t *view_data_{nullptr};

  std::uint32_t table_capacity_{0};
  const std::uint8_t *table_slots_{nullptr};
  const std::uint8_t *string_pool_{nullptr};

  std::unordered_map<std::string, Entry, TransparentHash, TransparentEqual>
      overlay_;
  std::unordered_set<std::string, TransparentHash, TransparentEqual> deleted_;
  mutable std::unordered_map<std::string, Entry, TransparentHash,
                             TransparentEqual>
      lazy_cache_;

  std::unordered_map<std::string, SidecarEntry, TransparentHash,
                     TransparentEqual>
      sidecar_overlay_;
  mutable std::unordered_map<std::string, SidecarEntry, TransparentHash,
                             TransparentEqual>
      sidecar_lazy_cache_;

  mutable std::mutex mutex_;
  std::filesystem::path loaded_path_;
  std::size_t entry_count_{0};
  std::size_t sidecar_entry_count_{0};
  bool dirty_{false};
  mutable bool keys_stale_{true};
  mutable std::vector<std::string_view> cached_keys_;
  mutable bool leaf_index_stale_{true};
  mutable std::string leaf_index_output_;
  mutable std::unordered_map<std::string, LeafStateEntry, TransparentHash,
                             TransparentEqual>
      leaf_index_cache_;
  const std::uint8_t *persisted_leaf_table_{nullptr};
  std::uint32_t persisted_leaf_count_{0};

  std::span<const LeafRule> leaf_rules_{};
  // Which bit every rule's artifact owns, derived from the rules rather than
  // recorded, since a rule index stops naming an artifact as soon as two rules
  // write one
  LeafArtifacts leaf_artifacts_{};
  // Where the trees live and which of them carry a view, so that a leaf is
  // identified the same way whichever tree an artifact of it sits in
  std::span<const DirectoryRule> directories_{};
  std::uint32_t rules_fingerprint_{0};
  // The inputs the outputs beside this state were built from. The state is
  // written once a build has finished, so it is the only honest record of what
  // was actually applied. They belong here because whatever records them
  // elsewhere is written before the outputs derived from them, so it cannot
  // vouch for itself
  InputsFingerprint inputs_fingerprint_{};
  // Whether the state on disk was built from the same inputs. A run that died
  // partway leaves outputs derived from inputs it never finished applying,
  // while its state still describes the ones before
  bool inputs_match_{false};
  std::string sentinel_separator_{};
};

} // namespace sourcemeta::one

#endif // SOURCEMETA_ONE_BUILD_STATE_H_
