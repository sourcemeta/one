#include <sourcemeta/core/test.h>
#include <sourcemeta/core/uritemplate.h>

#include <sourcemeta/one/actions.h>

#include <limits>      // std::numeric_limits
#include <string_view> // std::string_view

TEST(default_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_DEFAULT_V1),
            std::string_view{"Default fallback action for unmatched URIs"});
}

TEST(health_check_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_HEALTH_CHECK_V1),
            std::string_view{"Report the server's health status"});
}

TEST(not_found_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_NOT_FOUND_V1),
            std::string_view{"Return a 404 Not Found response"});
}

TEST(schema_artifact_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_SCHEMA_ARTIFACT_V1),
            std::string_view{"Look up a precomputed artifact about a "
                             "specific resource in the catalog by its "
                             "absolute URI"});
}

TEST(explorer_artifact_v1) {
  EXPECT_EQ(
      sourcemeta::one::action_description(
          sourcemeta::one::ACTION_TYPE_EXPLORER_ARTIFACT_V1),
      std::string_view{"Read a navigation artifact for browsing schemas"});
}

TEST(list_directory_v1) {
  EXPECT_EQ(
      sourcemeta::one::action_description(
          sourcemeta::one::ACTION_TYPE_LIST_DIRECTORY_V1),
      std::string_view{"List the contents of a directory in the catalog"});
}

TEST(dependency_tree_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_DEPENDENCY_TREE_V1),
            std::string_view{"Look up the dependency graph of a specific "
                             "schema (incoming or outgoing)"});
}

TEST(jsonschema_evaluate_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_JSONSCHEMA_EVALUATE_V1),
            std::string_view{"Validate a JSON instance against a schema and "
                             "return whether it is valid plus any errors"});
}

TEST(jsonschema_trace_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_JSONSCHEMA_TRACE_V1),
            std::string_view{
                "Validate a JSON instance against a schema and return a "
                "step-by-step trace of the evaluation. The trace can be "
                "substantial, so prefer non-tracing evaluation when only a "
                "valid or invalid verdict is needed and use this when "
                "per-step detail is required"});
}

TEST(get_health_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_HEALTH_V1),
            std::string_view{
                "Return the lint health score (0 to 100) and any lint "
                "findings for a resource in the catalog, whether it is a "
                "JSON Schema or an OpenAPI description"});
}

TEST(get_locations_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_LOCATIONS_V1),
            std::string_view{
                "Return every URI exposed by a resource in the catalog, "
                "whether it is a JSON Schema or an OpenAPI description, with "
                "their parent and base URI relationships. A schema reports "
                "its schema resources, subschemas and anchors, while a "
                "description reports the Objects it holds beside the schema "
                "locations inside them. The response carries per-pointer "
                "metadata and grows with the pointer count, so substantial "
                "payloads are expected for large resources"});
}

TEST(get_positions_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_POSITIONS_V1),
            std::string_view{"Return the source line and column position of "
                             "every JSON Pointer inside a resource, whether it "
                             "is a JSON Schema or an OpenAPI description"});
}

TEST(get_schema_stats_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_SCHEMA_STATS_V1),
            std::string_view{
                "Return per-vocabulary keyword usage statistics for the "
                "schemas a resource in the catalog holds, identifying which "
                "JSON Schema keywords they rely on and how often each "
                "appears. For a JSON Schema those are the schema and its "
                "subschemas, and for an OpenAPI description they are the "
                "Schema Objects it holds, counted together"});
}

TEST(get_metadata_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_METADATA_V1),
            std::string_view{
                "Return navigation metadata for a resource in the catalog, "
                "whether it is a JSON Schema or an OpenAPI description, "
                "including title, description, what it conforms to, dialect, "
                "byte size, dependency count, and breadcrumb path"});
}

TEST(get_dependencies_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_DEPENDENCIES_V1),
            std::string_view{
                "List the resources of this catalog that this one directly or "
                "transitively references, the outgoing edges of the "
                "dependency graph"});
}

TEST(get_dependents_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_GET_DEPENDENTS_V1),
            std::string_view{
                "List the resources of this catalog that directly or "
                "transitively reference this one, the incoming edges of the "
                "dependency graph"});
}

TEST(search_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_SEARCH_V1),
            std::string_view{"Search the catalog by query term, for JSON "
                             "Schemas, OpenAPI descriptions, or both"});
}

TEST(serve_static_v1) {
  EXPECT_EQ(sourcemeta::one::action_description(
                sourcemeta::one::ACTION_TYPE_SERVE_STATIC_V1),
            std::string_view{"Serve a static asset bundled with the server"});
}

TEST(mcp_v1) {
  EXPECT_EQ(
      sourcemeta::one::action_description(sourcemeta::one::ACTION_TYPE_MCP_V1),
      std::string_view{"Handle Model Context Protocol JSON-RPC requests"});
}

TEST(every_action_has_a_non_empty_description) {
  for (sourcemeta::core::URITemplateRouter::Identifier context{0};
       context < sourcemeta::one::ACTION_TYPE_COUNT; ++context) {
    EXPECT_FALSE(sourcemeta::one::action_description(context).empty());
  }
}

TEST(out_of_range_returns_empty) {
  EXPECT_TRUE(
      sourcemeta::one::action_description(sourcemeta::one::ACTION_TYPE_COUNT)
          .empty());
  EXPECT_TRUE(sourcemeta::one::action_description(
                  std::numeric_limits<
                      sourcemeta::core::URITemplateRouter::Identifier>::max())
                  .empty());
}
