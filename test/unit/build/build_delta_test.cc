#include <sourcemeta/core/test.h>
#include <sourcemeta/one/build.h>

#include "build_test_utils.h"
#include "test_rules.h"

#include <array>      // std::array
#include <filesystem> // std::filesystem::path
#include <string>     // std::string

// A build of one unchanging configuration and version
static constexpr sourcemeta::one::BuildState::InputsFingerprint INPUTS{
    0x0123456789abcdefULL};

// The view every expectation in this file was written against, named because a
// namespaced tree always carries a segment
static constexpr std::array<std::string_view, 1> VIEWS{{"public"}};

// A registry declaring one policy is served two ways, so its namespaced tree is
// written twice and everything outside it once
static constexpr std::array<std::string_view, 2> TWO_VIEWS{
    {"public", "private"}};

// Every view holds every leaf, which is what these expectations were written
// against unless one of them says otherwise
static auto everything() -> sourcemeta::one::ViewFilter {
  return [](const std::size_t, const std::string_view) -> bool { return true; };
}

static auto delta_path(const std::string &name) -> std::filesystem::path {
  return std::filesystem::path{BINARY_DIRECTORY} / "delta" / name;
}

TEST(full_empty_registry) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 5);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

// A rule that applies to another kind of leaf writes nothing for this one,
// while every rule that does apply still does
TEST(full_leaf_rule_of_another_kind_is_not_declared) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.configure(
      test_rules::KIND_RULES.leaves, test_rules::KIND_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::KIND_RULES>(), INPUTS,
      test_rules::KIND_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::KIND_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 7);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 5, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_single_leaf) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 8);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(a_leaf_no_view_holds_is_written_outside_the_namespaced_tree_alone) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  // The second view cannot see this leaf, so it holds nothing describing it
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = TWO_VIEWS,
       .visible = [](const std::size_t view, const std::string_view) -> bool {
         return view == 0;
       }})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 9);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  // The listing of a view holding nothing here waits on nothing, so it is ready
  // as soon as anything is
  EXPECT_ACTION_UNORDERED(plan, 3, 0, 2, test_rules::ACTION_PRIMARY,
                          output / "primary" / "foo" / "%" / "primary.bin",
                          "https://example.com/foo",
                          std::filesystem::path{"/"} / "src" / "foo.json",
                          output / "configuration.json");
  EXPECT_ACTION_UNORDERED(
      plan, 3, 1, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "private" / "%" / "listing.bin", "");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin",
      output / "secondary" / "private" / "%" / "listing.bin");
}

TEST(full_single_leaf_across_two_views) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = TWO_VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 11);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  // The unit tree is written once whatever the view count, since nothing in it
  // depends on who is asking
  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION_UNORDERED(plan, 4, 0, 2, test_rules::ACTION_METADATA,
                          output / "secondary" / "private" / "foo" / "%" /
                              "metadata.bin",
                          "https://example.com/foo",
                          output / "primary" / "foo" / "%" / "primary.bin");
  EXPECT_ACTION_UNORDERED(plan, 4, 1, 2, test_rules::ACTION_METADATA,
                          output / "secondary" / "public" / "foo" / "%" /
                              "metadata.bin",
                          "https://example.com/foo",
                          output / "primary" / "foo" / "%" / "primary.bin");

  // Each view's listing reads its own view's children rather than another's
  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 4, test_rules::ACTION_LISTING,
      output / "secondary" / "private" / "%" / "listing.bin", "",
      output / "secondary" / "private" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 4, test_rules::ACTION_WEB,
      output / "secondary" / "private" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "private" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 2, 4, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 3, 4, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin",
      output / "secondary" / "private" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "private" / "foo" / "%" / "web.bin",
      output / "secondary" / "private" / "%" / "listing.bin");
}

TEST(full_single_leaf_without_a_feature_skips_what_it_gates) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_NONE,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Headless"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 7);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Headless", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 5, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_nested_leaf_path) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/a/b/c",
                            .path = "/src/abc.json",
                            .relative_path = "a/b/c",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 8, 10);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "a" / "b" / "c" / "%" / "primary.bin",
                "https://example.com/a/b/c",
                std::filesystem::path{"/"} / "src" / "abc.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "a" / "b" / "c" / "%" /
                    "metadata.bin",
                "https://example.com/a/b/c",
                output / "primary" / "a" / "b" / "c" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "a" / "b" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "a" / "b" / "c" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "a" / "b" / "c" / "%" / "web.bin",
      "https://example.com/a/b/c",
      output / "secondary" / "public" / "a" / "b" / "c" / "%" / "metadata.bin");

  EXPECT_ACTION(plan, 6, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "a" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "a" / "b" / "%" /
                    "listing.bin");

  EXPECT_ACTION(plan, 7, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "a" / "%" / "listing.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "a" / "b" / "c" / "%" / "primary.bin",
      output / "secondary" / "public" / "a" / "b" / "c" / "%" / "metadata.bin",
      output / "secondary" / "public" / "a" / "b" / "c" / "%" / "web.bin",
      output / "secondary" / "public" / "a" / "b" / "%" / "listing.bin",
      output / "secondary" / "public" / "a" / "%" / "listing.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_with_comment_emits_comment_global) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "hello world", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 6);

  EXPECT_ACTION(plan, 0, 0, 3, test_rules::ACTION_COMMENT,
                output / "comment.json", "hello world");
  EXPECT_ACTION(plan, 0, 1, 3, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 2, 3, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "comment.json",
                     output / "routes.bin", output / "gate.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_without_comment_removes_stale_comment) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;

  entries.emplace(output / "comment.json",
                  {.file_mark = MTIME(50), .dependencies = {}});
  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 6);

  // The stale comment goes with the globals it sits beside, so that a global
  // reading it would follow it
  EXPECT_ACTION(plan, 0, 0, 3, test_rules::ACTION_REMOVE,
                output / "comment.json", "");
  EXPECT_ACTION(plan, 0, 1, 3, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 2, 3, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_without_a_feature_removes_what_a_container_held_under_it) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;

  entries.emplace(output / "secondary" / "public" / "%" / "page.bin",
                  {.file_mark = MTIME(50), .dependencies = {}});
  entries.configure(
      test_rules::WEB_CONTAINER_RULES.leaves,
      test_rules::WEB_CONTAINER_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::WEB_CONTAINER_RULES>(),
      INPUTS, test_rules::WEB_CONTAINER_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::WEB_CONTAINER_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_NONE,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Headless"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 5, 6);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Headless", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_REMOVE,
                output / "secondary" / "public" / "%" / "page.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(
    full_without_a_feature_removes_what_a_container_held_despite_a_leaf_namesake) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.emplace(output / "secondary" / "public" / "%" / "page.bin",
                  {.file_mark = MTIME(50), .dependencies = {}});
  entries.configure(test_rules::WEB_CONTAINER_LEAF_NAMESAKE_RULES.leaves,
                    test_rules::WEB_CONTAINER_LEAF_NAMESAKE_RULES.directories,
                    sourcemeta::one::rules_fingerprint<
                        test_rules::WEB_CONTAINER_LEAF_NAMESAKE_RULES>(),
                    INPUTS,
                    test_rules::WEB_CONTAINER_LEAF_NAMESAKE_RULES.sentinel);
  const auto plan{
      sourcemeta::one::delta<test_rules::WEB_CONTAINER_LEAF_NAMESAKE_RULES>(
          {.phase = sourcemeta::one::BuildPhase::Produce,
           .features = test_rules::FEATURES_NONE,
           .entries = entries,
           .output = output,
           .leaves = schemas,
           .incremental = false,
           .tokens = test_rules::tokens("1.0.0", "", "Headless"),
           .limits = {},
           .views = VIEWS,
           .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 7, 8);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Headless", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo", "/src/foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "page.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 5, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "page.bin");

  EXPECT_ACTION(plan, 6, 0, 1, test_rules::ACTION_REMOVE,
                output / "secondary" / "public" / "%" / "page.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "primary" / "foo" / "%" / "primary.bin",
                     output / "secondary" / "public" / "foo" / "%" / "page.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_with_a_feature_writes_what_a_container_holds_under_it) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;

  entries.configure(
      test_rules::WEB_CONTAINER_RULES.leaves,
      test_rules::WEB_CONTAINER_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::WEB_CONTAINER_RULES>(),
      INPUTS, test_rules::WEB_CONTAINER_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::WEB_CONTAINER_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 5, 6);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "%" / "page.bin", "",
                output / "secondary" / "public" / "%" / "listing.bin");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "secondary" / "public" / "%" / "listing.bin",
                     output / "secondary" / "public" / "%" / "page.bin");
}

TEST(full_multiple_leaves_emits_per_leaf_actions) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/a",
                            .path = "/src/a.json",
                            .relative_path = "a",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/b",
                            .path = "/src/b.json",
                            .relative_path = "b",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 11);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION_UNORDERED(plan, 3, 0, 2, test_rules::ACTION_PRIMARY,
                          output / "primary" / "a" / "%" / "primary.bin",
                          "https://example.com/a",
                          std::filesystem::path{"/"} / "src" / "a.json",
                          output / "configuration.json");
  EXPECT_ACTION_UNORDERED(plan, 3, 1, 2, test_rules::ACTION_PRIMARY,
                          output / "primary" / "b" / "%" / "primary.bin",
                          "https://example.com/b",
                          std::filesystem::path{"/"} / "src" / "b.json",
                          output / "configuration.json");

  EXPECT_ACTION_UNORDERED(
      plan, 4, 0, 2, test_rules::ACTION_METADATA,
      output / "secondary" / "public" / "a" / "%" / "metadata.bin",
      "https://example.com/a", output / "primary" / "a" / "%" / "primary.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 4, 1, 2, test_rules::ACTION_METADATA,
      output / "secondary" / "public" / "b" / "%" / "metadata.bin",
      "https://example.com/b", output / "primary" / "b" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 3, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "a" / "%" / "metadata.bin",
      output / "secondary" / "public" / "b" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 3, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "a" / "%" / "web.bin",
      "https://example.com/a",
      output / "secondary" / "public" / "a" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 2, 3, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "b" / "%" / "web.bin",
      "https://example.com/b",
      output / "secondary" / "public" / "b" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "a" / "%" / "primary.bin",
      output / "primary" / "b" / "%" / "primary.bin",
      output / "secondary" / "public" / "a" / "%" / "metadata.bin",
      output / "secondary" / "public" / "b" / "%" / "metadata.bin",
      output / "secondary" / "public" / "a" / "%" / "web.bin",
      output / "secondary" / "public" / "b" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_cached_globals_are_omitted) {
  const auto output{delta_path("cached_globals")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(50));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 4);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 2, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
}

// The fast path decides a leaf is clean by comparing what it holds against
// what the rules ask of it, so a rule of another kind must be absent from both
// sides of that comparison rather than only from what gets declared
TEST(incremental_unchanged_leaf_is_not_dirtied_by_a_rule_of_another_kind) {
  const auto output{delta_path("kind_fast_path")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(50)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", false, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::KIND_RULES.leaves, test_rules::KIND_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::KIND_RULES>(), INPUTS,
      test_rules::KIND_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::KIND_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// A leaf of a kind sharing its artifacts with another kind is built by the
// rules of its own kind, writing the filenames its counterpart writes
TEST(full_shared_artifact_is_written_by_the_rule_of_its_kind) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves descriptions{{.identifier = "https://example.com/foo",
                                 .path = "/src/foo.json",
                                 .relative_path = "foo",
                                 .mtime = MTIME(100),
                                 .kind = test_rules::FOREIGN_KIND}};

  entries.configure(
      test_rules::SHARED_ARTIFACT_RULES.leaves,
      test_rules::SHARED_ARTIFACT_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SHARED_ARTIFACT_RULES>(),
      INPUTS, test_rules::SHARED_ARTIFACT_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SHARED_ARTIFACT_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = descriptions,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 7);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_VARIANT,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_REFERENCES,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 5, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// What a walk of the tree records from a filename has to be what a walk of the
// rules expects of the leaf holding it. A bit per rule made those disagree
// wherever two rules write one artifact, since the walk of the tree stops at
// the first rule naming the filename while the walk of the rules keeps only the
// rules of the leaf's own kind. The leaf then reported a missing artifact and a
// stale one at once, over one correct file, on every build
TEST(incremental_unchanged_leaf_sharing_an_artifact_is_not_dirtied) {
  const auto output{delta_path("shared_artifact_fast_path")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves descriptions{{.identifier = "https://example.com/foo",
                                 .path = "/src/foo.json",
                                 .relative_path = "foo",
                                 .mtime = MTIME(50),
                                 .kind = test_rules::FOREIGN_KIND}};
  ADD_LEAF_ENTRIES(entries, output, "foo", false, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SHARED_ARTIFACT_RULES.leaves,
      test_rules::SHARED_ARTIFACT_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SHARED_ARTIFACT_RULES>(),
      INPUTS, test_rules::SHARED_ARTIFACT_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SHARED_ARTIFACT_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = descriptions,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// A leaf of one kind is clean beside a leaf of another sharing its artifacts,
// which is what says the two kinds do not read each other's rules as their own
TEST(incremental_leaves_of_both_kinds_sharing_artifacts_are_not_dirtied) {
  const auto output{delta_path("shared_artifact_both_kinds")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves leaves{{.identifier = "https://example.com/foo",
                           .path = "/src/foo.json",
                           .relative_path = "foo",
                           .mtime = MTIME(50)},
                          {.identifier = "https://example.com/bar",
                           .path = "/src/bar.json",
                           .relative_path = "bar",
                           .mtime = MTIME(50),
                           .kind = test_rules::FOREIGN_KIND}};
  // The web leaf belongs to the first kind alone, so only the leaf of that kind
  // holds one, which is the asymmetry two kinds sharing two artifacts have
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_LEAF_ENTRIES(entries, output, "bar", false, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SHARED_ARTIFACT_RULES.leaves,
      test_rules::SHARED_ARTIFACT_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SHARED_ARTIFACT_RULES>(),
      INPUTS, test_rules::SHARED_ARTIFACT_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SHARED_ARTIFACT_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = leaves,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "primary" / "bar" / "%" / "primary.bin",
      output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// What a leaf no longer gets has to go away, and what decides that is the
// artifact rather than the rule. A bit per rule had a leaf of one kind dispose
// of every artifact a rule of the other kind writes, so the artifact the two
// kinds share was removed in the very plan that wrote it
TEST(incremental_a_dirty_leaf_keeps_an_artifact_another_kind_also_writes) {
  const auto output{delta_path("shared_artifact_kept_when_dirty")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves descriptions{{.identifier = "https://example.com/foo",
                                 .path = "/src/foo.json",
                                 .relative_path = "foo",
                                 .mtime = MTIME(200),
                                 .kind = test_rules::FOREIGN_KIND}};
  ADD_LEAF_ENTRIES(entries, output, "foo", false, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SHARED_ARTIFACT_RULES.leaves,
      test_rules::SHARED_ARTIFACT_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SHARED_ARTIFACT_RULES>(),
      INPUTS, test_rules::SHARED_ARTIFACT_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SHARED_ARTIFACT_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = descriptions,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 3);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_VARIANT,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_REFERENCES,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// And an artifact no rule of the leaf's kind writes still goes, which is what
// says the fix above did not simply stop disposing of anything
TEST(incremental_a_dirty_leaf_disposes_of_what_its_kind_does_not_write) {
  const auto output{delta_path("shared_artifact_disposed_when_dirty")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves descriptions{{.identifier = "https://example.com/foo",
                                 .path = "/src/foo.json",
                                 .relative_path = "foo",
                                 .mtime = MTIME(200),
                                 .kind = test_rules::FOREIGN_KIND}};
  // The web leaf belongs to the first kind alone, so what this leaf holds is
  // what it would have held before the file became one of another kind
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SHARED_ARTIFACT_RULES.leaves,
      test_rules::SHARED_ARTIFACT_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SHARED_ARTIFACT_RULES>(),
      INPUTS, test_rules::SHARED_ARTIFACT_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SHARED_ARTIFACT_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = descriptions,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 4);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_VARIANT,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_REFERENCES,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_REMOVE,
                output / "secondary" / "public" / "foo" / "%" / "web.bin", "");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// A listing is built from an artifact only one kind of leaf holds, so a
// directory holding both kinds names the leaf that holds one and leaves the
// other out. Naming it anyway would have the listing wait on something nothing
// produces
TEST(full_a_mixed_directory_names_the_leaves_the_listing_can_read) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves leaves{{.identifier = "https://example.com/foo",
                           .path = "/src/foo.json",
                           .relative_path = "foo",
                           .mtime = MTIME(100)},
                          {.identifier = "https://example.com/bar",
                           .path = "/src/bar.json",
                           .relative_path = "bar",
                           .mtime = MTIME(100),
                           .kind = test_rules::FOREIGN_KIND}};

  entries.configure(
      test_rules::UNLISTED_KIND_RULES.leaves,
      test_rules::UNLISTED_KIND_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::UNLISTED_KIND_RULES>(),
      INPUTS, test_rules::UNLISTED_KIND_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::UNLISTED_KIND_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = leaves,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 9);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION_UNORDERED(plan, 3, 0, 2, test_rules::ACTION_VARIANT,
                          output / "primary" / "bar" / "%" / "primary.bin",
                          "https://example.com/bar",
                          std::filesystem::path{"/"} / "src" / "bar.json",
                          output / "configuration.json");
  EXPECT_ACTION_UNORDERED(plan, 3, 1, 2, test_rules::ACTION_PRIMARY,
                          output / "primary" / "foo" / "%" / "primary.bin",
                          "https://example.com/foo",
                          std::filesystem::path{"/"} / "src" / "foo.json",
                          output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "primary" / "bar" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

// And a directory holding nothing but leaves of that kind names none of them
TEST(full_a_directory_the_listing_cannot_read_names_no_leaf) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves descriptions{{.identifier = "https://example.com/foo",
                                 .path = "/src/foo.json",
                                 .relative_path = "foo",
                                 .mtime = MTIME(100),
                                 .kind = test_rules::FOREIGN_KIND}};

  entries.configure(
      test_rules::UNLISTED_KIND_RULES.leaves,
      test_rules::UNLISTED_KIND_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::UNLISTED_KIND_RULES>(),
      INPUTS, test_rules::UNLISTED_KIND_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::UNLISTED_KIND_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = descriptions,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 6);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  // The listing waits on nothing the leaf produces, so it is planned beside it
  EXPECT_ACTION_UNORDERED(plan, 3, 0, 2, test_rules::ACTION_VARIANT,
                          output / "primary" / "foo" / "%" / "primary.bin",
                          "https://example.com/foo",
                          std::filesystem::path{"/"} / "src" / "foo.json",
                          output / "configuration.json");
  EXPECT_ACTION_UNORDERED(plan, 3, 1, 2, test_rules::ACTION_LISTING,
                          output / "secondary" / "public" / "%" / "listing.bin",
                          "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "primary" / "foo" / "%" / "primary.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

// A file edited from one kind into another keeps its place in the catalog and
// changes what the build writes for it, so what the kind it left behind held
// has to go rather than linger
TEST(incremental_a_leaf_of_a_new_kind_sheds_what_that_kind_is_without) {
  const auto output{delta_path("leaf_kind_flip")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves descriptions{{.identifier = "https://example.com/foo",
                                 .path = "/src/foo.json",
                                 .relative_path = "foo",
                                 .mtime = MTIME(200),
                                 .kind = test_rules::FOREIGN_KIND}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::UNLISTED_KIND_RULES.leaves,
      test_rules::UNLISTED_KIND_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::UNLISTED_KIND_RULES>(),
      INPUTS, test_rules::UNLISTED_KIND_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::UNLISTED_KIND_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = descriptions,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 2, 4);

  // The artifact both kinds write stays, written now by the rule of the kind
  // the leaf became
  EXPECT_ACTION_UNORDERED(plan, 0, 0, 2, test_rules::ACTION_VARIANT,
                          output / "primary" / "foo" / "%" / "primary.bin",
                          "https://example.com/foo",
                          std::filesystem::path{"/"} / "src" / "foo.json",
                          output / "configuration.json");
  EXPECT_ACTION_UNORDERED(plan, 0, 1, 2, test_rules::ACTION_LISTING,
                          output / "secondary" / "public" / "%" / "listing.bin",
                          "");

  EXPECT_ACTION_UNORDERED(
      plan, 1, 0, 2, test_rules::ACTION_REMOVE,
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin", "");
  EXPECT_ACTION_UNORDERED(
      plan, 1, 1, 2, test_rules::ACTION_REMOVE,
      output / "secondary" / "public" / "foo" / "%" / "web.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "primary" / "foo" / "%" / "primary.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

// And editing it back gains everything the kind it returned to holds
TEST(incremental_a_leaf_turning_back_gains_what_its_kind_holds) {
  const auto output{delta_path("leaf_kind_flip_back")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(200)}};
  // What the other kind held is the shared artifact and nothing else
  entries.emplace(output / "primary" / "foo" / "%" / "primary.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::UNLISTED_KIND_RULES.leaves,
      test_rules::UNLISTED_KIND_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::UNLISTED_KIND_RULES>(),
      INPUTS, test_rules::UNLISTED_KIND_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::UNLISTED_KIND_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 4);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 2, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_only_the_new_leaf_is_built_beside_an_unchanged_one) {
  const auto output{delta_path("new_leaf_alongside")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(200)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 4);

  // Only the leaf that is new is built. The one already recorded is left alone,
  // which is the whole of what an incremental build buys
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "bar" / "%" / "primary.bin",
                "https://example.com/bar",
                std::filesystem::path{"/"} / "src" / "bar.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
                "https://example.com/bar",
                output / "primary" / "bar" / "%" / "primary.bin");

  // The listing still names both, since what a directory holds is not a
  // function of which of its leaves were rebuilt
  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 2, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "bar" / "%" / "web.bin",
      "https://example.com/bar",
      output / "secondary" / "public" / "bar" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "primary" / "bar" / "%" / "primary.bin",
      output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
      output / "secondary" / "public" / "bar" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_version_global_is_repaired) {
  const auto output{delta_path("missing_version")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "version.json");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  // The repair is the whole plan, since nothing else fell behind
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");
  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_configuration_anchor_is_repaired) {
  const auto output{delta_path("missing_configuration")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "configuration.json");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 3);

  // The repair reaches the globals reading what it writes, and nothing else
  // fell behind
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_global_reading_a_global_is_repaired) {
  const auto output{delta_path("missing_routes")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "routes.bin");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 2, 2);

  // The repair is the whole plan, since nothing else fell behind
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");
  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_dependent_global_is_repaired) {
  const auto output{delta_path("missing_gate")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "gate.bin");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  // The repair is the whole plan, since nothing else fell behind
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");
  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_globals_repair_in_dependency_order) {
  const auto output{delta_path("missing_several")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "version.json");
  std::filesystem::remove(output / "routes.bin");
  std::filesystem::remove(output / "gate.bin");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 3);

  // Each repair waits for the one it reads, so the order is the dependency
  // order rather than the order they were found missing in
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_unrecorded_missing_global_is_not_demanded) {
  const auto output{delta_path("unrecorded_gate")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "gate.bin");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(50));
  entries.emplace(output / "configuration.json",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "version.json",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "routes.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 4);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 2, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
}

TEST(incremental_missing_global_repairs_alone_when_nothing_else_changed) {
  const auto output{delta_path("missing_alone")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto clean_plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};
  EXPECT_EQ(clean_plan.waves.size(), 0);
  EXPECT_EQ(clean_plan.size, 0);

  std::filesystem::remove(output / "version.json");
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);
  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");
}

TEST(limits_zero_disables_check) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/a",
                            .path = "/src/a.json",
                            .relative_path = "a",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/b",
                            .path = "/src/b.json",
                            .relative_path = "b",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/c",
                            .path = "/src/c.json",
                            .relative_path = "c",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/d",
                            .path = "/src/d.json",
                            .relative_path = "d",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {.maximum_direct_directory_entries = 0},
       .views = VIEWS,
       .visible = everything()})};
  EXPECT_EQ(plan.size, 17u);
}

TEST(limits_within_threshold_succeeds) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/a",
                            .path = "/src/a.json",
                            .relative_path = "a",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/b",
                            .path = "/src/b.json",
                            .relative_path = "b",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {.maximum_direct_directory_entries = 5},
       .views = VIEWS,
       .visible = everything()})};
  EXPECT_EQ(plan.size, 11u);
}

TEST(a_named_view_is_a_segment_of_the_namespaced_tree_alone) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  static constexpr std::array<std::string_view, 1> NAMED{{"alpha"}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = NAMED,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 8);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  // The tree that is not namespaced is untouched by the name, which is what
  // makes the segment below a property of the tree rather than of the build
  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "alpha" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "alpha" / "%" / "listing.bin", "",
      output / "secondary" / "alpha" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 1, 2, test_rules::ACTION_WEB,
      output / "secondary" / "alpha" / "foo" / "%" / "web.bin",
      "https://example.com/foo",
      output / "secondary" / "alpha" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "alpha" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "alpha" / "foo" / "%" / "web.bin",
      output / "secondary" / "alpha" / "%" / "listing.bin");
}

TEST(dependents_leaf_without_previous_references_rebuilds_its_own_reverse) {
  const auto output{delta_path("dependents_new_leaf")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  entries.emplace(output / "primary" / "foo" / "%" / "references.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DEPENDENTS_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Dependents,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_REVERSE,
                output / "primary" / "foo" / "%" / "reverse.bin",
                "https://example.com/foo");

  EXPECT_TOTAL_FILES(plan, entries,
                     output / "primary" / "foo" / "%" / "references.bin",
                     output / "primary" / "foo" / "%" / "reverse.bin");
}

TEST(dependents_phase_of_rules_reading_no_dependents_is_empty) {
  const auto output{delta_path("dependents_none_read")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(100)}};

  sourcemeta::one::BuildState entries;
  entries.configure(
      test_rules::NO_DEPENDENTS_RULES.leaves,
      test_rules::NO_DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::NO_DEPENDENTS_RULES>(),
      INPUTS, test_rules::NO_DEPENDENTS_RULES.sentinel);
  // A leaf reaching another, which no rule of this set reads
  entries.commit(output / "primary" / "bar" / "%" / "primary.bin",
                 {output / "primary" / "foo" / "%" / "primary.bin"});

  const auto plan{sourcemeta::one::delta<test_rules::NO_DEPENDENTS_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Dependents,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(plan, entries,
                     output / "primary" / "bar" / "%" / "primary.bin");
}

TEST(dependents_new_reference_rebuilds_the_reverse_of_what_it_points_at) {
  const auto output{delta_path("dependents_added_reference")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  const auto state{output / "state.bin"};
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(100)}};

  sourcemeta::one::BuildState previous;
  previous.emplace(output / "primary" / "foo" / "%" / "references.bin",
                   {.file_mark = MTIME(150), .dependencies = {}});
  previous.emplace(output / "primary" / "bar" / "%" / "references.bin",
                   {.file_mark = MTIME(150), .dependencies = {}});
  previous.configure(
      test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  previous.save(state);

  sourcemeta::one::BuildState entries;
  entries.load(
      state, test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  entries.commit(output / "primary" / "bar" / "%" / "references.bin",
                 {output / "primary" / "foo" / "%" / "primary.bin"});

  const auto plan{sourcemeta::one::delta<test_rules::DEPENDENTS_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Dependents,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_REVERSE,
                output / "primary" / "foo" / "%" / "reverse.bin",
                "https://example.com/foo",
                output / "primary" / "bar" / "%" / "references.bin");

  EXPECT_TOTAL_FILES(plan, entries,
                     output / "primary" / "foo" / "%" / "references.bin",
                     output / "primary" / "bar" / "%" / "references.bin",
                     output / "primary" / "foo" / "%" / "reverse.bin");
}

TEST(dependents_unchanged_references_rebuild_nothing) {
  const auto output{delta_path("dependents_unchanged_reference")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  const auto state{output / "state.bin"};
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(100)}};

  sourcemeta::one::BuildState previous;
  previous.emplace(output / "primary" / "foo" / "%" / "references.bin",
                   {.file_mark = MTIME(150), .dependencies = {}});
  previous.emplace(
      output / "primary" / "bar" / "%" / "references.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "foo" / "%" / "primary.bin"}});
  previous.configure(
      test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  previous.save(state);

  sourcemeta::one::BuildState entries;
  entries.load(
      state, test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  entries.commit(output / "primary" / "bar" / "%" / "references.bin",
                 {output / "primary" / "foo" / "%" / "primary.bin"});

  const auto plan{sourcemeta::one::delta<test_rules::DEPENDENTS_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Dependents,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(plan, entries,
                     output / "primary" / "foo" / "%" / "references.bin",
                     output / "primary" / "bar" / "%" / "references.bin");
}

TEST(dependents_dropped_reference_rebuilds_the_reverse_of_what_it_left) {
  const auto output{delta_path("dependents_dropped_reference")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  const auto state{output / "state.bin"};
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(100)}};

  sourcemeta::one::BuildState previous;
  previous.emplace(output / "primary" / "foo" / "%" / "references.bin",
                   {.file_mark = MTIME(150), .dependencies = {}});
  previous.emplace(
      output / "primary" / "bar" / "%" / "references.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "foo" / "%" / "primary.bin"}});
  previous.configure(
      test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  previous.save(state);

  sourcemeta::one::BuildState entries;
  entries.load(
      state, test_rules::DEPENDENTS_RULES.leaves,
      test_rules::DEPENDENTS_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENTS_RULES>(),
      INPUTS, test_rules::DEPENDENTS_RULES.sentinel);
  entries.commit(output / "primary" / "bar" / "%" / "references.bin", {});

  const auto plan{sourcemeta::one::delta<test_rules::DEPENDENTS_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Dependents,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_REVERSE,
                output / "primary" / "foo" / "%" / "reverse.bin",
                "https://example.com/foo");

  EXPECT_TOTAL_FILES(plan, entries,
                     output / "primary" / "foo" / "%" / "references.bin",
                     output / "primary" / "bar" / "%" / "references.bin",
                     output / "primary" / "foo" / "%" / "reverse.bin");
}

TEST(dependents_destination_follows_the_tree_the_rule_names) {
  const auto output{delta_path("dependents_secondary_destination")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  entries.emplace(output / "primary" / "foo" / "%" / "references.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(test_rules::DEPENDENTS_RULES_SECONDARY.leaves,
                    test_rules::DEPENDENTS_RULES_SECONDARY.directories,
                    sourcemeta::one::rules_fingerprint<
                        test_rules::DEPENDENTS_RULES_SECONDARY>(),
                    INPUTS, test_rules::DEPENDENTS_RULES_SECONDARY.sentinel);
  const auto plan{
      sourcemeta::one::delta<test_rules::DEPENDENTS_RULES_SECONDARY>(
          {.phase = sourcemeta::one::BuildPhase::Dependents,
           .features = test_rules::FEATURES_WEB,
           .entries = entries,
           .output = output,
           .leaves = schemas,
           .incremental = true,
           .tokens = test_rules::tokens("1.0.0", "", "Full"),
           .limits = {},
           .views = VIEWS,
           .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_REVERSE,
                output / "secondary" / "public" / "foo" / "%" / "reverse.bin",
                "https://example.com/foo");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "primary" / "foo" / "%" / "references.bin",
      output / "secondary" / "public" / "foo" / "%" / "reverse.bin");
}

// The dependents phase read the rule deriving reverse edges once and applied it
// to every leaf, so a leaf of a kind no rule derives any for was given them all
// the same. The rule is now resolved per leaf kind
TEST(dependents_a_leaf_of_a_kind_no_rule_derives_edges_for_gets_none) {
  const auto output{delta_path("dependents_foreign_kind")};
  std::filesystem::remove_all(output);
  std::filesystem::create_directories(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves leaves{{.identifier = "https://example.com/foo",
                           .path = "/src/foo.json",
                           .relative_path = "foo",
                           .mtime = MTIME(100)},
                          {.identifier = "https://example.com/bar",
                           .path = "/src/bar.json",
                           .relative_path = "bar",
                           .mtime = MTIME(100),
                           .kind = test_rules::FOREIGN_KIND}};

  entries.configure(test_rules::DEPENDENTS_RULES_SECONDARY.leaves,
                    test_rules::DEPENDENTS_RULES_SECONDARY.directories,
                    sourcemeta::one::rules_fingerprint<
                        test_rules::DEPENDENTS_RULES_SECONDARY>(),
                    INPUTS, test_rules::DEPENDENTS_RULES_SECONDARY.sentinel);
  const auto plan{
      sourcemeta::one::delta<test_rules::DEPENDENTS_RULES_SECONDARY>(
          {.phase = sourcemeta::one::BuildPhase::Dependents,
           .features = test_rules::FEATURES_WEB,
           .entries = entries,
           .output = output,
           .leaves = leaves,
           .incremental = true,
           .tokens = test_rules::tokens("1.0.0", "", "Full"),
           .limits = {},
           .views = VIEWS,
           .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_REVERSE,
                output / "secondary" / "public" / "foo" / "%" / "reverse.bin",
                "https://example.com/foo");

  EXPECT_TOTAL_FILES(plan, entries,
                     output / "secondary" / "public" / "foo" / "%" /
                         "reverse.bin");
}

TEST(limits_exceeded_throws) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/a",
                            .path = "/src/a.json",
                            .relative_path = "a",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/b",
                            .path = "/src/b.json",
                            .relative_path = "b",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/c",
                            .path = "/src/c.json",
                            .relative_path = "c",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::RULES.leaves, test_rules::RULES.directories,
                    sourcemeta::one::rules_fingerprint<test_rules::RULES>(),
                    INPUTS, test_rules::RULES.sentinel);
  try {
    sourcemeta::one::delta<test_rules::RULES>(
        {.phase = sourcemeta::one::BuildPhase::Produce,
         .features = test_rules::FEATURES_WEB,
         .entries = entries,
         .output = output,
         .leaves = schemas,
         .incremental = false,
         .tokens = test_rules::tokens("1.0.0", "", "Full"),
         .limits = {.maximum_direct_directory_entries = 2},
         .views = VIEWS,
         .visible = everything()});
    FAIL();
  } catch (const sourcemeta::one::BuildTooManyDirectoryEntriesError &error) {
    EXPECT_STREQ(error.what(), "Too many entries in a single directory");
  }
}

TEST(full_declaring_leaves_are_read_by_the_leaf_they_name) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  // A declaration naming no leaf contributes nothing
  const TestLeaves schemas{
      {.identifier = "https://example.com/meta",
       .path = "/src/meta.json",
       .relative_path = "meta",
       .mtime = MTIME(100),
       .declares = "https://json-schema.org/draft/2020-12/schema"},
      {.identifier = "https://example.com/user",
       .path = "/src/user.json",
       .relative_path = "user",
       .mtime = MTIME(100),
       .declares = "https://example.com/meta"}};

  entries.configure(
      test_rules::DECLARING_RULES.leaves,
      test_rules::DECLARING_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DECLARING_RULES>(), INPUTS,
      test_rules::DECLARING_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DECLARING_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 11);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "meta" / "%" / "primary.bin",
                "https://example.com/meta",
                std::filesystem::path{"/"} / "src" / "meta.json",
                output / "configuration.json");
  EXPECT_ACTION(plan, 3, 1, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "user" / "%" / "primary.bin",
                "https://example.com/user",
                std::filesystem::path{"/"} / "src" / "user.json",
                output / "configuration.json");

  // The leaf another one declares waits on that other leaf too
  EXPECT_ACTION(plan, 4, 0, 2, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
                "https://example.com/meta",
                output / "primary" / "meta" / "%" / "primary.bin",
                output / "primary" / "user" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 1, 2, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "user" / "%" / "metadata.bin",
                "https://example.com/user",
                output / "primary" / "user" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 3, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 1, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "meta" / "%" / "web.bin",
                "https://example.com/meta",
                output / "secondary" / "public" / "meta" / "%" /
                    "metadata.bin");
  EXPECT_ACTION(plan, 5, 2, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "user" / "%" / "web.bin",
                "https://example.com/user",
                output / "secondary" / "public" / "user" / "%" /
                    "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "meta" / "%" / "primary.bin",
      output / "primary" / "user" / "%" / "primary.bin",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin",
      output / "secondary" / "public" / "meta" / "%" / "web.bin",
      output / "secondary" / "public" / "user" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_declaring_leaves_are_read_in_every_view) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/meta",
                            .path = "/src/meta.json",
                            .relative_path = "meta",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/user",
                            .path = "/src/user.json",
                            .relative_path = "user",
                            .mtime = MTIME(100),
                            .declares = "https://example.com/meta"}};

  entries.configure(
      test_rules::DECLARING_RULES.leaves,
      test_rules::DECLARING_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DECLARING_RULES>(), INPUTS,
      test_rules::DECLARING_RULES.sentinel);
  // The first view cannot see the leaf declaring the other, yet
  // what that declaration says is the same whoever asks
  const auto plan{sourcemeta::one::delta<test_rules::DECLARING_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = TWO_VIEWS,
       .visible = [](const std::size_t view, const std::string_view relative)
           -> bool { return view == 1 || relative != "user"; }})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 14);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "meta" / "%" / "primary.bin",
                "https://example.com/meta",
                std::filesystem::path{"/"} / "src" / "meta.json",
                output / "configuration.json");
  EXPECT_ACTION(plan, 3, 1, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "user" / "%" / "primary.bin",
                "https://example.com/user",
                std::filesystem::path{"/"} / "src" / "user.json",
                output / "configuration.json");

  // Every view reads every leaf declaring the other, including
  // the view that cannot see it
  EXPECT_ACTION(plan, 4, 0, 3, test_rules::ACTION_METADATA,
                output / "secondary" / "private" / "meta" / "%" /
                    "metadata.bin",
                "https://example.com/meta",
                output / "primary" / "meta" / "%" / "primary.bin",
                output / "primary" / "user" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 1, 3, test_rules::ACTION_METADATA,
                output / "secondary" / "private" / "user" / "%" /
                    "metadata.bin",
                "https://example.com/user",
                output / "primary" / "user" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 2, 3, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
                "https://example.com/meta",
                output / "primary" / "meta" / "%" / "primary.bin",
                output / "primary" / "user" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 5, test_rules::ACTION_LISTING,
      output / "secondary" / "private" / "%" / "listing.bin", "",
      output / "secondary" / "private" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "private" / "user" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 1, 5, test_rules::ACTION_WEB,
                output / "secondary" / "private" / "meta" / "%" / "web.bin",
                "https://example.com/meta",
                output / "secondary" / "private" / "meta" / "%" /
                    "metadata.bin");
  EXPECT_ACTION(plan, 5, 2, 5, test_rules::ACTION_WEB,
                output / "secondary" / "private" / "user" / "%" / "web.bin",
                "https://example.com/user",
                output / "secondary" / "private" / "user" / "%" /
                    "metadata.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 5, 3, 5, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 4, 5, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "meta" / "%" / "web.bin",
                "https://example.com/meta",
                output / "secondary" / "public" / "meta" / "%" /
                    "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "meta" / "%" / "primary.bin",
      output / "primary" / "user" / "%" / "primary.bin",
      output / "secondary" / "private" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "private" / "user" / "%" / "metadata.bin",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "private" / "meta" / "%" / "web.bin",
      output / "secondary" / "private" / "user" / "%" / "web.bin",
      output / "secondary" / "public" / "meta" / "%" / "web.bin",
      output / "secondary" / "private" / "%" / "listing.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_new_declaring_leaf_rebuilds_the_leaf_it_names) {
  const auto output{delta_path("new_declaring_leaf")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/meta",
                            .path = "/src/meta.json",
                            .relative_path = "meta",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/user",
                            .path = "/src/user.json",
                            .relative_path = "user",
                            .mtime = MTIME(200),
                            .declares = "https://example.com/meta"}};
  ADD_LEAF_ENTRIES(entries, output, "meta", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::DECLARING_RULES.leaves,
      test_rules::DECLARING_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DECLARING_RULES>(), INPUTS,
      test_rules::DECLARING_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DECLARING_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 6);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "user" / "%" / "primary.bin",
                "https://example.com/user",
                std::filesystem::path{"/"} / "src" / "user.json",
                output / "configuration.json");

  // The unchanged leaf is rebuilt, since it is now declared
  EXPECT_ACTION(plan, 1, 0, 2, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
                "https://example.com/meta",
                output / "primary" / "meta" / "%" / "primary.bin",
                output / "primary" / "user" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 1, 1, 2, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "user" / "%" / "metadata.bin",
                "https://example.com/user",
                output / "primary" / "user" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 3, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 2, 1, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "meta" / "%" / "web.bin",
                "https://example.com/meta",
                output / "secondary" / "public" / "meta" / "%" /
                    "metadata.bin");
  EXPECT_ACTION(plan, 2, 2, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "user" / "%" / "web.bin",
                "https://example.com/user",
                output / "secondary" / "public" / "user" / "%" /
                    "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "meta" / "%" / "primary.bin",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "meta" / "%" / "web.bin",
      output / "primary" / "user" / "%" / "primary.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_unrelated_change_leaves_the_named_leaf_alone) {
  const auto output{delta_path("unrelated_declaration_change")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/meta",
                            .path = "/src/meta.json",
                            .relative_path = "meta",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/user",
                            .path = "/src/user.json",
                            .relative_path = "user",
                            .mtime = MTIME(100),
                            .declares = "https://example.com/meta"},
                           {.identifier = "https://example.com/other",
                            .path = "/src/other.json",
                            .relative_path = "other",
                            .mtime = MTIME(200)}};
  ADD_LEAF_ENTRIES(entries, output, "meta", true, MTIME(150));
  ADD_LEAF_ENTRIES(entries, output, "user", true, MTIME(150));
  ADD_LEAF_ENTRIES(entries, output, "other", true, MTIME(150));
  entries.emplace(
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "meta" / "%" / "primary.bin",
                        output / "primary" / "user" / "%" / "primary.bin"}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::DECLARING_RULES.leaves,
      test_rules::DECLARING_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DECLARING_RULES>(), INPUTS,
      test_rules::DECLARING_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DECLARING_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 4);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "other" / "%" / "primary.bin",
                "https://example.com/other",
                std::filesystem::path{"/"} / "src" / "other.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "other" / "%" /
                    "metadata.bin",
                "https://example.com/other",
                output / "primary" / "other" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin",
      output / "secondary" / "public" / "other" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 2, 1, 2, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "other" / "%" / "web.bin",
                "https://example.com/other",
                output / "secondary" / "public" / "other" / "%" /
                    "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "meta" / "%" / "primary.bin",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "meta" / "%" / "web.bin",
      output / "primary" / "user" / "%" / "primary.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "web.bin",
      output / "primary" / "other" / "%" / "primary.bin",
      output / "secondary" / "public" / "other" / "%" / "metadata.bin",
      output / "secondary" / "public" / "other" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_declaration_switching_rebuilds_both_leaves) {
  const auto output{delta_path("switched_declaration")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/meta",
                            .path = "/src/meta.json",
                            .relative_path = "meta",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/alt",
                            .path = "/src/alt.json",
                            .relative_path = "alt",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/user",
                            .path = "/src/user.json",
                            .relative_path = "user",
                            .mtime = MTIME(200),
                            .declares = "https://example.com/alt"}};
  ADD_LEAF_ENTRIES(entries, output, "meta", true, MTIME(150));
  ADD_LEAF_ENTRIES(entries, output, "alt", true, MTIME(150));
  ADD_LEAF_ENTRIES(entries, output, "user", true, MTIME(150));
  // The previous build had the changed leaf declaring the first
  entries.emplace(
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "meta" / "%" / "primary.bin",
                        output / "primary" / "user" / "%" / "primary.bin"}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::DECLARING_RULES.leaves,
      test_rules::DECLARING_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DECLARING_RULES>(), INPUTS,
      test_rules::DECLARING_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DECLARING_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 8);

  // The leaf it left no longer reads it, so it has nothing to wait on
  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "user" / "%" / "primary.bin",
                "https://example.com/user",
                std::filesystem::path{"/"} / "src" / "user.json",
                output / "configuration.json");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
                "https://example.com/meta",
                output / "primary" / "meta" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 1, 0, 3, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "alt" / "%" / "metadata.bin",
                "https://example.com/alt",
                output / "primary" / "alt" / "%" / "primary.bin",
                output / "primary" / "user" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 1, 1, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "meta" / "%" / "web.bin",
                "https://example.com/meta",
                output / "secondary" / "public" / "meta" / "%" /
                    "metadata.bin");
  EXPECT_ACTION(plan, 1, 2, 3, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "user" / "%" / "metadata.bin",
                "https://example.com/user",
                output / "primary" / "user" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 3, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "alt" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 2, 1, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "alt" / "%" / "web.bin",
                "https://example.com/alt",
                output / "secondary" / "public" / "alt" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 2, 2, 3, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "user" / "%" / "web.bin",
                "https://example.com/user",
                output / "secondary" / "public" / "user" / "%" /
                    "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "meta" / "%" / "primary.bin",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "meta" / "%" / "web.bin",
      output / "primary" / "alt" / "%" / "primary.bin",
      output / "secondary" / "public" / "alt" / "%" / "metadata.bin",
      output / "secondary" / "public" / "alt" / "%" / "web.bin",
      output / "primary" / "user" / "%" / "primary.bin",
      output / "secondary" / "public" / "user" / "%" / "metadata.bin",
      output / "secondary" / "public" / "user" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_removed_declaring_leaf_rebuilds_the_leaf_it_named) {
  const auto output{delta_path("removed_declaring_leaf")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/meta",
                            .path = "/src/meta.json",
                            .relative_path = "meta",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "meta", true, MTIME(150));
  ADD_LEAF_ENTRIES(entries, output, "user", true, MTIME(150));
  // The previous build had the removed leaf declaring the other
  entries.emplace(
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "meta" / "%" / "primary.bin",
                        output / "primary" / "user" / "%" / "primary.bin"}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::DECLARING_RULES.leaves,
      test_rules::DECLARING_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DECLARING_RULES>(), INPUTS,
      test_rules::DECLARING_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DECLARING_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 3, 5);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
                "https://example.com/meta",
                output / "primary" / "meta" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 1, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 1, 1, 2, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "meta" / "%" / "web.bin",
                "https://example.com/meta",
                output / "secondary" / "public" / "meta" / "%" /
                    "metadata.bin");

  EXPECT_ACTION(plan, 2, 0, 2, test_rules::ACTION_REMOVE,
                output / "primary" / "user", "");
  EXPECT_ACTION(plan, 2, 1, 2, test_rules::ACTION_REMOVE,
                output / "secondary" / "public" / "user", "");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "meta" / "%" / "primary.bin",
      output / "secondary" / "public" / "meta" / "%" / "metadata.bin",
      output / "secondary" / "public" / "meta" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_selected_leaves_are_declared_only_where_selected) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  // Each of the first two selects one of the leaves, and the last selects none
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100),
                            .selected = 0b01},
                           {.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(100),
                            .selected = 0b10},
                           {.identifier = "https://example.com/baz",
                            .path = "/src/baz.json",
                            .relative_path = "baz",
                            .mtime = MTIME(100)}};

  entries.configure(
      test_rules::SELECTED_RULES.leaves, test_rules::SELECTED_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SELECTED_RULES>(), INPUTS,
      test_rules::SELECTED_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SELECTED_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 16);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 3, test_rules::ACTION_PRIMARY,
                output / "primary" / "bar" / "%" / "primary.bin",
                "https://example.com/bar",
                std::filesystem::path{"/"} / "src" / "bar.json",
                output / "configuration.json");
  EXPECT_ACTION(plan, 3, 1, 3, test_rules::ACTION_PRIMARY,
                output / "primary" / "baz" / "%" / "primary.bin",
                "https://example.com/baz",
                std::filesystem::path{"/"} / "src" / "baz.json",
                output / "configuration.json");
  EXPECT_ACTION(plan, 3, 2, 3, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 5, test_rules::ACTION_VARIANT,
                output / "primary" / "bar" / "%" / "variant-b.bin",
                "https://example.com/bar",
                output / "primary" / "bar" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 1, 5, test_rules::ACTION_VARIANT,
                output / "primary" / "foo" / "%" / "variant-a.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 2, 5, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
                "https://example.com/bar",
                output / "primary" / "bar" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 3, 5, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "baz" / "%" / "metadata.bin",
                "https://example.com/baz",
                output / "primary" / "baz" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 4, 5, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 5, 0, 4, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
      output / "secondary" / "public" / "baz" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 1, 4, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "bar" / "%" / "web.bin",
                "https://example.com/bar",
                output / "secondary" / "public" / "bar" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 2, 4, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "baz" / "%" / "web.bin",
                "https://example.com/baz",
                output / "secondary" / "public" / "baz" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 3, 4, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "foo" / "%" / "web.bin",
                "https://example.com/foo",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "primary" / "bar" / "%" / "primary.bin",
      output / "primary" / "baz" / "%" / "primary.bin",
      output / "primary" / "foo" / "%" / "variant-a.bin",
      output / "primary" / "bar" / "%" / "variant-b.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "bar" / "%" / "metadata.bin",
      output / "secondary" / "public" / "baz" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "bar" / "%" / "web.bin",
      output / "secondary" / "public" / "baz" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_deselected_leaf_removes_its_target_once_dirty) {
  const auto output{delta_path("deselected_leaf")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  // The leaf changed and no longer selects what it produced before
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(200)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  entries.emplace(
      output / "primary" / "foo" / "%" / "variant-a.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "foo" / "%" / "primary.bin"}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SELECTED_RULES.leaves, test_rules::SELECTED_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SELECTED_RULES>(), INPUTS,
      test_rules::SELECTED_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SELECTED_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 5);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 2, 1, 2, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "foo" / "%" / "web.bin",
                "https://example.com/foo",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  // What the leaf no longer selects goes away rather than lingering
  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_REMOVE,
                output / "primary" / "foo" / "%" / "variant-a.bin", "");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_unselected_target_is_not_expected_by_the_fast_path) {
  const auto output{delta_path("unselected_fast_path")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SELECTED_RULES.leaves, test_rules::SELECTED_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SELECTED_RULES>(), INPUTS,
      test_rules::SELECTED_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SELECTED_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_unchanged_leaf_no_longer_selecting_removes_its_target) {
  const auto output{delta_path("no_longer_selected")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  // Nothing about the leaf changed, yet it no longer selects what it had
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  entries.emplace(
      output / "primary" / "foo" / "%" / "variant-a.bin",
      {.file_mark = MTIME(150),
       .dependencies = {output / "primary" / "foo" / "%" / "primary.bin"}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SELECTED_RULES.leaves, test_rules::SELECTED_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SELECTED_RULES>(), INPUTS,
      test_rules::SELECTED_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SELECTED_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 5);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION_UNORDERED(
      plan, 2, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 2, 1, 2, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "foo" / "%" / "web.bin",
                "https://example.com/foo",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  // What the leaf no longer selects goes away rather than lingering
  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_REMOVE,
                output / "primary" / "foo" / "%" / "variant-a.bin", "");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_newly_selected_target_is_planned_for_an_unchanged_leaf) {
  const auto output{delta_path("newly_selected")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  // Nothing about the leaf changed, yet it now selects a leaf it never had
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100),
                            .selected = 0b01}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SELECTED_RULES.leaves, test_rules::SELECTED_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SELECTED_RULES>(), INPUTS,
      test_rules::SELECTED_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SELECTED_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 2);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_VARIANT,
                output / "primary" / "foo" / "%" / "variant-a.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 0, 1, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "primary" / "foo" / "%" / "variant-a.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_targets_beyond_sixteen_bits_are_recorded) {
  const auto output{delta_path("wide_recorded")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  entries.emplace(output / "primary" / "foo" / "%" / "wide-03.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-04.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-05.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-06.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-07.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-08.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-09.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-10.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-11.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-12.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-13.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-14.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-15.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-16.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-17.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::WIDE_RULES.leaves, test_rules::WIDE_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::WIDE_RULES>(), INPUTS,
      test_rules::WIDE_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::WIDE_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  // Every target is recorded, including those past the sixteenth, so there is
  // nothing to do
  EXPECT_CONSISTENT_PLAN(plan, entries, output, 0, 0);

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "primary" / "foo" / "%" / "wide-03.bin",
      output / "primary" / "foo" / "%" / "wide-04.bin",
      output / "primary" / "foo" / "%" / "wide-05.bin",
      output / "primary" / "foo" / "%" / "wide-06.bin",
      output / "primary" / "foo" / "%" / "wide-07.bin",
      output / "primary" / "foo" / "%" / "wide-08.bin",
      output / "primary" / "foo" / "%" / "wide-09.bin",
      output / "primary" / "foo" / "%" / "wide-10.bin",
      output / "primary" / "foo" / "%" / "wide-11.bin",
      output / "primary" / "foo" / "%" / "wide-12.bin",
      output / "primary" / "foo" / "%" / "wide-13.bin",
      output / "primary" / "foo" / "%" / "wide-14.bin",
      output / "primary" / "foo" / "%" / "wide-15.bin",
      output / "primary" / "foo" / "%" / "wide-16.bin",
      output / "primary" / "foo" / "%" / "wide-17.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_target_beyond_sixteen_bits_is_planned) {
  const auto output{delta_path("wide_missing")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  entries.emplace(output / "primary" / "foo" / "%" / "wide-03.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-04.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-05.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-06.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-07.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-08.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-09.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-10.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-11.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-12.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-13.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-14.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-15.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  entries.emplace(output / "primary" / "foo" / "%" / "wide-16.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::WIDE_RULES.leaves, test_rules::WIDE_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::WIDE_RULES>(), INPUTS,
      test_rules::WIDE_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::WIDE_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  // Only the one target past the sixteenth that was never recorded is built
  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 2);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_VARIANT,
                output / "primary" / "foo" / "%" / "wide-17.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");
  EXPECT_ACTION_UNORDERED(
      plan, 0, 1, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "primary" / "foo" / "%" / "wide-03.bin",
      output / "primary" / "foo" / "%" / "wide-04.bin",
      output / "primary" / "foo" / "%" / "wide-05.bin",
      output / "primary" / "foo" / "%" / "wide-06.bin",
      output / "primary" / "foo" / "%" / "wide-07.bin",
      output / "primary" / "foo" / "%" / "wide-08.bin",
      output / "primary" / "foo" / "%" / "wide-09.bin",
      output / "primary" / "foo" / "%" / "wide-10.bin",
      output / "primary" / "foo" / "%" / "wide-11.bin",
      output / "primary" / "foo" / "%" / "wide-12.bin",
      output / "primary" / "foo" / "%" / "wide-13.bin",
      output / "primary" / "foo" / "%" / "wide-14.bin",
      output / "primary" / "foo" / "%" / "wide-15.bin",
      output / "primary" / "foo" / "%" / "wide-16.bin",
      output / "primary" / "foo" / "%" / "wide-17.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_without_a_feature_disposes_of_its_leaf_artifact_alone) {
  const auto output{delta_path("shared_filename")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", false, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "foo" / "%" / "primary.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::SHARED_FILENAME_RULES.leaves,
      test_rules::SHARED_FILENAME_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::SHARED_FILENAME_RULES>(),
      INPUTS, test_rules::SHARED_FILENAME_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::SHARED_FILENAME_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_NONE,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Headless"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 7, 8);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Headless", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(plan, 5, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "foo" / "%" / "metadata.bin");

  // What shares a filename with it in the other tree is not the feature's
  EXPECT_ACTION(plan, 6, 0, 1, test_rules::ACTION_REMOVE,
                output / "secondary" / "public" / "foo" / "%" / "primary.bin",
                "");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_dependent_global_writes_its_token) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas;

  entries.configure(
      test_rules::DEPENDENT_TOKEN_RULES.leaves,
      test_rules::DEPENDENT_TOKEN_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENT_TOKEN_RULES>(),
      INPUTS, test_rules::DEPENDENT_TOKEN_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DEPENDENT_TOKEN_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = false,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 4, 5);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin",
                "1.0.0", output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_missing_dependent_global_is_repaired_with_its_token) {
  const auto output{delta_path("missing_gate_token")};
  WRITE_GLOBAL_OUTPUTS(output);
  std::filesystem::remove(output / "gate.bin");
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::DEPENDENT_TOKEN_RULES.leaves,
      test_rules::DEPENDENT_TOKEN_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::DEPENDENT_TOKEN_RULES>(),
      INPUTS, test_rules::DEPENDENT_TOKEN_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::DEPENDENT_TOKEN_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 1, 1);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_GATE, output / "gate.bin",
                "1.0.0", output / "routes.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(incremental_a_global_reading_a_token_global_follows_it) {
  const auto output{delta_path("token_reader")};
  WRITE_GLOBAL_OUTPUTS(output);
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};
  ADD_LEAF_ENTRIES(entries, output, "foo", true, MTIME(150));
  ADD_GLOBAL_ENTRIES(entries, output, MTIME(150));
  entries.emplace(output / "secondary" / "public" / "%" / "listing.bin",
                  {.file_mark = MTIME(150), .dependencies = {}});

  entries.configure(
      test_rules::TOKEN_READER_RULES.leaves,
      test_rules::TOKEN_READER_RULES.directories,
      sourcemeta::one::rules_fingerprint<test_rules::TOKEN_READER_RULES>(),
      INPUTS, test_rules::TOKEN_READER_RULES.sentinel);
  const auto plan{sourcemeta::one::delta<test_rules::TOKEN_READER_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = test_rules::FEATURES_WEB,
       .entries = entries,
       .output = output,
       .leaves = schemas,
       .incremental = true,
       .tokens = test_rules::tokens("1.0.0", "Hello", "Full"),
       .limits = {},
       .views = VIEWS,
       .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 2, 2);

  EXPECT_ACTION(plan, 0, 0, 1, test_rules::ACTION_COMMENT,
                output / "comment.json", "Hello");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "comment.json");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin", output / "comment.json",
      output / "primary" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "foo" / "%" / "metadata.bin",
      output / "secondary" / "public" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "%" / "listing.bin");
}

TEST(full_a_container_reads_listings_from_the_tree_they_are_written_into) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/example/foo",
                            .path = "/src/example/foo.json",
                            .relative_path = "example/foo",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::OTHER_TREE_CONTAINER_RULES.leaves,
                    test_rules::OTHER_TREE_CONTAINER_RULES.directories,
                    sourcemeta::one::rules_fingerprint<
                        test_rules::OTHER_TREE_CONTAINER_RULES>(),
                    INPUTS, test_rules::OTHER_TREE_CONTAINER_RULES.sentinel);
  const auto plan{
      sourcemeta::one::delta<test_rules::OTHER_TREE_CONTAINER_RULES>(
          {.phase = sourcemeta::one::BuildPhase::Produce,
           .features = test_rules::FEATURES_WEB,
           .entries = entries,
           .output = output,
           .leaves = schemas,
           .incremental = false,
           .tokens = test_rules::tokens("1.0.0", "", "Full"),
           .limits = {},
           .views = VIEWS,
           .visible = everything()})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 8, 10);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 1, test_rules::ACTION_PRIMARY,
                output / "primary" / "example" / "foo" / "%" / "primary.bin",
                "https://example.com/example/foo",
                std::filesystem::path{"/"} / "src" / "example" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 1, test_rules::ACTION_METADATA,
                output / "secondary" / "public" / "example" / "foo" / "%" /
                    "metadata.bin",
                "https://example.com/example/foo",
                output / "primary" / "example" / "foo" / "%" / "primary.bin");

  EXPECT_ACTION(
      plan, 5, 0, 2, test_rules::ACTION_LISTING,
      output / "secondary" / "public" / "example" / "%" / "listing.bin", "",
      output / "secondary" / "public" / "example" / "foo" / "%" /
          "metadata.bin");
  EXPECT_ACTION(plan, 5, 1, 2, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "example" / "foo" / "%" /
                    "web.bin",
                "https://example.com/example/foo",
                output / "secondary" / "public" / "example" / "foo" / "%" /
                    "metadata.bin");

  EXPECT_ACTION(plan, 6, 0, 1, test_rules::ACTION_LISTING,
                output / "secondary" / "public" / "%" / "listing.bin", "",
                output / "secondary" / "public" / "example" / "%" /
                    "listing.bin");

  // The listings are read where they are written rather than from the tree
  // the container reading them is written into
  EXPECT_ACTION(plan, 7, 0, 1, test_rules::ACTION_SEARCH,
                output / "search" / "public" / "%" / "search.bin", "",
                output / "secondary" / "public" / "example" / "%" /
                    "listing.bin",
                output / "secondary" / "public" / "%" / "listing.bin");

  EXPECT_TOTAL_FILES(
      plan, entries, output / "configuration.json", output / "version.json",
      output / "routes.bin", output / "gate.bin",
      output / "primary" / "example" / "foo" / "%" / "primary.bin",
      output / "secondary" / "public" / "example" / "foo" / "%" /
          "metadata.bin",
      output / "secondary" / "public" / "example" / "foo" / "%" / "web.bin",
      output / "secondary" / "public" / "example" / "%" / "listing.bin",
      output / "secondary" / "public" / "%" / "listing.bin",
      output / "search" / "public" / "%" / "search.bin");
}

TEST(full_a_listing_in_a_tree_holding_one_answer_names_every_leaf) {
  const std::filesystem::path output{"/output"};
  sourcemeta::one::BuildState entries;
  const TestLeaves schemas{{.identifier = "https://example.com/bar",
                            .path = "/src/bar.json",
                            .relative_path = "bar",
                            .mtime = MTIME(100)},
                           {.identifier = "https://example.com/foo",
                            .path = "/src/foo.json",
                            .relative_path = "foo",
                            .mtime = MTIME(100)}};

  entries.configure(test_rules::UNNAMESPACED_LISTING_RULES.leaves,
                    test_rules::UNNAMESPACED_LISTING_RULES.directories,
                    sourcemeta::one::rules_fingerprint<
                        test_rules::UNNAMESPACED_LISTING_RULES>(),
                    INPUTS, test_rules::UNNAMESPACED_LISTING_RULES.sentinel);
  // The only view cannot see one of the leaves
  const auto plan{
      sourcemeta::one::delta<test_rules::UNNAMESPACED_LISTING_RULES>(
          {.phase = sourcemeta::one::BuildPhase::Produce,
           .features = test_rules::FEATURES_WEB,
           .entries = entries,
           .output = output,
           .leaves = schemas,
           .incremental = false,
           .tokens = test_rules::tokens("1.0.0", "", "Full"),
           .limits = {},
           .views = VIEWS,
           .visible = [](const std::size_t, const std::string_view leaf)
               -> bool { return leaf != "bar"; }})};

  EXPECT_CONSISTENT_PLAN(plan, entries, output, 6, 10);

  EXPECT_ACTION(plan, 0, 0, 2, test_rules::ACTION_CONFIGURATION,
                output / "configuration.json", "");
  EXPECT_ACTION(plan, 0, 1, 2, test_rules::ACTION_VERSION,
                output / "version.json", "1.0.0");

  EXPECT_ACTION(plan, 1, 0, 1, test_rules::ACTION_ROUTES, output / "routes.bin",
                "Full", output / "configuration.json");

  EXPECT_ACTION(plan, 2, 0, 1, test_rules::ACTION_GATE, output / "gate.bin", "",
                output / "routes.bin");

  EXPECT_ACTION(plan, 3, 0, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "bar" / "%" / "primary.bin",
                "https://example.com/bar",
                std::filesystem::path{"/"} / "src" / "bar.json",
                output / "configuration.json");
  EXPECT_ACTION(plan, 3, 1, 2, test_rules::ACTION_PRIMARY,
                output / "primary" / "foo" / "%" / "primary.bin",
                "https://example.com/foo",
                std::filesystem::path{"/"} / "src" / "foo.json",
                output / "configuration.json");

  EXPECT_ACTION(plan, 4, 0, 2, test_rules::ACTION_METADATA,
                output / "primary" / "bar" / "%" / "metadata.bin",
                "https://example.com/bar",
                output / "primary" / "bar" / "%" / "primary.bin");
  EXPECT_ACTION(plan, 4, 1, 2, test_rules::ACTION_METADATA,
                output / "primary" / "foo" / "%" / "metadata.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "primary.bin");

  // The listing holds one answer for every caller, so it names the leaf the
  // view cannot see too
  EXPECT_ACTION(plan, 5, 0, 2, test_rules::ACTION_LISTING,
                output / "primary" / "%" / "listing.bin", "",
                output / "primary" / "bar" / "%" / "metadata.bin",
                output / "primary" / "foo" / "%" / "metadata.bin");
  EXPECT_ACTION(plan, 5, 1, 2, test_rules::ACTION_WEB,
                output / "secondary" / "public" / "foo" / "%" / "web.bin",
                "https://example.com/foo",
                output / "primary" / "foo" / "%" / "metadata.bin");

  EXPECT_TOTAL_FILES(plan, entries, output / "configuration.json",
                     output / "version.json", output / "routes.bin",
                     output / "gate.bin",
                     output / "primary" / "bar" / "%" / "primary.bin",
                     output / "primary" / "foo" / "%" / "primary.bin",
                     output / "primary" / "bar" / "%" / "metadata.bin",
                     output / "primary" / "foo" / "%" / "metadata.bin",
                     output / "primary" / "%" / "listing.bin",
                     output / "secondary" / "public" / "foo" / "%" / "web.bin");
}
