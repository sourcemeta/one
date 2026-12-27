#include <sourcemeta/blaze/alterschema.h>
#include <sourcemeta/blaze/compiler.h>
#include <sourcemeta/blaze/configuration.h>
#include <sourcemeta/core/error.h>
#include <sourcemeta/core/io.h>
#include <sourcemeta/core/json.h>
#include <sourcemeta/core/jsonschema.h>
#include <sourcemeta/core/metapack.h>
#include <sourcemeta/core/options.h>
#include <sourcemeta/core/parallel.h>
#include <sourcemeta/core/stacktrace.h>
#include <sourcemeta/core/uri.h>
#include <sourcemeta/core/uritemplate.h>
#include <sourcemeta/core/yaml.h>
#include <sourcemeta/one/build.h>
#include <sourcemeta/one/configuration.h>
#include <sourcemeta/one/resolver.h>
#include <sourcemeta/one/shared.h>
#include <sourcemeta/one/web.h>

#include "explorer.h"
#include "generators.h"
#include "rules.h"

#include <algorithm>     // std::ranges::any_of, std::ranges::sort
#include <array>         // std::array
#include <atomic>        // std::atomic
#include <cassert>       // assert
#include <chrono>        // std::chrono
#include <cstdint>       // std::uint8_t, std::uint32_t
#include <cstdlib>       // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>     // std::exception
#include <filesystem>    // std::filesystem
#include <functional>    // std::reference_wrapper, std::cref
#include <mutex>         // std::mutex, std::scoped_lock
#include <optional>      // std::optional
#include <print>         // std::print, std::println
#include <sstream>       // std::ostringstream
#include <string>        // std::string
#include <string_view>   // std::string_view
#include <unordered_map> // std::unordered_map
#include <unordered_set> // std::unordered_set
#include <vector>        // std::vector

// The argument names the variable being declared, so no parentheses can go
// around it
// NOLINTBEGIN(bugprone-macro-parentheses)
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define PROFILE_INIT(state)                                                    \
  std::pair<                                                                   \
      std::vector<std::pair<std::string_view, std::chrono::milliseconds>>,     \
      std::chrono::steady_clock::time_point>                                   \
      state {                                                                  \
    {}, std::chrono::steady_clock::now()                                       \
  }
// NOLINTEND(bugprone-macro-parentheses)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define PROFILE_END(state, label)                                              \
  (state).first.emplace_back(                                                  \
      (label), std::chrono::duration_cast<std::chrono::milliseconds>(          \
                   std::chrono::steady_clock::now() - (state).second));        \
  (state).second = std::chrono::steady_clock::now()

// Which field of a build state sidecar entry holds what. The state keeps them
// as opaque strings, so the order written here is the only thing deciding it,
// and reading one back reads the same positions
// NOLINTNEXTLINE(cppcoreguidelines-use-enum-class)
enum : std::uint8_t {
  RESOLVED_NEW_IDENTIFIER,
  RESOLVED_ORIGINAL_IDENTIFIER,
  RESOLVED_DIALECT,
  RESOLVED_RELATIVE_PATH,
  RESOLVED_VOCABULARIES,
  RESOLVED_KIND
};

using BuildHandlerFunction = auto (*)(
    const sourcemeta::one::BuildState &,
    const sourcemeta::one::BuildPlan::Action &,
    const sourcemeta::one::BuildDynamicCallback &, sourcemeta::one::Resolver &,
    const sourcemeta::one::Configuration &, const sourcemeta::core::JSON &)
    -> void;

// Indexed by action type, so its size is the number of them rather than a
// count kept in step by hand. Removing an action without removing its handler
// is then too many initialisers rather than a slot nothing reaches, and an
// action added without one is the assertion where this is read
static constexpr std::array<BuildHandlerFunction, sourcemeta::one::ACTION_COUNT>
    HANDLERS{{
        &sourcemeta::one::GenerateMaterialisedSchema::handler,
        &sourcemeta::one::GenerateMaterialisedOpenAPI::handler,
        &sourcemeta::one::GeneratePointerPositions::handler,
        &sourcemeta::one::GenerateFrameLocations::handler,
        &sourcemeta::one::GenerateDependencies::handler,
        &sourcemeta::one::GenerateOpenAPIDependencies::handler,
        &sourcemeta::one::GenerateStats::handler,
        &sourcemeta::one::GenerateHealth::handler,
        &sourcemeta::one::GenerateBundle::handler,
        &sourcemeta::one::GenerateOpenAPIBundle::handler,
        &sourcemeta::one::GenerateEditor::handler,
        &sourcemeta::one::GenerateBlazeTemplateExhaustive::handler,
        &sourcemeta::one::GenerateBlazeTemplateFast::handler,
        &sourcemeta::one::GenerateExplorerSchemaMetadata::handler,
        &sourcemeta::one::GenerateOpenAPIMetadata::handler,
        &sourcemeta::one::GenerateDependents::handler,
        &sourcemeta::one::GenerateOpenAPIDependents::handler,
        &sourcemeta::one::GenerateExplorerSearchIndex::handler,
        &sourcemeta::one::GenerateMCP::handler,
        &sourcemeta::one::GenerateExplorerDirectoryList::handler,
        &sourcemeta::one::GenerateWebIndex::handler,
        &sourcemeta::one::GenerateWebNotFound::handler,
        &sourcemeta::one::GenerateWebDirectory::handler,
        &sourcemeta::one::GenerateWebSchema::handler,
        &sourcemeta::one::GenerateWebOpenAPI::handler,
        &sourcemeta::one::GenerateComment::handler,
        &sourcemeta::one::GenerateConfiguration::handler,
        &sourcemeta::one::GenerateVersion::handler,
        &sourcemeta::one::GenerateURITemplateRoutes::handler,
        &sourcemeta::one::GenerateAuthentication::handler,
        &sourcemeta::one::GenerateLogin::handler,
        &sourcemeta::one::GenerateWebLogin::handler,
#if defined(SOURCEMETA_ONE_ENTERPRISE)
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::Draft4>::handler,
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::Draft6>::handler,
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::Draft7>::handler,
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::Draft201909>::handler,
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::Draft202012>::handler,
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::OpenAPI31>::handler,
        &sourcemeta::one::GenerateConversion<
            sourcemeta::one::SchemaDialect::OpenAPI32>::handler,
#endif
        // Removal is done before anything is dispatched, so it is the one
        // action with nothing to call
        nullptr,
    }};

// Which views hold which leaves, answered by the same gate the server reads
// rather than by a second reading of the policies. The artifact is written here
// before anything is planned, because what a build emits depends on it, and the
// build writes it again with the path validation this skips: an invalid scope
// still refuses the build, one step later than it would have
static auto view_filter_from(
    const sourcemeta::one::Authentication::Table &gate,
    const std::span<const sourcemeta::one::Authentication::RecordedView> table)
    -> sourcemeta::one::ViewFilter {
  return [&gate, table](const std::size_t view,
                        const std::string_view relative) -> bool {
    // A build names its views by position in the table it was handed, which is
    // a fact about this build rather than about who governs what
    assert(view < table.size());
    std::string path;
    path.reserve(relative.size() + 1);
    path.push_back('/');
    path.append(relative);
    return gate.visible(sourcemeta::one::Authentication::Path::relative(path),
                        table[view]);
  };
}

static auto parse_numeric_option(const sourcemeta::core::Options &app,
                                 const std::string_view option)
    -> unsigned long long {
  const auto &raw{app.at(option).front()};
  try {
    return std::stoull(std::string{raw});
  } catch (const std::invalid_argument &) {
    throw sourcemeta::one::OptionInvalidNumericValueError(std::string{option},
                                                          std::string{raw});
  } catch (const std::out_of_range &) {
    throw sourcemeta::one::OptionInvalidNumericValueError(std::string{option},
                                                          std::string{raw});
  }
}

// The selection bits of the rules a leaf gets beyond those every leaf of its
// class gets
static auto
leaf_selection(const sourcemeta::one::Resolver::Entry &entry,
               [[maybe_unused]] const std::string_view uri,
               [[maybe_unused]] const sourcemeta::one::Resolver &resolver)
    -> std::uint32_t {
  std::uint32_t result{0};
  if (entry.evaluate) {
    result |= std::uint32_t{1} << sourcemeta::one::SELECTOR_EVALUATE;
  }

#if defined(SOURCEMETA_ONE_ENTERPRISE)
  result |= sourcemeta::one::conversion_selection(
      entry.dialect,
      sourcemeta::one::is_metaschema(entry.dialect, entry.vocabularies,
                                     resolver.is_dialect(uri)));
#endif

  return result;
}

static auto print_progress(const std::size_t threads,
                           const std::string_view title,
                           const std::string_view prefix,
                           const std::size_t current, const std::size_t total)
    -> void {
  const auto percentage{current * 100 / total};
  // `std::print` writes the whole line under the stream lock, so no extra
  // mutex is needed to keep lines from interleaving
  std::print(stderr, "({:3}%) {}: {} [{}/{}]\n", static_cast<int>(percentage),
             title, prefix, std::this_thread::get_id(), threads);
}

// How long each artifact took to produce, for the run that produced it.
// Nothing is kept for an artifact this run did not touch, as there is no
// comparable time to report for one that was left alone
namespace {

class BuildTimings {
public:
  auto record(const std::filesystem::path &destination,
              const std::chrono::milliseconds duration) -> void {
    const std::scoped_lock guard{this->mutex_};
    this->entries_.emplace_back(destination, duration);
  }

  [[nodiscard]] auto take() -> std::vector<
      std::pair<std::filesystem::path, std::chrono::milliseconds>> {
    const std::scoped_lock guard{this->mutex_};
    return std::move(this->entries_);
  }

private:
  std::vector<std::pair<std::filesystem::path, std::chrono::milliseconds>>
      entries_;
  std::mutex mutex_;
};

} // namespace

// What a resolution failure of a leaf means, which turns on what this instance
// serves at the identity that did not resolve
[[noreturn]] static auto
rethrow_resolution_failure(const sourcemeta::core::SchemaResolutionError &error,
                           const sourcemeta::one::Resolver::Entry &entry,
                           const sourcemeta::one::Resolver &resolver) -> void {
  // An identity the schema half of the resolver answers nothing for may still
  // be one this instance serves as a description, which the schema either
  // names as its dialect or reaches
  if (resolver.kind_of(error.identifier()) ==
      sourcemeta::one::LeafKind::OpenAPI) {
    // Only a reference is spelled by a member of a schema, so only one of the
    // two has a place to name
    if (error.location().empty()) {
      throw sourcemeta::one::ResolverSchemaDialectIsOpenAPIError(
          entry.path, sourcemeta::core::JSON::String{error.identifier()});
    }

    sourcemeta::core::JSON::String reference{error.identifier()};
    if (error.fragment().has_value()) {
      reference.push_back('#');
      reference.append(error.fragment().value());
    }

    throw sourcemeta::one::ResolverSchemaReferenceToOpenAPIError(
        entry.path, std::move(reference), error.location());
  }

  throw sourcemeta::core::FileError<sourcemeta::core::SchemaResolutionError>(
      entry.path, error);
}

static auto execute_plan(sourcemeta::one::BuildState &entries,
                         const std::filesystem::path &canonical_output,
                         sourcemeta::one::Resolver &resolver,
                         const sourcemeta::one::Configuration &configuration,
                         const sourcemeta::core::JSON &raw_configuration,
                         const std::size_t concurrency,
                         sourcemeta::one::BuildPlan &plan,
                         const std::string_view label, BuildTimings *timings)
    -> void {
  // Give it a generous thread stack size, otherwise we might overflow
  // the small-by-default thread stack with Blaze
  constexpr auto THREAD_STACK_SIZE{8 * 1024 * 1024};
  std::atomic<std::size_t> progress_counter{0};
  for (auto &wave : plan.waves) {
    sourcemeta::core::parallel_for_each(
        wave.begin(), wave.end(),
        [&](auto &action, const auto threads, const auto) {
          const auto current{
              progress_counter.fetch_add(1, std::memory_order_relaxed) + 1};
          const std::string_view destination_view{action.destination.native()};
          const auto relative_path{
              destination_view.substr(canonical_output.native().size() + 1)};

          if (action.type == sourcemeta::one::ACTION_REMOVE) {
            print_progress(threads, "Disposing", relative_path, current,
                           plan.size);
            std::filesystem::remove_all(action.destination);
            const auto lock{entries.take_lock()};
            entries.forget(action.destination.native());
            return;
          }

          print_progress(threads, label, relative_path, current, plan.size);
          const auto handler{HANDLERS[static_cast<std::uint8_t>(action.type)]};
          assert(handler);
          // Timed from out here so that what is reported covers everything
          // producing the artifact takes, serialising and compressing it
          // included, and so that every kind of artifact is measured the
          // same way
          const auto timestamp_start{std::chrono::steady_clock::now()};
          try {
            handler(
                entries, action,
                [&action](const auto &path) {
                  action.dependencies.emplace_back(path);
                },
                resolver, configuration, raw_configuration);
          } catch (const sourcemeta::core::SchemaResolutionError &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              rethrow_resolution_failure(error, *entry, resolver);
            }

            throw;
          } catch (const sourcemeta::core::SchemaReferenceError &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              throw sourcemeta::core::FileError<
                  sourcemeta::core::SchemaReferenceError>(entry->path, error);
            }

            throw;
          } catch (const sourcemeta::core::SchemaReferenceObjectResourceError
                       &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              throw sourcemeta::core::FileError<
                  sourcemeta::core::SchemaReferenceObjectResourceError>(
                  entry->path, error);
            }

            throw;
          } catch (const sourcemeta::core::OpenAPIError &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              throw sourcemeta::core::FileError<sourcemeta::core::OpenAPIError>(
                  entry->path, error);
            }

            throw;
          } catch (const sourcemeta::core::OpenAPIReferenceError &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              throw sourcemeta::core::FileError<
                  sourcemeta::core::OpenAPIReferenceError>(entry->path, error);
            }

            throw;
          } catch (const sourcemeta::core::SchemaVocabularyError &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              throw sourcemeta::core::FileError<
                  sourcemeta::core::SchemaVocabularyError>(entry->path, error);
            }

            throw;
          } catch (const sourcemeta::blaze::CompilerInvalidRegexError &error) {
            const auto *entry{
                action.data.empty() ? nullptr : &resolver.entry(action.data)};
            if (entry) {
              throw sourcemeta::core::FileError<
                  sourcemeta::blaze::CompilerInvalidRegexError>(entry->path,
                                                                error);
            }

            throw;
          }

          // A handler is free to decide there is nothing to serve and take its
          // destination away, and what was never left behind is not something
          // to report a time for
          if (timings != nullptr &&
              std::filesystem::exists(action.destination)) {
            timings->record(
                action.destination,
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - timestamp_start));
          }

          const auto lock{entries.take_lock()};
          entries.commit(action.destination, std::move(action.dependencies));
        },
        concurrency, THREAD_STACK_SIZE);
  }
}

constexpr std::string_view USAGE_DETAILS{R"EOF(
Global Options:

   --help, -h                     Print this help information and quit
   --configuration, -g            Print the resolved configuration and quit
   --resolve-schema, -r <uri>     Resolve a URI to its schema path and quit
   --skip-banner, -s              Skip the startup banner

Index Options:

   --verbose, -v                  Enable verbose output
   --deterministic, -d            Stable (but slower) log output across platforms
   --concurrency, -c <number>     Set the number of concurrent threads
   --profile, -p                  Output information about slowest steps
   --time, -t                     Output high-level timing information
   --comment, -m <text>           Attach a comment to the build

Advanced Options:

   --maximum-direct-directory-entries <number>

     Set the maximum number of direct entries in a directory listing

Output Directory:

   The output directory is owned by the indexer. Do NOT:

   - Manually modify, add, or delete any file inside it
   - Sync content into it or partially restore it from a backup
   - Run concurrent indexer invocations over the same output

For more documentation, visit https://one.sourcemeta.com
)EOF"};

struct DetectedSchema {
  std::filesystem::path collection_relative_path;
  std::reference_wrapper<const sourcemeta::one::Configuration::Collection>
      collection;
  std::filesystem::path path;
  std::filesystem::file_time_type mtime;
};

// Which files of the collections the configuration names are candidates for
// the catalog
static auto
detect_schemas(const sourcemeta::one::Configuration &configuration,
               const std::unordered_set<std::string> &configuration_files,
               const bool deterministic) -> std::vector<DetectedSchema> {
  std::vector<DetectedSchema> detected_schemas;
  for (const auto &pair : configuration.entries) {
    const auto *collection{
        std::get_if<sourcemeta::one::Configuration::Collection>(&pair.second)};
    if (collection == nullptr) {
      continue;
    }

    if (!std::filesystem::is_directory(collection->absolute_path)) {
      continue;
    }

    for (auto iterator =
             std::filesystem::recursive_directory_iterator{
                 collection->absolute_path};
         iterator != std::filesystem::recursive_directory_iterator{};
         ++iterator) {
      const auto &entry{*iterator};

      if (std::ranges::any_of(collection->ignore, [&entry](
                                                      const auto &ignore_path) {
            return sourcemeta::core::is_under_path(entry.path(), ignore_path);
          })) {
        if (entry.is_directory()) {
          iterator.disable_recursion_pending();
        }
        continue;
      }

      const auto is_symlink{entry.is_symlink()};
      if (is_symlink && entry.is_directory()) {
        throw sourcemeta::one::CollectionSymlinkError{entry.path()};
      }

      if (!is_symlink && !entry.is_regular_file()) {
        continue;
      }

      const auto entry_path{entry.path().string()};
      if (!std::ranges::any_of(collection->extension,
                               [&entry, &entry_path](const auto &extension) {
                                 return extension.empty()
                                            ? !entry.path().has_extension()
                                            : entry_path.ends_with(extension);
                               })) {
        continue;
      }

      if (is_symlink) {
        throw sourcemeta::one::CollectionSymlinkError{entry.path()};
      }

      // Only schema-extension files can be configuration files, so the
      // canonicalisation (per-component syscalls) is deferred until after the
      // cheap extension filter has rejected everything else
      if (configuration_files.contains(
              std::filesystem::weakly_canonical(entry.path()).native())) {
        continue;
      }

      if (!deterministic) {
        std::println(stderr, "Detecting: {} (#{})", entry.path().string(),
                     detected_schemas.size() + 1);
      }

      detected_schemas.push_back({.collection_relative_path = pair.first,
                                  .collection = std::cref(*collection),
                                  .path = entry.path(),
                                  .mtime = entry.last_write_time()});
    }
  }

  return detected_schemas;
}

static auto index_main(const std::string_view &program,
                       const sourcemeta::core::Options &app) -> int {
  if (app.contains("help")) {
    if (!app.contains("skip-banner")) {
      std::println("Sourcemeta One {} v{}\n", sourcemeta::one::edition(),
                   sourcemeta::one::version());
    }

    std::println("Usage: {} <one.json> <path/to/output/directory>",
                 std::filesystem::path{program}.filename().string());
    std::print("{}", USAGE_DETAILS);
    return EXIT_SUCCESS;
  }

  if (app.positional().size() != 2) {
    if (!app.contains("skip-banner")) {
      std::println(stderr, "Sourcemeta One {} v{}\n",
                   sourcemeta::one::edition(), sourcemeta::one::version());
    }

    std::println(stderr, "Usage: {} <one.json> <path/to/output/directory>",
                 std::filesystem::path{program}.filename().string());
    std::print(stderr, "{}", USAGE_DETAILS);
    return EXIT_FAILURE;
  }

  if (!app.contains("skip-banner")) {
    std::println(stderr, "Sourcemeta One {} v{}", sourcemeta::one::edition(),
                 sourcemeta::one::version());
  }

  PROFILE_INIT(profiling);

  /////////////////////////////////////////////////////////////////////////////
  // (1) Parse the output directory
  /////////////////////////////////////////////////////////////////////////////

  const auto output_path{
      sourcemeta::core::weakly_canonical(app.positional().at(1))};

  if (std::filesystem::exists(output_path) &&
      !std::filesystem::is_directory(output_path)) {
    throw sourcemeta::core::IOFileAlreadyExistsError{output_path};
  }

  std::println(stderr, "Writing output to: {}", output_path.string());

  /////////////////////////////////////////////////////////////////////////////
  // (2) Process the configuration file
  /////////////////////////////////////////////////////////////////////////////

  const auto configuration_path{
      sourcemeta::core::canonical(app.positional().at(0))};
  std::println(stderr, "Using configuration: {}", configuration_path.string());
  std::unordered_set<std::string> configuration_files;
  const auto raw_configuration{sourcemeta::one::Configuration::read(
      configuration_path, SOURCEMETA_ONE_SELF, configuration_files)};

  if (app.contains("configuration")) {
    std::ostringstream configuration_output;
    sourcemeta::core::prettify(raw_configuration, configuration_output);
    std::println("{}", configuration_output.str());
    return EXIT_SUCCESS;
  }

  auto configuration{sourcemeta::one::Configuration::parse(
      raw_configuration, configuration_path, configuration_path.parent_path())};

  /////////////////////////////////////////////////////////////////////////////
  // (3) Resolve a URI to a schema filesystem path
  /////////////////////////////////////////////////////////////////////////////

  if (app.contains("resolve-schema")) {
    const auto &resolve_schema_value{app.at("resolve-schema").front()};
    sourcemeta::core::URI input_uri{""};
    try {
      input_uri = sourcemeta::core::URI{resolve_schema_value};
    } catch (const sourcemeta::core::URIParseError &) {
      throw sourcemeta::one::OptionInvalidURIValueError(
          "resolve-schema", std::string{resolve_schema_value});
    }

    std::println(stderr, "Resolving schema for URI: {}", input_uri.recompose());
    const auto result{configuration.resolve_schema(input_uri)};
    if (result.has_value()) {
      std::println("{}", result.value().string());
      return EXIT_SUCCESS;
    }

    return EXIT_FAILURE;
  }

  // Resolving a single URI reads the collection a schema lives in, and never
  // the mappings, so this stays out of the way of that lookup
  const auto resolve_targets{
      sourcemeta::one::rebase_resolve_targets(configuration)};

  /////////////////////////////////////////////////////////////////////////////
  // (4) Prepare the output directory and load previous state
  /////////////////////////////////////////////////////////////////////////////

  std::filesystem::create_directories(output_path);
  const auto canonical_output{std::filesystem::canonical(output_path)};

  sourcemeta::one::BuildState entries;
  const auto state_path{canonical_output / "state.bin"};
  // What this build is being asked to apply: the configuration exactly as the
  // anchor records it, and what identifies the build applying it, which
  // accounts for the version, the dependencies it was built against and the
  // revision it came from. A fingerprint over both, so that a state
  // describing one never vouches for work done under another
  std::ostringstream inputs_text;
  sourcemeta::core::prettify(raw_configuration, inputs_text);
  inputs_text << sourcemeta::one::build_identity();
  const auto inputs_fingerprint{
      sourcemeta::one::BuildState::fingerprint(inputs_text.str())};

  entries.load(
      state_path, sourcemeta::one::INDEX_RULES.leaves,
      sourcemeta::one::INDEX_RULES.directories,
      sourcemeta::one::rules_fingerprint<sourcemeta::one::INDEX_RULES>(),
      inputs_fingerprint, sourcemeta::one::INDEX_RULES.sentinel);

  // Only trust on-disk files when the state was loaded successfully,
  // otherwise the entries map and the on-disk artefacts are out of sync

  std::string current_version;
  const auto this_version{sourcemeta::one::version()};
  const auto version_path{canonical_output / "version.json"};
  if (!entries.empty() && entries.built_from_these_inputs() &&
      std::filesystem::exists(version_path)) {
    const auto version_json{sourcemeta::core::read_json(version_path)};
    current_version = version_json.to_string();
  }

  // Both of these records are written early, while everything derived from
  // them is written later and the state only once the whole build has
  // finished. So one of them matching what this build is applying is not on
  // its own evidence that it was ever applied: a run that died in between
  // leaves exactly that. The state carries what it was built from, and only
  // that agreeing makes either record worth reading
  auto current_configuration{sourcemeta::core::JSON{nullptr}};
  const auto configuration_json_path{canonical_output / "configuration.json"};
  if (!entries.empty() && entries.built_from_these_inputs() &&
      std::filesystem::exists(configuration_json_path)) {
    current_configuration =
        sourcemeta::core::read_json(configuration_json_path);
  }

  const std::string comment{app.contains("comment")
                                ? std::string{app.at("comment").at(0)}
                                : std::string{}};
  const auto build_type{configuration.html.has_value()
                            ? (configuration.html->experimental
                                   ? sourcemeta::one::MODE_EXPERIMENTAL
                                   : sourcemeta::one::MODE_FULL)
                            : sourcemeta::one::MODE_HEADLESS};
  const std::string_view mode_label{
      build_type == sourcemeta::one::MODE_EXPERIMENTAL ? "Experimental"
      : build_type == sourcemeta::one::MODE_FULL       ? "Full"
                                                       : "Headless"};
  const std::uint32_t features{build_type == sourcemeta::one::MODE_FULL
                                   ? std::uint32_t{1}
                                         << sourcemeta::one::FEATURE_WEB
                                   : std::uint32_t{0}};

  // Mainly to not screw up the logs
  std::mutex mutex;
  const auto concurrency{app.contains("concurrency")
                             ? parse_numeric_option(app, "concurrency")
                             : std::thread::hardware_concurrency()};

  PROFILE_END(profiling, "Startup");

  /////////////////////////////////////////////////////////////////////////////
  // (5) First pass to locate all of the schemas we will be indexing
  // NOTE: No files are generated. We only want to know what's out there
  /////////////////////////////////////////////////////////////////////////////

  const auto deterministic{app.contains("deterministic")};
  auto detected_schemas{
      detect_schemas(configuration, configuration_files, deterministic)};

  if (deterministic) {
    std::ranges::sort(detected_schemas, [](const auto &left,
                                           const auto &right) {
      const auto left_key{
          left.collection_relative_path /
          left.path.lexically_relative(left.collection.get().absolute_path)};
      const auto right_key{
          right.collection_relative_path /
          right.path.lexically_relative(right.collection.get().absolute_path)};
      return left_key < right_key;
    });
    std::size_t count{0};
    for (const auto &detected : detected_schemas) {
      std::println(stderr, "Detecting: {} (#{})", detected.path.string(),
                   ++count);
    }
  }

  PROFILE_END(profiling, "Detect");

  /////////////////////////////////////////////////////////////////////////////
  // (6) Resolve all detected schemas in parallel
  /////////////////////////////////////////////////////////////////////////////

  sourcemeta::one::Resolver resolver{configuration};
  resolver.reserve(detected_schemas.size());

  // Phase 1: populate resolver from cache for unchanged source files.

  // Skip the cache entirely if the configuration changed, as cached
  // identifiers and paths may no longer be valid
  const auto incremental{raw_configuration == current_configuration &&
                         current_version == this_version};
  // What the cache has to say about each detected schema, before deciding
  // which of those answers still stand
  std::vector<const sourcemeta::one::BuildState::SidecarEntry *> cached_entries;
  cached_entries.reserve(detected_schemas.size());
  for (const auto &detected : detected_schemas) {
    cached_entries.push_back(
        incremental ? entries.sidecar(detected.path.native(), detected.mtime)
                    : nullptr);
  }

  // Which keyword introduces an identifier is what a schema's dialect says, so
  // an answer settled against a dialect that has since changed is no answer at
  // all, however untouched the file that gave it. A dialect this catalog holds
  // is one of these very files, so a cached answer stands only while the
  // answer for the file serving its dialect stands too, and a chain of
  // dialects settles by letting each one that falls take its dependants with
  // it. An official dialect, and a leaf that carries none, rest on nothing
  // here
  std::unordered_map<std::string_view, std::size_t> providers;
  std::unordered_map<std::string_view, std::vector<std::size_t>> dependants;
  for (std::size_t index = 0; index < cached_entries.size(); ++index) {
    const auto *cached{cached_entries[index]};
    if (cached == nullptr) {
      continue;
    }

    providers.emplace(cached->fields[RESOLVED_NEW_IDENTIFIER], index);
    const auto &dialect{cached->fields[RESOLVED_DIALECT]};
    if (!dialect.empty() && !sourcemeta::core::schema_is_known(dialect)) {
      dependants[dialect].push_back(index);
    }
  }

  std::vector<std::size_t> falling;
  for (const auto &dialect : dependants) {
    if (!providers.contains(dialect.first)) {
      falling.insert(falling.cend(), dialect.second.cbegin(),
                     dialect.second.cend());
    }
  }

  while (!falling.empty()) {
    const auto index{falling.back()};
    falling.pop_back();
    if (cached_entries[index] == nullptr) {
      continue;
    }

    const std::string_view identity{
        cached_entries[index]->fields[RESOLVED_NEW_IDENTIFIER]};
    cached_entries[index] = nullptr;
    const auto match{dependants.find(identity)};
    if (match != dependants.cend()) {
      falling.insert(falling.cend(), match->second.cbegin(),
                     match->second.cend());
    }
  }

  std::vector<std::reference_wrapper<const DetectedSchema>> uncached_schemas;
  for (std::size_t index = 0; index < detected_schemas.size(); ++index) {
    const auto &detected{detected_schemas[index]};
    const auto *cached{cached_entries[index]};
    if (cached != nullptr) {
      const auto &collection{detected.collection.get()};
      const auto &relative_path{cached->fields[RESOLVED_RELATIVE_PATH]};
      resolver.emplace(
          cached->fields[RESOLVED_NEW_IDENTIFIER],
          sourcemeta::one::Resolver::Entry{
              .path = detected.path,
              .relative_path = relative_path,
              .mtime = detected.mtime,
              .evaluate =
                  sourcemeta::one::Configuration::should_evaluate(collection),
              .cache_path = canonical_output / "schemas" / relative_path / "%" /
                            "data.metapack",
              .dialect = cached->fields[RESOLVED_DIALECT],
              .vocabularies = !cached->fields[RESOLVED_VOCABULARIES].empty(),
              .original_identifier =
                  cached->fields[RESOLVED_ORIGINAL_IDENTIFIER],
              .collection = &collection,
              .kind = static_cast<sourcemeta::one::LeafKind>(
                  cached->fields[RESOLVED_KIND].front() - '0')});
    } else {
      uncached_schemas.emplace_back(detected);
    }
  }

  // Phase 2: resolve uncached schemas and commit to cache.
  //
  // What a schema declares as its identifier is introduced by a keyword that
  // only its dialect names, so a schema naming a dialect this catalog itself
  // holds cannot settle its identity until that dialect is registered. A pass
  // that cannot settle one therefore registers nothing for it and leaves it
  // for the next pass, rather than taking the identifier its path implies and
  // making what the registry serves depend on the order files arrived in.
  //
  // Every pass registers at least one more schema or none at all, so a chain
  // of dialects settles in as many passes as it is deep, and a pass that
  // settles nothing is the end of it: whatever is left names a dialect this
  // catalog does not hold, and takes the identifier its path implies on a
  // final pass. The dialect that could not be resolved is reported further
  // along, where it is the reference to it that fails rather than the identity
  std::vector<std::reference_wrapper<const DetectedSchema>> deferred_schemas;
  auto unresolved_dialect{sourcemeta::one::UnresolvedDialect::Withhold};
  while (!uncached_schemas.empty()) {
    deferred_schemas.clear();
    sourcemeta::core::parallel_for_each(
        uncached_schemas.begin(), uncached_schemas.end(),
        [&resolver, &mutex, &entries, &uncached_schemas, &deferred_schemas,
         unresolved_dialect, &app](const auto &detected_ref, const auto threads,
                                   const auto cursor) {
          const auto &detected{detected_ref.get()};
          print_progress(threads, "Resolving",
                         (detected.collection_relative_path /
                          detected.path.lexically_relative(
                              detected.collection.get().absolute_path))
                             .string(),
                         cursor, uncached_schemas.size());

          std::optional<sourcemeta::one::Resolver::Result> result;
          try {
            result.emplace(resolver.add(
                detected.collection_relative_path, detected.collection.get(),
                detected.path, detected.mtime, unresolved_dialect));
          } catch (const sourcemeta::core::SchemaResolutionError &) {
            // A pass that already had the fallback to give has no later pass
            // to hand this to, so what it still could not resolve is reported
            // rather than held back for a pass that would never come
            if (unresolved_dialect !=
                sourcemeta::one::UnresolvedDialect::Withhold) {
              throw;
            }

            const std::scoped_lock lock{mutex};
            deferred_schemas.emplace_back(detected);
            return;
          }

          {
            const auto &resolved{result.value().second.get()};
            const std::scoped_lock lock{mutex};
            entries.commit(
                detected.path.native(),
                sourcemeta::one::BuildState::SidecarEntry{
                    .file_mark = detected.mtime,
                    .fields = {{std::string{result.value().first.get()},
                                std::string{resolved.original_identifier},
                                std::string{resolved.dialect},
                                resolved.relative_path.string(),
                                resolved.vocabularies ? "1" : "",
                                std::string{static_cast<char>(
                                    '0' + static_cast<std::uint8_t>(
                                              resolved.kind))}}}});
          }

          if (app.contains("verbose")) {
            const std::scoped_lock lock{mutex};
            std::println(stderr, "{} => {}",
                         result.value().second.get().original_identifier,
                         result.value().first.get());
          }
        },
        concurrency);

    const auto registered{deferred_schemas.size() != uncached_schemas.size()};
    uncached_schemas = std::move(deferred_schemas);

    // A routed target that settled in this pass is only reachable by what it
    // is served as once routing says so, and a schema naming a dialect its
    // collection routes by file has to reach it to settle an identity of its
    // own. Correcting routing between passes is what lets the pass after this
    // one resolve that dialect, the same way registering a dialect lets the
    // pass after it resolve one named directly. Every worker has joined by
    // here, so nothing is reading these mappings
    const auto rerouted{!uncached_schemas.empty() &&
                        sourcemeta::one::settle_resolve_targets(
                            configuration, resolver, resolve_targets)};

    // A pass that registered nothing and corrected no routing has nothing
    // left to tell the next one, so what remains names a dialect this catalog
    // does not hold and settles for what its path implies. Routing corrects
    // each target at most once, so this is reached either way
    if (!registered && !rerouted) {
      unresolved_dialect = sourcemeta::one::UnresolvedDialect::Fallback;
    }
  }

  // Routing was settled before anything was registered, so what the catalog
  // serves each routed file as is only known now. Every reference naming a
  // routed target is rewritten against those mappings further along. A build
  // that resolved nothing at all, because the cache answered for everything,
  // reaches this without a single pass having run
  sourcemeta::one::settle_resolve_targets(configuration, resolver,
                                          resolve_targets);

  PROFILE_END(profiling, "Resolve");

  /////////////////////////////////////////////////////////////////////////////
  // (7) Run the delta plans
  /////////////////////////////////////////////////////////////////////////////

  const sourcemeta::one::BuildLimits limits{
      .maximum_direct_directory_entries =
          app.contains("maximum-direct-directory-entries")
              ? parse_numeric_option(app, "maximum-direct-directory-entries")
              : 1000};

  std::vector<std::pair<std::string_view, sourcemeta::one::LeafView>>
      leaves_storage;
  leaves_storage.reserve(resolver.data().size());
  for (const auto &[uri, entry] : resolver.data()) {
    leaves_storage.emplace_back(
        std::string_view{uri},
        sourcemeta::one::LeafView{
            .path = &entry.path,
            .relative_path = &entry.relative_path,
            .mtime = entry.mtime,
            .declares = entry.dialect,
            .selected = leaf_selection(entry, uri, resolver),
            .kind = static_cast<sourcemeta::one::LeafClass>(entry.kind),
        });
  }
  const sourcemeta::one::LeafSet leaves{leaves_storage};

  // The views this build writes for, read below from the table it compiles, so
  // that the naming rule is applied once and a build and the server it feeds
  // cannot come to different answers about what the views are
  std::vector<std::vector<std::string_view>> view_policy_paths;
  std::vector<std::vector<std::string_view>> view_policy_keys;
  std::vector<std::vector<std::string_view>> view_policy_session_secrets;
  std::vector<std::string> view_policy_claims;
  std::vector<std::vector<std::string_view>> view_policy_email_domains;
  const auto view_policies{
      sourcemeta::one::GenerateAuthentication::make_policies(
          configuration, view_policy_paths, view_policy_keys,
          view_policy_session_secrets, view_policy_claims,
          view_policy_email_domains)};
  const auto authentication_path{canonical_output / "authentication.bin"};
  // The table this build just compiled is what the plan is filtered against, so
  // it is read from memory rather than through the file it is also written to
  const auto compiled{sourcemeta::one::Authentication::Table::compile(
      view_policies, configuration.path,
      [](const std::string_view) { return true; })};
  sourcemeta::one::Authentication::Table::write(compiled, authentication_path);
  const sourcemeta::one::Authentication::Table gate{compiled};

  const auto view_table{gate.views()};
  std::vector<std::string_view> views;
  views.reserve(view_table.size());
  for (const auto &view : view_table) {
    views.push_back(view.name());
  }

  const auto visible{view_filter_from(gate, view_table)};

  // Only collected when it is going to be reported, so an ordinary build does
  // not hold on to a timing per artifact for nothing
  const auto profiling_artifacts{app.contains("profile")};
  BuildTimings timings;
  auto *const timings_target{profiling_artifacts ? &timings : nullptr};

  // In the order the rule table names them, since that is how the engine reads
  // them back
  const std::array<std::string_view, sourcemeta::one::TOKEN_COUNT> tokens{
      {this_version, comment, mode_label}};

  auto produce_plan{sourcemeta::one::delta<sourcemeta::one::INDEX_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Produce,
       .features = features,
       .entries = entries,
       .output = canonical_output,
       .leaves = leaves,
       .incremental = incremental,
       .tokens = tokens,
       .limits = limits,
       .views = views,
       .visible = visible})};
  PROFILE_END(profiling, "Producing (Delta)");
  execute_plan(entries, canonical_output, resolver, configuration,
               raw_configuration, concurrency, produce_plan, "Producing",
               timings_target);
  PROFILE_END(profiling, "Producing (Build)");

  auto dependents_plan{sourcemeta::one::delta<sourcemeta::one::INDEX_RULES>(
      {.phase = sourcemeta::one::BuildPhase::Dependents,
       .features = features,
       .entries = entries,
       .output = canonical_output,
       .leaves = leaves,
       .incremental = incremental,
       .tokens = tokens,
       .limits = limits,
       .views = views,
       .visible = visible})};
  PROFILE_END(profiling, "Combining (Delta)");
  execute_plan(entries, canonical_output, resolver, configuration,
               raw_configuration, concurrency, dependents_plan, "Combining",
               timings_target);
  PROFILE_END(profiling, "Combining (Build)");

  /////////////////////////////////////////////////////////////////////////////
  // (8) Save state and profile
  /////////////////////////////////////////////////////////////////////////////

  entries.save(state_path);

  PROFILE_END(profiling, "Cleanup");

  /////////////////////////////////////////////////////////////////////////////
  // (9) Output metrics
  /////////////////////////////////////////////////////////////////////////////

  // TODO: Add a test for this
  if (profiling_artifacts) {
    std::println(stderr, "Profiling...");
    auto durations{timings.take()};
    std::ranges::sort(durations, [](const auto &left, const auto &right) {
      return left.second > right.second;
    });

    constexpr std::size_t PROFILE_ENTRIES_MAXIMUM{25};
    for (std::size_t index = 0;
         index < std::min(durations.size(),
                          static_cast<std::size_t>(PROFILE_ENTRIES_MAXIMUM));
         index++) {
      std::println(
          "{}ms {}", durations[index].second.count(),
          std::filesystem::relative(durations[index].first, canonical_output)
              .string());
    }
  }

  PROFILE_END(profiling, "Profile");

  if (app.contains("time")) {
    for (const auto &entry : profiling.first) {
      std::println("{}ms {}", entry.second.count(), entry.first);
    }
  }

  return EXIT_SUCCESS;
}

auto main(int argc, char *argv[]) noexcept -> int {
  sourcemeta::core::stacktrace_on_crash();

  try {
    sourcemeta::core::Options app;
    app.flag("help", {"h"});
    app.option("concurrency", {"c"});
    app.flag("verbose", {"v"});
    app.flag("profile", {"p"});
    app.flag("time", {"t"});
    app.flag("configuration", {"g"});
    app.option("resolve-schema", {"r"});
    app.flag("skip-banner", {"s"});
    app.flag("deterministic", {"d"});
    app.option("comment", {"m"});
    app.option("maximum-direct-directory-entries", {});
    app.parse(argc, argv);
    const std::string_view program{argv[0]};

    return index_main(program, app);
  } catch (const sourcemeta::one::ConfigurationCyclicReferenceError &error) {
    std::print(stderr,
               "error: {}\n  from path {}\n  at location \"{}\"\n"
               "  to path {}\n",
               error.what(), error.from().string(),
               sourcemeta::core::to_string(error.location()),
               error.target().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationReadError &error) {
    std::print(stderr,
               "error: {}\n  from path {}\n  at location \"{}\"\n"
               "  to path {}\n",
               error.what(), error.from().string(),
               sourcemeta::core::to_string(error.location()),
               error.target().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::OptionInvalidNumericValueError &error) {
    std::print(stderr, "error: {}\n  at option {}\n  with value {}\n",
               error.what(), error.option(), error.value());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::OptionInvalidURIValueError &error) {
    std::print(stderr, "error: {}\n  at option {}\n  with value {}\n",
               error.what(), error.option(), error.value());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::OptionsUnexpectedValueFlagError &error) {
    std::print(stderr, "error: {}\n  at option {}\n", error.what(),
               error.option());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::OptionsMissingOptionValueError &error) {
    std::print(stderr, "error: {}\n  at option {}\n", error.what(),
               error.option());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::OptionsUnknownOptionError &error) {
    std::print(stderr, "error: {}\n  at option {}\n", error.what(),
               error.option());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationValidationError &error) {
    std::print(stderr, "error: {}\n  at path {}\n{}", error.what(),
               error.path().string(), error.stacktrace());
    return EXIT_FAILURE;
  } catch (const sourcemeta::blaze::ConfigurationParseError &error) {
    std::print(stderr, "error: {}\n  at instance location \"{}\"\n",
               error.what(), sourcemeta::core::to_string(error.location()));
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverUnknownTargetError &error) {
    std::print(stderr, "error: {}\n  at uri {}\n  to path {}\n  at path {}\n",
               error.what(), error.uri(), error.target().string(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverTargetNotAResourceError &error) {
    std::print(stderr, "error: {}\n  at uri {}\n  to path {}\n  at path {}\n",
               error.what(), error.uri(), error.target().string(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverTargetNotAFileError &error) {
    std::print(stderr, "error: {}\n  at uri {}\n  to path {}\n  at path {}\n",
               error.what(), error.uri(), error.target().string(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverUnmountedTargetError &error) {
    std::print(stderr, "error: {}\n  at uri {}\n  to path {}\n  at path {}\n",
               error.what(), error.uri(), error.target().string(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverAmbiguousTargetError &error) {
    std::print(stderr, "error: {}\n  at uri {}\n  to path {}\n  at path {}\n",
               error.what(), error.uri(), error.target().string(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationDuplicateAuthenticationNameError
               &error) {
    std::print(stderr, "error: {}\n  at name {}\n  at path {}\n", error.what(),
               error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::one::ConfigurationSharedAuthenticationKeyError &error) {
    std::print(
        stderr, "error: {}\n  at variable {}\n  at name {}\n  at path {}\n",
        error.what(), error.variable(), error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationInvalidAuthenticationIssuerError
               &error) {
    std::print(
        stderr, "error: {}\n  at issuer {}\n  at name {}\n  at path {}\n",
        error.what(), error.issuer(), error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationInstancePathError &error) {
    std::print(stderr, "error: {}\n  at url {}\n  at path {}\n", error.what(),
               error.url(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationInstanceOriginError &error) {
    std::print(stderr, "error: {}\n  at url {}\n  at path {}\n", error.what(),
               error.url(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationInsecureAuthenticationURLError
               &error) {
    std::print(stderr, "error: {}\n  at url {}\n  at name {}\n  at path {}\n",
               error.what(), error.url(), error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ConfigurationReservedAuthenticationNameError
               &error) {
    std::print(stderr, "error: {}\n  at name {}\n  at path {}\n", error.what(),
               error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::MetaschemaError &error) {
    std::print(stderr, "error: {}\n{}", error.what(), error.stacktrace());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::EnterpriseOnlyFeatureError &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    return EXIT_FAILURE;
#if defined(SOURCEMETA_ONE_ENTERPRISE)
  } catch (const sourcemeta::one::SchemaConversionError &error) {
    std::print(
        stderr, "error: {}\n  to dialect {}\n  at path {}\n  with reason {}\n",
        error.what(), error.dialect(), error.path().string(), error.reason());
    return EXIT_FAILURE;
#endif
  } catch (const sourcemeta::one::CollectionSymlinkError &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n\n"
               "For security reasons, Sourcemeta One does not follow "
               "symlinks\n",
               error.what(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::CrossPolicyReferenceError &error) {
    std::print(
        stderr,
        "error: {}\n  at resource {}\n  with reference {}\n  at path {}\n",
        error.what(), error.referrer(), error.referent(),
        error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::AuthenticationUnknownPathError &error) {
    std::print(stderr, "error: {}\n  at scope {}\n  at path {}\n", error.what(),
               error.scope(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::AuthenticationTooManyViewsError &error) {
    std::print(stderr, "error: {}\n  at issuer {}\n  at count {}\n",
               error.what(), error.issuer(), error.count());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::AuthenticationPolicyNameError &error) {
    std::print(stderr, "error: {}\n  at name {}\n  at path {}\n", error.what(),
               error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::AuthenticationTooManyPoliciesError &error) {
    std::print(stderr, "error: {}\n  at count {}\n  at path {}\n", error.what(),
               error.count(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::AuthenticationMissingSecretError &error) {
    std::print(stderr, "error: {}\n  at name {}\n  at path {}\n", error.what(),
               error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::AuthenticationViewNameCollisionError &error) {
    std::print(stderr, "error: {}\n  at name {}\n  at path {}\n", error.what(),
               error.name(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<
           sourcemeta::blaze::SchemaRuleInvalidNamePatternError> &error) {
    std::print(stderr,
               "error: The schema rule name must match {}\n"
               "  at path {}\n  at name {}\n",
               error.regex(), error.path().string(), error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::blaze::SchemaRuleInvalidNamePatternError &error) {
    std::print(stderr,
               "error: The schema rule name must match {}\n  at name {}\n",
               error.regex(), error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<
           sourcemeta::blaze::SchemaRuleInvalidNameError> &error) {
    std::print(stderr, "error: {}\n  at path {}\n  at name {}\n", error.what(),
               error.path().string(), error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::blaze::SchemaRuleInvalidNameError &error) {
    std::print(stderr, "error: {}\n  at name {}\n", error.what(),
               error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<
           sourcemeta::blaze::SchemaRuleMissingNameError> &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::blaze::SchemaRuleMissingNameError &error) {
    std::println(stderr, "error: {}", error.what());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::core::FileError<sourcemeta::core::SchemaVocabularyError>
          &error) {
    std::print(stderr, "error: {}\n  at vocabulary {}\n  at path {}\n",
               error.what(), error.uri(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<
           sourcemeta::core::SchemaUnknownBaseDialectError> &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::SchemaUnknownBaseDialectError &error) {
    std::println(stderr, "error: {}", error.what());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverUnknownDialectError &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::BuildTooManyDirectoryEntriesError &error) {
    std::print(stderr, "error: {}\n  at path {}\n  with count {}\n",
               error.what(), error.path().string(), error.count());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverMissingCachedArtifactError &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n\n"
               "Something other than the indexer modified the output "
               "directory, so delete it and index again from scratch\n",
               error.what(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverNotAResourceError &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverBooleanSchemaError &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::one::ResolverUnsupportedOpenAPIVersionError &error) {
    std::print(stderr, "error: {}\n  at path {}\n  at revision {}\n",
               error.what(), error.path().string(), error.version());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::one::ResolverUnresolvableOpenAPIReferenceError &error) {
    std::print(stderr, "error: {}\n  at path {}\n", error.what(),
               error.path().string());
    if (!error.reference().empty()) {
      std::print(stderr, "  at reference {}\n  at location \"{}\"\n",
                 error.reference(),
                 sourcemeta::core::to_string(error.location()));
    }

    return EXIT_FAILURE;
  } catch (
      const sourcemeta::one::ResolverSchemaReferenceToOpenAPIError &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at reference {}\n"
               "  at location \"{}\"\n\n"
               "An OpenAPI description is not a schema, so no reference can "
               "reach one or anything inside it\n",
               error.what(), error.path().string(), error.reference(),
               sourcemeta::core::to_string(error.location()));
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverSchemaDialectIsOpenAPIError &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at identifier {}\n\n"
               "An OpenAPI description is not a schema, so no schema can "
               "be written against it\n",
               error.what(), error.path().string(), error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::OpenAPIDocumentError &error) {
    std::print(stderr, "error: {}\n  at path {}\n  at revision {}\n{}",
               error.what(), error.path().string(), error.revision(),
               error.stacktrace());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::OpenAPISchemaObjectError &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at location \"{}\"\n"
               "  at dialect {}\n{}",
               error.what(), error.path().string(),
               sourcemeta::core::to_string(error.location()), error.dialect(),
               error.stacktrace());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<sourcemeta::core::OpenAPIError>
               &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at location \"{}\"\n"
               "  at base {}\n",
               error.what(), error.path().string(),
               sourcemeta::core::to_string(error.location()), error.base());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::OpenAPIError &error) {
    std::print(stderr, "error: {}\n  at location \"{}\"\n  at base {}\n",
               error.what(), sourcemeta::core::to_string(error.location()),
               error.base());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::OpenAPIResolutionError &error) {
    std::print(stderr,
               "error: {}\n  at identifier {}\n  at location \"{}\"\n"
               "  at base {}\n",
               error.what(), error.identifier(),
               sourcemeta::core::to_string(error.location()), error.base());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::core::FileError<sourcemeta::core::OpenAPIReferenceError>
          &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at identifier {}\n"
               "  at location \"{}\"\n  at base {}\n",
               error.what(), error.path().string(), error.identifier(),
               sourcemeta::core::to_string(error.location()), error.base());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::OpenAPIReferenceError &error) {
    std::print(stderr,
               "error: {}\n  at identifier {}\n  at location \"{}\"\n"
               "  at base {}\n",
               error.what(), error.identifier(),
               sourcemeta::core::to_string(error.location()), error.base());
    return EXIT_FAILURE;
  } catch (const sourcemeta::one::ResolverOutsideBaseError &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at identifier {}\n  with base {}\n",
               error.what(), error.path().string(), error.uri(), error.base());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<
           sourcemeta::core::SchemaReferenceObjectResourceError> &error) {
    std::print(stderr, "error: {}\n  at path {}\n  at identifier {}\n",
               error.what(), error.path().string(), error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::SchemaReferenceObjectResourceError &error) {
    std::print(stderr, "error: {}\n  at identifier {}\n", error.what(),
               error.identifier());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::core::FileError<sourcemeta::core::SchemaResolutionError>
          &error) {
    std::print(stderr,
               "error: {}\n  at identifier {}\n  at path {}\n\n"
               "Did you forget to register a schema with such URI?\n",
               error.what(), error.identifier(), error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::SchemaResolutionError &error) {
    std::print(stderr,
               "error: {}\n  at identifier {}\n\n"
               "Did you forget to register a schema with such URI?\n",
               error.what(), error.identifier());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::core::FileError<sourcemeta::core::SchemaReferenceError>
          &error) {
    std::print(stderr,
               "error: {}\n  to identifier {}\n  at path {}\n"
               "  at location \"{}\"\n",
               error.what(), error.identifier(), error.path().string(),
               sourcemeta::core::to_string(error.location()));
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::SchemaReferenceError &error) {
    std::print(stderr, "error: {}\n  to identifier {}\n  at location \"{}\"\n",
               error.what(), error.identifier(),
               sourcemeta::core::to_string(error.location()));
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::JSONFileParseError &error) {
    std::print(
        stderr, "error: {}\n  at path {}\n  at line {}\n  at column {}\n",
        error.what(), error.path().string(), error.line(), error.column());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<sourcemeta::core::YAMLParseError>
               &error) {
    std::print(
        stderr, "error: {}\n  at path {}\n  at line {}\n  at column {}\n",
        error.what(), error.path().string(), error.line(), error.column());
    return EXIT_FAILURE;
  } catch (
      const sourcemeta::core::FileError<sourcemeta::core::SchemaKeywordError>
          &error) {
    std::print(stderr,
               "error: {}\n  at path {}\n  at keyword {}\n"
               "  at value {}\n",
               error.what(), error.path().string(), error.keyword(),
               error.value());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<sourcemeta::core::SchemaFrameError>
               &error) {
    std::print(stderr, "error: {}\n  at path {}\n  at identifier {}\n",
               error.what(), error.path().string(), error.identifier());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::IOFileAlreadyExistsError &error) {
    std::print(stderr,
               "error: File already exists and is not a directory\n"
               "  at path {}\n",
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::IONotADirectoryError &error) {
    std::print(stderr,
               "error: File already exists and is not a directory\n"
               "  at path {}\n",
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::IOFileNotFoundError &error) {
    std::print(stderr,
               "error: Could not locate the requested file\n  at path {}\n",
               error.path().string());
    return EXIT_FAILURE;
  } catch (const sourcemeta::core::FileError<
           sourcemeta::blaze::CompilerInvalidRegexError> &error) {
    std::println(stderr,
                 "error: Invalid regular expression\n"
                 "  pattern \"{}\"\n"
                 "  at path {}\n"
                 "  at schema {}\n"
                 "  at location {}",
                 error.regex(), error.path().string(), error.base().recompose(),
                 sourcemeta::core::to_string(error.location()));
    return EXIT_FAILURE;
  } catch (const std::filesystem::filesystem_error &error) {
    std::println(stderr, "{}", error.what());
    return EXIT_FAILURE;
  } catch (const std::exception &error) {
    std::println(stderr, "unexpected error: {}", error.what());
    return EXIT_FAILURE;
  }
}
