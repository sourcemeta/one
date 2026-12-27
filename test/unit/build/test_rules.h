#ifndef SOURCEMETA_ONE_BUILD_TEST_RULES_H_
#define SOURCEMETA_ONE_BUILD_TEST_RULES_H_

#include <sourcemeta/one/build.h>

#include <array>       // std::array
#include <cstddef>     // std::size_t
#include <cstdint>     // std::uint8_t, std::uint32_t
#include <string_view> // std::string_view

namespace test_rules {

enum : sourcemeta::one::BuildPlan::Action::Type {
  ACTION_PRIMARY,
  ACTION_METADATA,
  ACTION_WEB,
  ACTION_LISTING,
  ACTION_VERSION,
  ACTION_CONFIGURATION,
  ACTION_COMMENT,
  ACTION_ROUTES,
  ACTION_GATE,
  ACTION_REFERENCES,
  ACTION_REVERSE,
  ACTION_VARIANT,
  ACTION_SEARCH,
  ACTION_REMOVE
};

// The one feature a build may set, and the two sets of features a build is
// handed
enum : std::uint8_t { FEATURE_WEB };

inline constexpr std::uint32_t FEATURES_NONE{0};
inline constexpr std::uint32_t FEATURES_WEB{std::uint32_t{1} << FEATURE_WEB};

// What a build hands the globals that write a token
enum : std::uint8_t { TOKEN_VERSION, TOKEN_COMMENT, TOKEN_MODE, TOKEN_COUNT };

// The tokens a build is handed, in the order the rule table names them
inline auto tokens(const std::string_view version,
                   const std::string_view comment, const std::string_view mode)
    -> std::array<std::string_view, TOKEN_COUNT> {
  return {{version, comment, mode}};
}

inline constexpr sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> RULES{
    .leaves = {{
        {.action = ACTION_PRIMARY,
         .base = 0,
         .filename = "primary.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .is_root = true,
         .from_dependents = false,
         .container_target = false,
         .tracks_dependencies = false,
         .dependencies =
             {{{.source = sourcemeta::one::DependencySource::ExternalSource,
                .base = 0,
                .filename = nullptr},
               {.source = sourcemeta::one::DependencySource::GlobalOutput,
                .base = 0,
                .filename = "configuration.json"}}},
         .dependency_count = 2},

        {.action = ACTION_METADATA,
         .base = 1,
         .filename = "metadata.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .is_root = false,
         .from_dependents = false,
         .container_target = true,
         .tracks_dependencies = true,
         .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                            .base = 0,
                            .filename = "primary.bin"}}},
         .dependency_count = 1},

        {.action = ACTION_WEB,
         .base = 1,
         .filename = "web.bin",
         .gate = sourcemeta::one::TargetGate::IfFeature,
         .is_root = false,
         .from_dependents = false,
         .container_target = false,
         .tracks_dependencies = false,
         .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                            .base = 1,
                            .filename = "metadata.bin"}}},
         .dependency_count = 1,
         .feature = FEATURE_WEB},
    }},
    .containers = {{
        {.action = ACTION_LISTING,
         .base = 1,
         .filename = "listing.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .scope = sourcemeta::one::ContainerScope::AllContainers,
         .only_full_rebuild = false,
         .is_listing = true,
         .dependencies =
             {{{.kind = sourcemeta::one::ContainerDependencyKind::LeafMetadata,
                .filename = nullptr},
               {.kind =
                    sourcemeta::one::ContainerDependencyKind::ChildContainers,
                .filename = nullptr}}},
         .dependency_count = 2},
    }},
    .globals = {{
        {.action = ACTION_VERSION,
         .filename = "version.json",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .token = TOKEN_VERSION,
         .dependencies = {},
         .dependency_count = 0},
        {.action = ACTION_CONFIGURATION,
         .filename = "configuration.json",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .dependencies = {},
         .dependency_count = 0},
        {.action = ACTION_COMMENT,
         .filename = "comment.json",
         .trigger = sourcemeta::one::GlobalTrigger::OnTokenPresence,
         .token = TOKEN_COMMENT,
         .dependencies = {},
         .dependency_count = 0},
        {.action = ACTION_ROUTES,
         .filename = "routes.bin",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .token = TOKEN_MODE,
         .dependencies = {{{.source =
                                sourcemeta::one::DependencySource::GlobalOutput,
                            .base = 0,
                            .filename = "configuration.json"}}},
         .dependency_count = 1},
        {.action = ACTION_GATE,
         .filename = "gate.bin",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .dependencies = {{{.source =
                                sourcemeta::one::DependencySource::GlobalOutput,
                            .base = 0,
                            .filename = "routes.bin"}}},
         .dependency_count = 1},
    }},
    .directories = {{{.name = "primary", .namespaced = false, .identity = true},
                     {.name = "secondary", .namespaced = true}}},
    .sentinel = "%",
    .remove_action = ACTION_REMOVE,
};

// The dependents phase reads a slice of a rule set that the one above cannot
// express: the leaf recording what a leaf points at, which the engine expects
// in the primary tree, and the leaf derived from those records alone. It stays
// a separate set so that the produce-phase expectations above are untouched
inline constexpr sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> DEPENDENTS_RULES{
    .leaves = {{
        {.action = ACTION_PRIMARY,
         .base = 0,
         .filename = "primary.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .is_root = true,
         .from_dependents = false,
         .container_target = false,
         .tracks_dependencies = false,
         .dependencies =
             {{{.source = sourcemeta::one::DependencySource::ExternalSource,
                .base = 0,
                .filename = nullptr},
               {.source = sourcemeta::one::DependencySource::GlobalOutput,
                .base = 0,
                .filename = "configuration.json"}}},
         .dependency_count = 2},

        {.action = ACTION_REFERENCES,
         .base = 0,
         .filename = "references.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .is_root = false,
         .from_dependents = false,
         .container_target = false,
         .tracks_dependencies = true,
         .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                            .base = 0,
                            .filename = "primary.bin"}}},
         .dependency_count = 1},

        {.action = ACTION_REVERSE,
         .base = 0,
         .filename = "reverse.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .is_root = false,
         .from_dependents = true,
         .container_target = false,
         .tracks_dependencies = false,
         .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                            .base = 0,
                            .filename = "references.bin"}}},
         .dependency_count = 1},
    }},
    .containers = {{
        {.action = ACTION_LISTING,
         .base = 1,
         .filename = "listing.bin",
         .gate = sourcemeta::one::TargetGate::Always,
         .scope = sourcemeta::one::ContainerScope::AllContainers,
         .only_full_rebuild = false,
         .is_listing = true,
         .dependencies =
             {{{.kind = sourcemeta::one::ContainerDependencyKind::LeafMetadata,
                .filename = nullptr},
               {.kind =
                    sourcemeta::one::ContainerDependencyKind::ChildContainers,
                .filename = nullptr}}},
         .dependency_count = 2},
    }},
    .globals = {{
        {.action = ACTION_VERSION,
         .filename = "version.json",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .token = TOKEN_VERSION,
         .dependencies = {},
         .dependency_count = 0},
        {.action = ACTION_CONFIGURATION,
         .filename = "configuration.json",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .dependencies = {},
         .dependency_count = 0},
        {.action = ACTION_COMMENT,
         .filename = "comment.json",
         .trigger = sourcemeta::one::GlobalTrigger::OnTokenPresence,
         .token = TOKEN_COMMENT,
         .dependencies = {},
         .dependency_count = 0},
        {.action = ACTION_ROUTES,
         .filename = "routes.bin",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .token = TOKEN_MODE,
         .dependencies = {{{.source =
                                sourcemeta::one::DependencySource::GlobalOutput,
                            .base = 0,
                            .filename = "configuration.json"}}},
         .dependency_count = 1},
        {.action = ACTION_GATE,
         .filename = "gate.bin",
         .trigger = sourcemeta::one::GlobalTrigger::FullRebuild,
         .dependencies = {{{.source =
                                sourcemeta::one::DependencySource::GlobalOutput,
                            .base = 0,
                            .filename = "routes.bin"}}},
         .dependency_count = 1},
    }},
    .directories = {{{.name = "primary", .namespaced = false, .identity = true},
                     {.name = "secondary", .namespaced = true}}},
    .sentinel = "%",
    .remove_action = ACTION_REMOVE,
};

// The same set with the derived leaf homed in the other tree, so that a pair
// of expectations differing in exactly one input answers where a dependents
// destination comes from
[[nodiscard]] consteval auto dependents_rules_with_reverse_in_secondary()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{DEPENDENTS_RULES};
  result.leaves[2].base = 1;
  return result;
}

inline constexpr auto DEPENDENTS_RULES_SECONDARY{
    dependents_rules_with_reverse_in_secondary()};

// The first set with nothing recording what a leaf reaches, which a rule set
// where no rule reads the leaves that reach a leaf can do without
[[nodiscard]] consteval auto rules_without_dependents()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.leaves[1].tracks_dependencies = false;
  return result;
}

inline constexpr auto NO_DEPENDENTS_RULES{rules_without_dependents()};

// The first set with a page at the root of the view tree that only builds
// setting the web feature write
[[nodiscard]] consteval auto rules_with_a_web_container()
    -> sourcemeta::one::DeltaRuleSet<3, 2, 5, 2> {
  sourcemeta::one::DeltaRuleSet<3, 2, 5, 2> result{};
  result.leaves = RULES.leaves;
  result.containers[0] = RULES.containers[0];
  result.containers[1] = {
      .action = ACTION_WEB,
      .base = 1,
      .filename = "page.bin",
      .gate = sourcemeta::one::TargetGate::IfFeature,
      .scope = sourcemeta::one::ContainerScope::RootOnly,
      .only_full_rebuild = false,
      .is_listing = false,
      .dependencies =
          {{{.kind =
                 sourcemeta::one::ContainerDependencyKind::SameContainerTarget,
             .filename = "listing.bin"}}},
      .dependency_count = 1,
      .feature = FEATURE_WEB};
  result.globals = RULES.globals;
  result.directories = RULES.directories;
  result.sentinel = RULES.sentinel;
  result.remove_action = RULES.remove_action;
  return result;
}

inline constexpr auto WEB_CONTAINER_RULES{rules_with_a_web_container()};

// The same set with a leaf of the view tree writing what that page is named
[[nodiscard]] consteval auto rules_with_a_leaf_named_as_the_web_container()
    -> sourcemeta::one::DeltaRuleSet<3, 2, 5, 2> {
  auto result{WEB_CONTAINER_RULES};
  result.leaves[1].filename = "page.bin";
  result.leaves[2].dependencies[0].filename = "page.bin";
  return result;
}

inline constexpr auto WEB_CONTAINER_LEAF_NAMESAKE_RULES{
    rules_with_a_leaf_named_as_the_web_container()};

// The same set with the metadata leaf also reading every leaf that declares it

[[nodiscard]] consteval auto rules_with_declaring_leaves()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.leaves[1].dependencies[1] = {
      .source = sourcemeta::one::DependencySource::DeclaringLeaves,
      .base = 0,
      .filename = "primary.bin"};
  result.leaves[1].dependency_count = 2;
  return result;
}

inline constexpr auto DECLARING_RULES{rules_with_declaring_leaves()};

// The same set with two leaves outside the view tree that only the leaves
// selecting them get, each reading the primary leaf
[[nodiscard]] consteval auto rules_with_selected_leaves()
    -> sourcemeta::one::DeltaRuleSet<5, 1, 5, 2> {
  sourcemeta::one::DeltaRuleSet<5, 1, 5, 2> result{};
  result.leaves[0] = RULES.leaves[0];
  result.leaves[1] = RULES.leaves[1];
  result.leaves[2] = RULES.leaves[2];
  result.leaves[3] = {
      .action = ACTION_VARIANT,
      .base = 0,
      .filename = "variant-a.bin",
      .gate = sourcemeta::one::TargetGate::IfSelected,
      .is_root = false,
      .from_dependents = false,
      .container_target = false,
      .tracks_dependencies = false,
      .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                         .base = 0,
                         .filename = "primary.bin"}}},
      .dependency_count = 1,
      .selector = 0};
  result.leaves[4] = {
      .action = ACTION_VARIANT,
      .base = 0,
      .filename = "variant-b.bin",
      .gate = sourcemeta::one::TargetGate::IfSelected,
      .is_root = false,
      .from_dependents = false,
      .container_target = false,
      .tracks_dependencies = false,
      .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                         .base = 0,
                         .filename = "primary.bin"}}},
      .dependency_count = 1,
      .selector = 1};
  result.containers = RULES.containers;
  result.globals = RULES.globals;
  result.directories = RULES.directories;
  result.sentinel = RULES.sentinel;
  result.remove_action = RULES.remove_action;
  return result;
}

inline constexpr auto SELECTED_RULES{rules_with_selected_leaves()};

// Every leaf of a set holding more leaves than a sixteen bit bitmap has bits
inline constexpr std::array<const char *, 18> WIDE_FILENAMES{
    {"primary.bin", "metadata.bin", "web.bin", "wide-03.bin", "wide-04.bin",
     "wide-05.bin", "wide-06.bin", "wide-07.bin", "wide-08.bin", "wide-09.bin",
     "wide-10.bin", "wide-11.bin", "wide-12.bin", "wide-13.bin", "wide-14.bin",
     "wide-15.bin", "wide-16.bin", "wide-17.bin"}};

// The same set grown past what a sixteen bit bitmap holds, every added leaf
// reading the primary leaf
[[nodiscard]] consteval auto rules_with_eighteen_leaves()
    -> sourcemeta::one::DeltaRuleSet<18, 1, 5, 2> {
  sourcemeta::one::DeltaRuleSet<18, 1, 5, 2> result{};
  result.leaves[0] = RULES.leaves[0];
  result.leaves[1] = RULES.leaves[1];
  result.leaves[2] = RULES.leaves[2];
  for (std::size_t index{3}; index < result.leaves.size(); index++) {
    result.leaves[index] = {
        .action = ACTION_VARIANT,
        .base = 0,
        .filename = WIDE_FILENAMES[index],
        .gate = sourcemeta::one::TargetGate::Always,
        .is_root = false,
        .from_dependents = false,
        .container_target = false,
        .tracks_dependencies = false,
        .dependencies = {{{.source = sourcemeta::one::DependencySource::Base,
                           .base = 0,
                           .filename = "primary.bin"}}},
        .dependency_count = 1};
  }

  result.containers = RULES.containers;
  result.globals = RULES.globals;
  result.directories = RULES.directories;
  result.sentinel = RULES.sentinel;
  result.remove_action = RULES.remove_action;
  return result;
}

inline constexpr auto WIDE_RULES{rules_with_eighteen_leaves()};

// A kind the catalog does not hold, which is all it takes to say that a rule
// writes nothing for a leaf of another kind. The underlying type is fixed, so
// every value of it is a value of the enumeration whether or not it is named,
// and this one is deliberately past the last that is, so that a rule set built
// here never aliases one the catalog really holds
inline constexpr sourcemeta::one::LeafClass FOREIGN_KIND{2};

// The same set with the web leaf applying to another kind of leaf. That leaf
// is gated on the web feature already, so this also says that a kind and a gate
// are two dimensions rather than one
[[nodiscard]] consteval auto rules_with_a_leaf_of_another_kind()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.leaves[2].kind = FOREIGN_KIND;
  return result;
}

inline constexpr auto KIND_RULES{rules_with_a_leaf_of_another_kind()};

// The same set with a twin of the primary and metadata leaves for another kind
// of leaf, each writing the filename its counterpart writes. Five rules over
// three artifacts, which is what a kind sharing an artifact with another kind
// looks like, and the only shape under which a rule index stops naming an
// artifact
[[nodiscard]] consteval auto rules_with_a_shared_artifact()
    -> sourcemeta::one::DeltaRuleSet<5, 1, 5, 2> {
  sourcemeta::one::DeltaRuleSet<5, 1, 5, 2> result{};
  result.leaves[0] = RULES.leaves[0];
  result.leaves[1] = RULES.leaves[1];
  result.leaves[2] = RULES.leaves[2];

  result.leaves[3] = RULES.leaves[0];
  result.leaves[3].action = ACTION_VARIANT;
  result.leaves[3].kind = FOREIGN_KIND;

  result.leaves[4] = RULES.leaves[1];
  result.leaves[4].action = ACTION_REFERENCES;
  result.leaves[4].kind = FOREIGN_KIND;

  result.containers = RULES.containers;
  result.globals = RULES.globals;
  result.directories = RULES.directories;
  result.sentinel = RULES.sentinel;
  result.remove_action = RULES.remove_action;
  return result;
}

inline constexpr auto SHARED_ARTIFACT_RULES{rules_with_a_shared_artifact()};

// The same set with a twin of the primary leaf for another kind and nothing
// else, so that a leaf of that kind holds the artifact it is addressed by and
// not the one a listing is built from. A listing naming the second anyway would
// wait on something nothing produces
[[nodiscard]] consteval auto rules_with_a_kind_the_listing_cannot_read()
    -> sourcemeta::one::DeltaRuleSet<4, 1, 5, 2> {
  sourcemeta::one::DeltaRuleSet<4, 1, 5, 2> result{};
  result.leaves[0] = RULES.leaves[0];
  result.leaves[1] = RULES.leaves[1];
  result.leaves[2] = RULES.leaves[2];

  result.leaves[3] = RULES.leaves[0];
  result.leaves[3].action = ACTION_VARIANT;
  result.leaves[3].kind = FOREIGN_KIND;

  result.containers = RULES.containers;
  result.globals = RULES.globals;
  result.directories = RULES.directories;
  result.sentinel = RULES.sentinel;
  result.remove_action = RULES.remove_action;
  return result;
}

inline constexpr auto UNLISTED_KIND_RULES{
    rules_with_a_kind_the_listing_cannot_read()};

// The same set with the web leaf writing the filename the primary leaf writes,
// in the other tree. One name, two artifacts, and only the second of them is
// written under the web feature alone
[[nodiscard]] consteval auto rules_with_a_feature_filename_in_both_trees()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.leaves[2].filename = "primary.bin";
  return result;
}

inline constexpr auto SHARED_FILENAME_RULES{
    rules_with_a_feature_filename_in_both_trees()};

// The same set with the global reading another global's output reading the
// global that writes a token instead
[[nodiscard]] consteval auto rules_with_a_global_reading_a_token_global()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.globals[4].dependencies[0].filename = "comment.json";
  return result;
}

inline constexpr auto TOKEN_READER_RULES{
    rules_with_a_global_reading_a_token_global()};

// The same set with the global reading another global's output also writing
// a token
[[nodiscard]] consteval auto rules_with_a_dependent_global_token()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.globals[4].token = TOKEN_VERSION;
  return result;
}

inline constexpr auto DEPENDENT_TOKEN_RULES{
    rules_with_a_dependent_global_token()};

// The same set with a third tree holding one container at its root that reads
// every listing of the second tree
[[nodiscard]] consteval auto rules_with_a_container_in_another_tree()
    -> sourcemeta::one::DeltaRuleSet<3, 2, 5, 3> {
  sourcemeta::one::DeltaRuleSet<3, 2, 5, 3> result{};
  result.leaves = RULES.leaves;
  result.containers[0] = RULES.containers[0];
  result.containers[1] = {
      .action = ACTION_SEARCH,
      .base = 2,
      .filename = "search.bin",
      .gate = sourcemeta::one::TargetGate::Always,
      .scope = sourcemeta::one::ContainerScope::RootOnly,
      .only_full_rebuild = false,
      .is_listing = false,
      .dependencies =
          {{{.kind =
                 sourcemeta::one::ContainerDependencyKind::AllContainerListings,
             .filename = nullptr}}},
      .dependency_count = 1};
  result.globals = RULES.globals;
  result.directories = {{RULES.directories[0],
                         RULES.directories[1],
                         {.name = "search", .namespaced = true}}};
  result.sentinel = RULES.sentinel;
  result.remove_action = RULES.remove_action;
  return result;
}

inline constexpr auto OTHER_TREE_CONTAINER_RULES{
    rules_with_a_container_in_another_tree()};

// The same set with the metadata leaf and the listing in the tree holding one
// answer, which the web leaf in the other tree then reads
[[nodiscard]] consteval auto rules_with_the_listing_in_the_unnamespaced_tree()
    -> sourcemeta::one::DeltaRuleSet<3, 1, 5, 2> {
  auto result{RULES};
  result.leaves[1].base = 0;
  result.leaves[2].dependencies[0].base = 0;
  result.containers[0].base = 0;
  return result;
}

inline constexpr auto UNNAMESPACED_LISTING_RULES{
    rules_with_the_listing_in_the_unnamespaced_tree()};

} // namespace test_rules

#endif
