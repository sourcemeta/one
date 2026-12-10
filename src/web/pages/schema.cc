#include <sourcemeta/one/web.h>

#include "../helpers.h"
#include "../page.h"

#include <sourcemeta/core/html.h>
#include <sourcemeta/core/markdown.h>
#include <sourcemeta/core/metapack.h>
#include <sourcemeta/one/shared.h>

#include <cassert>    // assert
#include <chrono>     // std::chrono
#include <filesystem> // std::filesystem
#include <sstream>    // std::ostringstream

namespace sourcemeta::one {

auto GenerateWebSchema::handler(
    const sourcemeta::one::BuildState &,
    const sourcemeta::one::BuildPlan::Action &action,
    const sourcemeta::one::BuildDynamicCallback &, sourcemeta::one::Resolver &,
    const sourcemeta::one::Configuration &configuration,
    const sourcemeta::core::JSON &) -> void {

  const auto meta_option{
      sourcemeta::core::metapack_read_json(action.dependencies.front())};
  assert(meta_option.has_value());
  const auto &meta{meta_option.value()};
  const auto &canonical{meta.at("identifier").to_string()};
  const auto &title{meta.defines("title") ? meta.at("title").to_string()
                                          : meta.at("path").to_string()};
  const auto description{
      meta.defines("description")
          ? meta.at("description").to_string()
          : ("Schemas located at " + meta.at("path").to_string())};

  const auto health_option{
      sourcemeta::core::metapack_read_json(action.dependencies.at(1))};
  assert(health_option.has_value());
  const auto &health{health_option.value()};
  assert(health.is_object());
  assert(health.defines("errors"));

  sourcemeta::core::HTMLWriter writer;
  html::make_page(
      writer, configuration, action.view, canonical, title, description,
      [&](sourcemeta::core::HTMLWriter &body) -> void {
        html::make_breadcrumb(body, meta.at("breadcrumb"));

        body.div().attribute("class", "container-fluid p-4");

        // Content wrapper div
        body.div();

        html::make_resource_header(body, meta, title, "Get JSON Schema");

        // Integration snippets
        const auto schema_name{
            std::filesystem::path{meta.at("path").to_string()}
                .filename()
                .string()};
        const auto cli_snippet{"jsonschema install " + canonical + " schemas/" +
                               schema_name + ".json"};
        const auto openapi_snippet{R"($ref: ")" + canonical + R"(")"};
        const auto deno_snippet{R"(import schema from ")" + canonical +
                                R"(" with { type: "json" };)"};

        // Usage tab group
        body.div()
            .attribute("data-sourcemeta-ui-tab-group", "usage")
            .attribute("class",
                       "bg-light border rounded px-3 py-2 mt-4 d-flex "
                       "flex-wrap flex-md-nowrap align-items-center small "
                       "gap-2");

        body.span().attribute("class", "text-secondary fw-light text-nowrap");
        body.text("Use with");
        body.close();

        // Button group
        body.div()
            .attribute("class", "btn-group flex-shrink-0 me-2")
            .attribute("role", "group");
        body.button()
            .attribute("class", "btn btn-sm btn-outline-secondary")
            .attribute("type", "button")
            .attribute("data-sourcemeta-ui-tab-target", "usage-cli");
        body.text("CLI");
        body.close();
        body.button()
            .attribute("class", "btn btn-sm btn-outline-secondary")
            .attribute("type", "button")
            .attribute("data-sourcemeta-ui-tab-target", "usage-openapi");
        body.text("OpenAPI");
        body.close();
        body.button()
            .attribute("class", "btn btn-sm btn-outline-secondary")
            .attribute("type", "button")
            .attribute("data-sourcemeta-ui-tab-target", "usage-deno");
        body.text("Deno");
        body.close();
        body.close();

        // CLI tab
        body.div()
            .attribute("data-sourcemeta-ui-tab-id", "usage-cli")
            .attribute("class",
                       "d-none d-flex align-items-center flex-grow-1 gap-2")
            .attribute("style", "min-width: 0");
        body.code().attribute("class", "bg-white border p-2 font-monospace "
                                       "flex-grow-1 text-dark text-break");
        body.span("$ ");
        body.a()
            .attribute("href", "/integrations/#json-schema-cli")
            .attribute("target", "_blank")
            .attribute("class", "text-dark");
        body.text("jsonschema install");
        body.close();
        body.span(" " + canonical + " schemas/" + schema_name + ".json");
        body.close();
        body.button()
            .attribute("class", "btn btn-sm btn-outline-secondary")
            .attribute("type", "button")
            .attribute("data-sourcemeta-ui-copy", cli_snippet);
        body.i().attribute("class", "bi bi-clipboard").close();
        body.close();
        body.close();

        // OpenAPI tab
        body.div()
            .attribute("data-sourcemeta-ui-tab-id", "usage-openapi")
            .attribute("class",
                       "d-none d-flex align-items-center flex-grow-1 gap-2")
            .attribute("style", "min-width: 0");
        body.code().attribute("class", "bg-white border p-2 font-monospace "
                                       "flex-grow-1 text-dark text-break");
        body.text(openapi_snippet);
        body.close();
        body.button()
            .attribute("class", "btn btn-sm btn-outline-secondary")
            .attribute("type", "button")
            .attribute("data-sourcemeta-ui-copy", openapi_snippet);
        body.i().attribute("class", "bi bi-clipboard").close();
        body.close();
        body.close();

        // Deno tab
        body.div()
            .attribute("data-sourcemeta-ui-tab-id", "usage-deno")
            .attribute("class",
                       "d-none d-flex align-items-center flex-grow-1 gap-2")
            .attribute("style", "min-width: 0");
        body.code().attribute("class", "bg-white border p-2 font-monospace "
                                       "flex-grow-1 text-dark text-break");
        body.text(deno_snippet);
        body.close();
        body.button()
            .attribute("class", "btn btn-sm btn-outline-secondary")
            .attribute("type", "button")
            .attribute("data-sourcemeta-ui-copy", deno_snippet);
        body.i().attribute("class", "bi bi-clipboard").close();
        body.close();
        body.close();

        body.close();

        // Information table
        body.table().attribute("class", "table table-bordered my-4");

        html::make_identifier_row(body, meta.at("identifier").to_string());

        // Base Dialect row
        html::make_table_row_label(body, "Base Dialect");
        body.td();
        html::make_conformance_badge(body, meta.at("conformsTo").to_string());
        body.close();
        body.close();

        // Dialect row
        html::make_table_row_label(body, "Dialect");
        body.td();
        body.code(meta.at("dialect").to_string());
        body.close();
        body.close();

        html::make_health_row(body, meta.at("health").to_integer());
        html::make_size_row(body, meta.at("bytes").as_real());

        body.close();

        // Empty div
        body.div().close();

        body.close();

        html::make_alert(body, meta);
        html::make_document_viewer(body, meta.at("path").to_string(),
                                   "Loading schema...");

        // Details tab group
        body.div()
            .attribute("data-sourcemeta-ui-tab-group", "details")
            .attribute("data-sourcemeta-ui-tab-url-param", "tab");

        // Tab navigation
        body.ul().attribute("class", "nav nav-tabs mt-4 mb-3");

        html::make_tab_button(body, "Examples", "examples",
                              meta.at("examples").size());
        html::make_tab_button_counted(body, "Dependencies", "dependencies",
                                      "data-sourcemeta-ui-dependencies-count");
        html::make_tab_button_counted(body, "Dependents", "dependents",
                                      "data-sourcemeta-ui-dependents-count");
        html::make_tab_button(body, "Health", "health",
                              health.at("errors").size());
        body.close();

        // Examples tab content
        body.div()
            .attribute("data-sourcemeta-ui-tab-id", "examples")
            .attribute("class", "d-none");
        if (meta.at("examples").empty()) {
          body.p("This schema declares 0 examples.");
        } else {
          body.div().attribute("class", "list-group");
          for (const auto &example : meta.at("examples").as_array()) {
            std::ostringstream pretty;
            sourcemeta::core::prettify(example, pretty);
            body.pre().attribute("class", "bg-light p-2 border");
            body.code().attribute("class", "d-block text-primary");
            body.text(pretty.str());
            body.close();
            body.close();
          }
          body.close();
        }
        body.close();

        html::make_fetched_tab_panel(body, "dependencies",
                                     "data-sourcemeta-ui-dependencies",
                                     meta.at("path").to_string(), canonical);
        html::make_fetched_tab_panel(body, "dependents",
                                     "data-sourcemeta-ui-dependents",
                                     meta.at("path").to_string(), canonical);

        html::make_health_panel(body, health, meta.at("path").to_string(),
                                "schema");

        body.close();

        body.close();
      });

  sourcemeta::core::metapack_write_text(
      action.destination, writer.str(), "text/html; charset=utf-8",
      sourcemeta::core::MetapackEncoding::GZIP, {});
}

} // namespace sourcemeta::one
