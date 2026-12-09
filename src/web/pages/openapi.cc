#include <sourcemeta/one/web.h>

#include "../helpers.h"
#include "../page.h"

#include <sourcemeta/core/html.h>
#include <sourcemeta/core/metapack.h>
#include <sourcemeta/one/shared.h>

#include <cassert> // assert

namespace sourcemeta::one {

auto GenerateWebOpenAPI::handler(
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
          : ("The OpenAPI description at " + meta.at("path").to_string())};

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

        html::make_resource_header(body, meta, title, "Get OpenAPI");

        // Information table
        body.table().attribute("class", "table table-bordered my-4");

        html::make_identifier_row(body, meta.at("identifier").to_string());

        // Revision row
        html::make_table_row_label(body, "Revision");
        body.td();
        html::make_conformance_badge(body, meta.at("conformsTo").to_string());
        body.close();
        body.close();

        html::make_health_row(body, meta.at("health").to_integer());
        html::make_size_row(body, meta.at("bytes").as_real());

        body.close();

        html::make_alert(body, meta);
        html::make_document_viewer(body, meta.at("path").to_string(),
                                   "Loading OpenAPI description...");

        // Details tab group
        body.div()
            .attribute("data-sourcemeta-ui-tab-group", "details")
            .attribute("data-sourcemeta-ui-tab-url-param", "tab");

        // Tab navigation
        body.ul().attribute("class", "nav nav-tabs mt-4 mb-3");
        html::make_tab_button_counted(body, "Dependencies", "dependencies",
                                      "data-sourcemeta-ui-dependencies-count");
        html::make_tab_button_counted(body, "Dependents", "dependents",
                                      "data-sourcemeta-ui-dependents-count");
        html::make_tab_button(body, "Health", "health",
                              health.at("errors").size());
        body.close();

        html::make_fetched_tab_panel(
            body, "dependencies", "data-sourcemeta-ui-dependencies",
            meta.at("path").to_string(), canonical, "openapi");
        html::make_fetched_tab_panel(
            body, "dependents", "data-sourcemeta-ui-dependents",
            meta.at("path").to_string(), canonical, "openapi");
        html::make_health_panel(body, health, meta.at("path").to_string(),
                                "OpenAPI description");

        body.close();

        body.close();
      });

  sourcemeta::core::metapack_write_text(
      action.destination, writer.str(), "text/html; charset=utf-8",
      sourcemeta::core::MetapackEncoding::GZIP, {});
}

} // namespace sourcemeta::one
