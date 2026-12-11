#ifndef SOURCEMETA_ONE_ACTIONS_GET_SCHEMA_STATS_V1_H
#define SOURCEMETA_ONE_ACTIONS_GET_SCHEMA_STATS_V1_H

#include "action_serve_schema_artifact_v1.h"

#include <filesystem>  // std::filesystem
#include <string_view> // std::string_view

class ActionGetSchemaStatsV1 : public ActionServeSchemaArtifactV1 {
public:
  static constexpr std::string_view TITLE{"Get Schema Stats"};
  static constexpr std::string_view DESCRIPTION{
      "Return per-vocabulary keyword usage statistics for the schemas a "
      "resource in the catalog holds, identifying which JSON Schema keywords "
      "they rely on and how often each appears. For a JSON Schema those are "
      "the schema and its subschemas, and for an OpenAPI description they are "
      "the Schema Objects it holds, counted together"};
  static constexpr bool READ_ONLY{true};
  static constexpr bool DESTRUCTIVE{false};
  static constexpr bool IDEMPOTENT{true};
  static constexpr bool OPEN_WORLD{false};

  ActionGetSchemaStatsV1(
      const std::filesystem::path &base,
      const sourcemeta::core::URITemplateRouterView &router,
      const sourcemeta::core::URITemplateRouter::Identifier identifier,
      sourcemeta::one::Router &dispatcher)
      : ActionServeSchemaArtifactV1{base,    router,     identifier,
                                    "stats", dispatcher, "uri"} {
  }
};

#endif
