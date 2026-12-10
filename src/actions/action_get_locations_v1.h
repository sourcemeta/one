#ifndef SOURCEMETA_ONE_ACTIONS_GET_LOCATIONS_V1_H
#define SOURCEMETA_ONE_ACTIONS_GET_LOCATIONS_V1_H

#include "action_serve_schema_artifact_v1.h"

#include <filesystem>  // std::filesystem
#include <string_view> // std::string_view

class ActionGetLocationsV1 : public ActionServeSchemaArtifactV1 {
public:
  static constexpr std::string_view TITLE{"Get Locations"};
  static constexpr std::string_view DESCRIPTION{
      "Return every URI exposed by a resource in the catalog, whether it is a "
      "JSON Schema or an OpenAPI description, with their parent and base URI "
      "relationships. A schema reports its schema resources, subschemas and "
      "anchors, while a description reports the Objects it holds beside the "
      "schema locations inside them. The response carries per-pointer "
      "metadata and grows with the pointer count, so substantial payloads are "
      "expected for large resources"};
  static constexpr bool READ_ONLY{true};
  static constexpr bool DESTRUCTIVE{false};
  static constexpr bool IDEMPOTENT{true};
  static constexpr bool OPEN_WORLD{false};

  ActionGetLocationsV1(
      const std::filesystem::path &base,
      const sourcemeta::core::URITemplateRouterView &router,
      const sourcemeta::core::URITemplateRouter::Identifier identifier,
      sourcemeta::one::Router &dispatcher)
      : ActionServeSchemaArtifactV1{base,        router,     identifier,
                                    "locations", dispatcher, "uri"} {
  }
};

#endif
