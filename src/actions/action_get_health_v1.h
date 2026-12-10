#ifndef SOURCEMETA_ONE_ACTIONS_GET_HEALTH_V1_H
#define SOURCEMETA_ONE_ACTIONS_GET_HEALTH_V1_H

#include "action_serve_schema_artifact_v1.h"

#include <filesystem>  // std::filesystem
#include <string_view> // std::string_view

class ActionGetHealthV1 : public ActionServeSchemaArtifactV1 {
public:
  static constexpr std::string_view TITLE{"Get Health"};
  static constexpr std::string_view DESCRIPTION{
      "Return the lint health score (0 to 100) and any lint findings for a "
      "resource in the catalog, whether it is a JSON Schema or an OpenAPI "
      "description"};
  static constexpr bool READ_ONLY{true};
  static constexpr bool DESTRUCTIVE{false};
  static constexpr bool IDEMPOTENT{true};
  static constexpr bool OPEN_WORLD{false};

  ActionGetHealthV1(
      const std::filesystem::path &base,
      const sourcemeta::core::URITemplateRouterView &router,
      const sourcemeta::core::URITemplateRouter::Identifier identifier,
      sourcemeta::one::Router &dispatcher)
      : ActionServeSchemaArtifactV1{base,     router,     identifier,
                                    "health", dispatcher, "uri"} {
  }
};

#endif
