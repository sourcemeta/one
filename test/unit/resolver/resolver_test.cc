#include <sourcemeta/core/jsonschema.h>
#include <sourcemeta/core/test.h>
#include <sourcemeta/one/configuration.h>
#include <sourcemeta/one/resolver.h>

#include <vector> // std::vector

namespace {
auto make_configuration() -> sourcemeta::one::Configuration {
  auto result{sourcemeta::one::Configuration::parse(
      sourcemeta::one::Configuration::read(CONFIGURATION_PATH, SELF_DIRECTORY),
      std::filesystem::path{CONFIGURATION_PATH},
      std::filesystem::path{CONFIGURATION_PATH}.parent_path())};
  sourcemeta::one::rebase_resolve_targets(result);
  return result;
}

auto shared_configuration() -> const sourcemeta::one::Configuration & {
  static const auto CONFIGURATION{make_configuration()};
  return CONFIGURATION;
}
} // namespace

#define RESOLVER_EXPECT(resolver, expected_uri, expected_schema)               \
  {                                                                            \
    const auto schema{(resolver)(expected_uri)};                               \
    EXPECT_TRUE(schema.has_value());                                           \
    EXPECT_EQ(schema.value(), sourcemeta::core::parse_json(expected_schema));  \
  }

#define RESOLVER_IMPORT(resolver, collection_name, relative_path)              \
  (resolver).add(                                                              \
      collection_name,                                                         \
      std::get<sourcemeta::one::Configuration::Collection>(                    \
          shared_configuration().entries.at(collection_name)),                 \
      std::filesystem::path{SCHEMAS_PATH} / (collection_name) /                \
          (relative_path),                                                     \
      std::filesystem::last_write_time(std::filesystem::path{SCHEMAS_PATH} /   \
                                       (collection_name) / (relative_path)))

#define RESOLVER_ADD(resolver, collection_name, relative_path,                 \
                     expected_current_uri, expected_final_uri,                 \
                     expected_schema)                                          \
  {                                                                            \
    const auto result{                                                         \
        RESOLVER_IMPORT(resolver, (collection_name), (relative_path))};        \
    EXPECT_EQ(result.second.get().original_identifier,                         \
              (expected_current_uri));                                         \
    EXPECT_EQ(result.first.get(), (expected_final_uri));                       \
    RESOLVER_EXPECT(resolver, (result.first.get()), (expected_schema));        \
  }

#define RESOLVER_ADD_OPENAPI(resolver, collection_name, relative_path,         \
                             expected_current_uri, expected_final_uri,         \
                             expected_document)                                \
  {                                                                            \
    const auto result{                                                         \
        RESOLVER_IMPORT(resolver, (collection_name), (relative_path))};        \
    EXPECT_EQ(result.second.get().kind, sourcemeta::one::LeafKind::OpenAPI);   \
    EXPECT_EQ(result.second.get().original_identifier,                         \
              (expected_current_uri));                                         \
    EXPECT_EQ(result.first.get(), (expected_final_uri));                       \
    const auto document{(resolver).openapi(result.first.get())};               \
    EXPECT_TRUE(document.has_value());                                         \
    EXPECT_EQ(document.value(),                                                \
              sourcemeta::core::parse_json(expected_document));                \
  }

TEST(idempotent) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(resolver, "example", "2020-12-with-id.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");

  RESOLVER_ADD(resolver, "example", "2020-12-with-id.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");

  RESOLVER_ADD(resolver, "example", "2020-12-with-id.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");
}

TEST(iterators) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-with-id.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");

  std::vector<std::string> identifiers;
  for (const auto &entry : resolver) {
    identifiers.push_back(entry.first);
  }

  EXPECT_EQ(identifiers.size(), 1);
  EXPECT_EQ(identifiers.at(0), "http://localhost:8000/example/2020-12-with-id");
}

TEST(duplicate_id) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-with-id-json.json",
               "https://example.com/schemas/2020-12-with-id-json",
               "http://localhost:8000/example/2020-12-with-id-json",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id-json"
  })JSON");

  try {
    RESOLVER_IMPORT(resolver, "example", "2020-12-with-id-json-duplicate.json");
    FAIL();
  } catch (const sourcemeta::core::SchemaFrameError &error) {
    EXPECT_EQ(error.identifier(),
              "http://localhost:8000/example/2020-12-with-id-json");
  }
}

TEST(case_insensitive_lookup) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-with-id.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");

  RESOLVER_EXPECT(resolver, "http://localhost:8000/example/2020-12-with-id",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");

  RESOLVER_EXPECT(resolver, "HTTP://LOCALHOST:8000/EXAMPLE/2020-12-WITH-ID",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");

  RESOLVER_EXPECT(resolver, "hTtP://lOcaLhOST:8000/Example/2020-12-WIth-id",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");
}

// The collection declares draft-07 as its default dialect, which has no say
// over an OpenAPI description, as the dialect of a Schema Object is fixed by
// the revision with `jsonSchemaDialect` as the only override
TEST(example_openapi_3_1) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "example", "openapi-description.json",
                       "https://example.com/schemas/openapi-description",
                       "http://localhost:8000/example/openapi-description",
                       R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

TEST(example_openapi_3_0) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "example", "openapi-3-0.json",
                       "https://example.com/schemas/openapi-3-0",
                       "http://localhost:8000/example/openapi-3-0",
                       R"JSON({
    "openapi": "3.0.4",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

// The identity is written back absolute and always, including where the
// document declared none, or every relative reference in the served document
// would resolve against the wrong origin
TEST(example_openapi_3_2_without_self) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "example", "openapi-3-2.json",
                       "https://example.com/schemas/openapi-3-2",
                       "http://localhost:8000/example/openapi-3-2",
                       R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/openapi-3-2",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

TEST(example_openapi_3_2_with_self) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "example", "openapi-3-2-self.json",
                       "https://example.com/schemas/petstore-api",
                       "http://localhost:8000/example/petstore-api",
                       R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/petstore-api",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

TEST(example_openapi_3_2_with_relative_self) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "example", "openapi-3-2-self-relative.json",
                       "https://example.com/schemas/relative-api",
                       "http://localhost:8000/example/relative-api",
                       R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/relative-api",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

TEST(example_openapi_3_2_with_self_outside_base) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  try {
    RESOLVER_IMPORT(resolver, "example", "openapi-3-2-self-outside-base.json");
    FAIL();
  } catch (const sourcemeta::one::ResolverOutsideBaseError &error) {
    EXPECT_EQ(error.path(), std::filesystem::path{SCHEMAS_PATH} / "example" /
                                "openapi-3-2-self-outside-base.json");
    EXPECT_EQ(error.uri(), "https://other.com/api");
    EXPECT_EQ(error.base(), "https://example.com/schemas");
  }
}

TEST(example_openapi_unsupported_version) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  try {
    RESOLVER_IMPORT(resolver, "example", "openapi-unsupported-version.json");
    FAIL();
  } catch (
      const sourcemeta::one::ResolverUnsupportedOpenAPIVersionError &error) {
    EXPECT_EQ(error.path(), std::filesystem::path{SCHEMAS_PATH} / "example" /
                                "openapi-unsupported-version.json");
    EXPECT_EQ(error.version(), "4.0.0");
  }
}

// A reference reaching a document nothing holds resolves nowhere, which has
// nothing to do with what this version supports
TEST(example_openapi_external_reference) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  const auto result{
      RESOLVER_IMPORT(resolver, "example", "openapi-external-reference.json")};
  try {
    EXPECT_FALSE(resolver.openapi(result.first.get()).has_value());
    FAIL();
  } catch (
      const sourcemeta::one::ResolverUnresolvableOpenAPIReferenceError &error) {
    EXPECT_EQ(error.path(), std::filesystem::path{SCHEMAS_PATH} / "example" /
                                "openapi-external-reference.json");
    EXPECT_EQ(error.reference(), "https://other.com/shared#/paths/~1pets");
    EXPECT_EQ(sourcemeta::core::to_string(error.location()),
              "/paths/~1pets/$ref");
  }
}

// And neither does a reference naming a position of the OpenAPI description
// itself that the OpenAPI description does not hold
TEST(example_openapi_internal_dangling_reference) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  const auto result{RESOLVER_IMPORT(
      resolver, "example", "openapi-internal-dangling-reference.json")};
  try {
    EXPECT_FALSE(resolver.openapi(result.first.get()).has_value());
    FAIL();
  } catch (
      const sourcemeta::one::ResolverUnresolvableOpenAPIReferenceError &error) {
    EXPECT_EQ(error.path(), std::filesystem::path{SCHEMAS_PATH} / "example" /
                                "openapi-internal-dangling-reference.json");
    EXPECT_EQ(error.reference(), "#/components/pathItems/Nope");
    EXPECT_EQ(sourcemeta::core::to_string(error.location()),
              "/paths/~1pets/$ref");
  }
}

// A reference reaching a document this catalog does hold is an OpenAPI
// description built out of several, which is served as the documents it is
// made of, each of them reaching the others under the identity this instance
// gives them
TEST(example_openapi_sibling_reference) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "openapi-sibling-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-sibling-reference.json",
      "https://example.com/schemas/openapi-sibling-reference",
      "http://localhost:8000/example/openapi-sibling-reference",
      R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {
      "/pets": {
        "$ref": "openapi-sibling-target#/components/pathItems/Pets"
      }
    }
  })JSON");
}

// Every spelling a reference may take reaches the same document, and each one
// is rewritten into what a reader of the served document resolves against the
// identity it is served under. A reference written against the root of this
// instance is already in those terms, so it is left exactly as it was
TEST(example_openapi_reference_spellings) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "openapi-spellings-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-reference-spellings.json",
      "https://example.com/schemas/openapi-reference-spellings",
      "http://localhost:8000/example/openapi-reference-spellings",
      R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/openapi-reference-spellings",
    "info": {
      "title": "Spellings",
      "version": "1.0.0"
    },
    "security": [
      {
        "openapi-spellings-target#/components/securitySchemes/Key": []
      }
    ],
    "paths": {
      "/dogs": {
        "get": {
          "parameters": [
            {
              "$ref": "./openapi-spellings-target#/components/parameters/Page"
            }
          ],
          "responses": {
            "200": {
              "description": "Every dog",
              "headers": {
                "X-Limit": {
                  "$ref": "openapi-spellings-target#/components/headers/Limit"
                }
              }
            },
            "404": {
              "$ref": "openapi-spellings-target#/components/responses/NotFound"
            }
          }
        }
      },
      "/pets": {
        "$ref": "openapi-spellings-target#/components/pathItems/Pets"
      }
    },
    "components": {
      "schemas": {
        "Dog": {
          "type": "object",
          "properties": {
            "pet": {
              "$ref": "http://localhost:8000/example/openapi-spellings-target#/components/schemas/Pet"
            }
          }
        }
      }
    }
  })JSON");
}

// What follows the hash of a reference is never rewritten, only the document
// side of it is, so an anchor reaches the schema it named before. An anchor is
// a spelling only the schemas admit, as a reference of this specification
// names a position and nothing else
TEST(example_openapi_anchor_reference) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "openapi-anchor-target.json");
  RESOLVER_ADD_OPENAPI(resolver, "example", "openapi-anchor-reference.json",
                       "https://example.com/schemas/openapi-anchor-reference",
                       "http://localhost:8000/example/openapi-anchor-reference",
                       R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Anchor reference",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "Use": {
          "$ref": "openapi-anchor-target#Cat"
        }
      }
    }
  })JSON");
}

// And a position outside the Components Object is reached the same way, a
// percent encoded template expression in the pointer included, which comes
// back exactly as it went in
TEST(example_openapi_templated_path_reference) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "openapi-templated-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-templated-reference.json",
      "https://example.com/schemas/openapi-templated-reference",
      "http://localhost:8000/example/openapi-templated-reference",
      R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Templated reference",
      "version": "1.0.0"
    },
    "paths": {
      "/dogs": {
        "get": {
          "responses": {
            "404": {
              "$ref": "openapi-templated-target#/paths/~1pets~1%7Bid%7D/get/responses/404"
            }
          }
        }
      }
    }
  })JSON");
}

// A dialect an OpenAPI description names relative to itself resolves against
// the identity of the document that names it, which is the directory it sits
// in rather than the root of the collection it belongs to
TEST(example_openapi_relative_dialect) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(
      resolver, "example", "nested/openapi-relative-dialect.json",
      "https://example.com/schemas/nested/openapi-relative-dialect",
      "http://localhost:8000/example/nested/openapi-relative-dialect",
      R"JSON({
    "openapi": "3.1.1",
    "jsonSchemaDialect": "http://localhost:8000/example/nested/dialect",
    "info": {
      "title": "Relative dialect",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

// A Schema Object that declares an identifier of its own is what a reference
// inside it is measured against, not the OpenAPI description. The served
// document carries such an identifier exactly as it was written, so one
// written relative to the document carries along with it and everything under
// it is rebased against it rather than against the document
TEST(example_openapi_nested_identifier) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "nested/openapi-nested-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-nested-identifier.json",
      "https://example.com/schemas/openapi-nested-identifier",
      "http://localhost:8000/example/openapi-nested-identifier",
      R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Nested identifier",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "Pet": {
          "$id": "nested/pet",
          "oneOf": [
            {
              "$ref": "openapi-nested-target"
            }
          ],
          "discriminator": {
            "propertyName": "kind",
            "mapping": {
              "target": "./openapi-nested-target"
            }
          }
        }
      }
    }
  })JSON");
}

// A Discriminator Object mapping names a schema either by the name of a
// component or by a URI reference, and only the second is in terms of an
// identity. A name is resolved from the entry document wherever the
// Discriminator Object sits, so serving the document elsewhere does not move
// what a name reaches
TEST(example_openapi_discriminator_mapping) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "openapi-spellings-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-discriminator-mapping.json",
      "https://example.com/schemas/openapi-discriminator-mapping",
      "http://localhost:8000/example/openapi-discriminator-mapping",
      R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/openapi-discriminator-mapping",
    "info": {
      "title": "Discriminator",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "Cat": {
          "type": "object"
        },
        "Pet": {
          "oneOf": [
            {
              "$ref": "openapi-spellings-target#/components/schemas/Pet"
            },
            {
              "$ref": "#/components/schemas/Cat"
            }
          ],
          "discriminator": {
            "propertyName": "kind",
            "mapping": {
              "shared": "openapi-spellings-target#/components/schemas/Pet",
              "named": "Cat",
              "fragment": "#/components/schemas/Cat"
            }
          }
        }
      }
    }
  })JSON");
}

// The name a component goes by admits no slash, so a Discriminator Object
// mapping relativised down to a single segment is a value that this
// specification reads as such a name, which is a schema of the entry document
// rather than the one the author named. The segment that says otherwise is
// written alongside it, and a mapping that does name a component is left as it
// was written even where the two spellings coincide
TEST(example_openapi_discriminator_mapping_single_segment) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "openapi-discriminator-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-discriminator-collision.json",
      "https://example.com/schemas/openapi-discriminator-collision",
      "http://localhost:8000/example/openapi-discriminator-collision",
      R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/openapi-discriminator-collision",
    "info": {
      "title": "Collision",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "openapi-discriminator-target": {
          "type": "object"
        },
        "Pet": {
          "oneOf": [
            {
              "$ref": "openapi-discriminator-target"
            },
            {
              "$ref": "#/components/schemas/openapi-discriminator-target"
            }
          ],
          "discriminator": {
            "propertyName": "kind",
            "mapping": {
              "spelled": "./openapi-discriminator-target",
              "named": "openapi-discriminator-target"
            }
          }
        }
      }
    }
  })JSON");
}

// A mapping that comes out of the rebase as a fragment alone names a place of
// the document that spells it, which is no name a component goes by either, so
// it is left as it is rather than turned into a reference to the collection
// that holds the document
TEST(example_openapi_discriminator_mapping_self_anchor) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-discriminator-self-anchor.json",
      "https://example.com/schemas/openapi-discriminator-self-anchor",
      "http://localhost:8000/example/openapi-discriminator-self-anchor",
      R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Self anchor",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "Dog": {
          "$anchor": "Dog",
          "type": "object"
        },
        "Pet": {
          "oneOf": [
            {
              "$ref": "#Dog"
            }
          ],
          "discriminator": {
            "propertyName": "kind",
            "mapping": {
              "dog": "#Dog"
            }
          }
        }
      }
    }
  })JSON");
}

// A mapping that relativises to more than one segment says which of the two
// readings it takes on its own, as no name a component goes by is spelled that
// way, so nothing is added to it
TEST(example_openapi_discriminator_mapping_nested_path) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_IMPORT(resolver, "example", "nested/openapi-nested-target.json");
  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-discriminator-nested.json",
      "https://example.com/schemas/openapi-discriminator-nested",
      "http://localhost:8000/example/openapi-discriminator-nested",
      R"JSON({
    "openapi": "3.2.0",
    "$self": "http://localhost:8000/example/openapi-discriminator-nested",
    "info": {
      "title": "Nested",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "Pet": {
          "oneOf": [
            {
              "$ref": "nested/openapi-nested-target"
            }
          ],
          "discriminator": {
            "propertyName": "kind",
            "mapping": {
              "spelled": "nested/openapi-nested-target"
            }
          }
        }
      }
    }
  })JSON");
}

// A reference an OpenAPI description makes into itself by its own absolute
// identity would lead nowhere once the identity is the one this instance serves
// it under, so it is relativised the way a schema reference is
TEST(example_openapi_absolute_self_reference) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(
      resolver, "example", "openapi-absolute-self-reference.json",
      "https://example.com/schemas/openapi-absolute-self-reference",
      "http://localhost:8000/example/openapi-absolute-self-reference",
      R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {},
    "components": {
      "schemas": {
        "Pet": {
          "$ref": "#/components/schemas/Tag"
        },
        "Tag": {
          "type": "string"
        }
      }
    }
  })JSON");
}

// A collection that declares no base takes the instance URL as one, so a
// description has an absolute retrieval URI to be addressed by either way
TEST(no_base_openapi) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "no-base", "openapi.json",
                       "http://localhost:8000/openapi",
                       "http://localhost:8000/no-base/openapi",
                       R"JSON({
    "openapi": "3.1.1",
    "info": {
      "title": "Petstore",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

// An absolute dialect is measured against the collection that declares it, the
// way an absolute identifier is. A collection declaring no base takes the
// instance URL as one, so a dialect naming that base is carried into the
// collection's own served prefix rather than left where it was written
TEST(no_base_openapi_collection_base_dialect) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "no-base", "openapi-base-dialect.json",
                       "http://localhost:8000/openapi-base-dialect",
                       "http://localhost:8000/no-base/openapi-base-dialect",
                       R"JSON({
    "openapi": "3.1.1",
    "jsonSchemaDialect": "http://localhost:8000/no-base/dialect",
    "info": {
      "title": "Base dialect",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

// A mapping naming what this instance serves says so deliberately, which is
// what tells it apart from a collection's base happening to read the same way.
// So the mapped dialect stands as it is, and keeps naming the collection it
// points into rather than gaining the prefix of the one that pointed
// One naming where this instance serves its own collection is already the
// form this instance answers for, so no base is carried into it a second time
TEST(no_base_openapi_served_dialect) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "no-base", "openapi-served-dialect.json",
                       "http://localhost:8000/openapi-served-dialect",
                       "http://localhost:8000/no-base/openapi-served-dialect",
                       R"JSON({
    "openapi": "3.1.1",
    "jsonSchemaDialect": "http://localhost:8000/no-base/dialect",
    "info": {
      "title": "Served dialect",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

// And a dialect naming what this instance serves reaches it the same way,
// however it spells the scheme or the host
TEST(no_base_openapi_served_dialect_uppercase_scheme) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(
      resolver, "no-base", "openapi-served-dialect-uppercase-scheme.json",
      "http://localhost:8000/openapi-served-dialect-uppercase-scheme",
      "http://localhost:8000/no-base/openapi-served-dialect-uppercase-scheme",
      R"JSON({
    "openapi": "3.1.1",
    "jsonSchemaDialect": "http://localhost:8000/no-base/dialect",
    "info": {
      "title": "Served dialect spelled with an uppercase scheme",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

TEST(no_base_openapi_served_dialect_uppercase_host) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(
      resolver, "no-base", "openapi-served-dialect-uppercase-host.json",
      "http://localhost:8000/openapi-served-dialect-uppercase-host",
      "http://localhost:8000/no-base/openapi-served-dialect-uppercase-host",
      R"JSON({
    "openapi": "3.1.1",
    "jsonSchemaDialect": "http://localhost:8000/no-base/dialect",
    "info": {
      "title": "Served dialect spelled with an uppercase host",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

TEST(no_base_openapi_mapped_dialect) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD_OPENAPI(resolver, "no-base", "openapi-mapped-dialect.json",
                       "http://localhost:8000/openapi-mapped-dialect",
                       "http://localhost:8000/no-base/openapi-mapped-dialect",
                       R"JSON({
    "openapi": "3.1.1",
    "jsonSchemaDialect": "http://localhost:8000/elsewhere/dialect",
    "info": {
      "title": "Mapped dialect",
      "version": "1.0.0"
    },
    "paths": {}
  })JSON");
}

// The schema half of the resolver answers for no OpenAPI description, which is
// what makes a catalog schema referencing into one fail the way a reference to
// nothing fails
TEST(example_openapi_is_no_schema) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  const auto result{
      RESOLVER_IMPORT(resolver, "example", "openapi-description.json")};
  EXPECT_FALSE(resolver(result.first.get()).has_value());
}

// And the OpenAPI half answers for no schema, which is what keeps a reference
// that spelled out a document of this specification from being handed one
TEST(example_schema_is_no_openapi) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  const auto result{
      RESOLVER_IMPORT(resolver, "example", "2020-12-with-id.json")};
  EXPECT_FALSE(resolver.openapi(result.first.get()).has_value());
}

// An `openapi` member of any other type declares no revision, so the file goes
// on being read as a schema
TEST(example_openapi_non_string_version) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(resolver, "example", "openapi-non-string-version.json",
               "https://example.com/schemas/openapi-non-string-version",
               "http://localhost:8000/example/openapi-non-string-version",
               R"JSON({
    "$schema": "http://json-schema.org/draft-07/schema#",
    "$id": "http://localhost:8000/example/openapi-non-string-version",
    "openapi": 3.1,
    "type": "string"
  })JSON");
}

TEST(example_official_2020_12_meta) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  const auto resolved{resolver("https://json-schema.org/draft/2020-12/schema")};
  EXPECT_TRUE(resolved.has_value());
  const auto official{sourcemeta::core::schema_resolver(
      "https://json-schema.org/draft/2020-12/schema")};
  EXPECT_TRUE(official.has_value());
  EXPECT_EQ(resolved.value(), official.value());
}

TEST(example_2020_12_with_id) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-with-id.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");
}

TEST(example_2020_12_with_id_json) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-with-id-json.json",
               "https://example.com/schemas/2020-12-with-id-json",
               "http://localhost:8000/example/2020-12-with-id-json",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id-json"
  })JSON");
}

TEST(example_2020_12_with_id_schema_json) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-with-id.schema.json",
               "https://example.com/schemas/2020-12-with-id",
               "http://localhost:8000/example/2020-12-with-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-with-id"
  })JSON");
}

TEST(example_2020_12_without_id_schema_json) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-without-id.schema.json",
               "https://example.com/schemas/2020-12-without-id",
               "http://localhost:8000/example/2020-12-without-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-without-id"
  })JSON");
}

TEST(example_2020_12_schema_extension) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-schema-extension.json",
               "https://example.com/schemas/schema-extension",
               "http://localhost:8000/example/schema-extension",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/schema-extension"
  })JSON");
}

TEST(example_2020_12_yaml_extension) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-yaml-extension.json",
               "https://example.com/schemas/yaml-extension",
               "http://localhost:8000/example/yaml-extension",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/yaml-extension"
  })JSON");
}

TEST(example_2020_12_yml_extension) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-yml-extension.json",
               "https://example.com/schemas/yml-extension",
               "http://localhost:8000/example/yml-extension",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/yml-extension"
  })JSON");
}

TEST(example_2020_12_schema_yaml_extension) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-schema-yaml-extension.json",
               "https://example.com/schemas/schema-yaml-extension",
               "http://localhost:8000/example/schema-yaml-extension",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/schema-yaml-extension"
  })JSON");
}

TEST(example_2020_12_schema_yml_extension) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-schema-yml-extension.json",
               "https://example.com/schemas/schema-yml-extension",
               "http://localhost:8000/example/schema-yml-extension",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/schema-yml-extension"
  })JSON");
}

TEST(example_2020_12_yaml_json_mix_extension) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-yaml-json-mix-extension.json",
               "https://example.com/schemas/yaml-json-mix-extension",
               "http://localhost:8000/example/yaml-json-mix-extension",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/yaml-json-mix-extension"
  })JSON");
}

TEST(example_2020_12_semver) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-semver.json",
               "https://example.com/schemas/semver/v1.2.3",
               "http://localhost:8000/example/semver/v1.2.3",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/semver/v1.2.3"
  })JSON");
}

TEST(example_2020_12_pointer_ref_casing_relative) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(
      resolver, "example", "2020-12-pointer-ref-casing-relative.json",
      "https://example.com/schemas/2020-12-pointer-ref-casing-relative",
      "http://localhost:8000/example/2020-12-pointer-ref-casing-relative",
      R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-pointer-ref-casing-relative",
    "$ref": "relative#/$defs/fooBar",
    "$defs": {
      "relative": {
        "$id": "relative",
        "$defs": { "fooBar": { "type": "string" } }
      }
    }
  })JSON");
}

TEST(example_only_id) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "only-id.json",
               "https://example.com/schemas/only-id",
               "http://localhost:8000/example/only-id",
               R"JSON({
    "$schema": "http://json-schema.org/draft-07/schema#",
    "$id": "http://localhost:8000/example/only-id"
  })JSON");
}

TEST(example_2020_12_anonymous) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-anonymous.json",
               "https://example.com/schemas/2020-12-anonymous",
               "http://localhost:8000/example/2020-12-anonymous",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-anonymous"
  })JSON");
}

TEST(example_2020_12_embedded_resource) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-embedded-resource.json",
               "https://example.com/schemas/2020-12-embedded-resource",
               "http://localhost:8000/example/2020-12-embedded-resource",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-embedded-resource",
    "$defs": {
      "string": {
        "$id": "string",
        "type": "string"
      }
    }
  })JSON");

  // The resolver does not expose embedded resources
  EXPECT_FALSE(resolver("http://localhost:8000/example/string").has_value());
  EXPECT_FALSE(
      resolver("http://localhost:8000/example/string.json").has_value());
}

TEST(example_2020_12_absolute_ref) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  // We expect absolute references to be made relative
  RESOLVER_ADD(resolver, "example", "2020-12-absolute-ref.json",
               "https://example.com/schemas/2020-12-absolute-ref",
               "http://localhost:8000/example/2020-12-absolute-ref",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-absolute-ref",
    "$ref": "2020-12-id"
  })JSON");
}

// The scheme and the host of a URI are case-insensitive, per RFC 3986 Sections
// 3.1 and 3.2.2, so a reference reaches the collection's base however it
// happens to spell either of them
TEST(example_2020_12_absolute_ref_uppercase_scheme) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(
      resolver, "example", "2020-12-absolute-ref-uppercase-scheme.json",
      "https://example.com/schemas/2020-12-absolute-ref-uppercase-scheme",
      "http://localhost:8000/example/2020-12-absolute-ref-uppercase-scheme",
      R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-absolute-ref-uppercase-scheme",
    "$ref": "2020-12-id"
  })JSON");
}

TEST(example_2020_12_absolute_ref_uppercase_host) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(
      resolver, "example", "2020-12-absolute-ref-uppercase-host.json",
      "https://example.com/schemas/2020-12-absolute-ref-uppercase-host",
      "http://localhost:8000/example/2020-12-absolute-ref-uppercase-host",
      R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-absolute-ref-uppercase-host",
    "$ref": "2020-12-id"
  })JSON");
}

TEST(example_2020_12_relative_id) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(resolver, "example", "2020-12-relative-id.json",
               "https://example.com/schemas/2020-12-relative-id",
               "http://localhost:8000/example/2020-12-relative-id",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-relative-id"
  })JSON");
}

TEST(example_2020_12_ref_with_casing) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(resolver, "example", "2020-12-ref-with-casing.json",
               "https://example.com/schemas/2020-12-ref-with-casing",
               "http://localhost:8000/example/2020-12-ref-with-casing",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-ref-with-casing",
    "$ref": "2020-12-id"
  })JSON");
}

TEST(example_2020_12_id_with_casing) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-id-with-casing.json",
               "https://example.com/schemas/2020-12-id-with-casing",
               "http://localhost:8000/example/2020-12-id-with-casing",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-id-with-casing"
  })JSON");

  RESOLVER_EXPECT(resolver,
                  "http://localhost:8000/example/2020-12-iD-WiTh-cASIng",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-id-with-casing"
  })JSON");

  RESOLVER_EXPECT(resolver,
                  "HTTP://LOCALHOST:8000/EXAMPLE/2020-12-ID-WITH-CASING",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-id-with-casing"
  })JSON");
}

TEST(example_2020_12_ref_needs_rebase) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-ref-needs-rebase.json",
               "https://example.com/schemas/2020-12-ref-needs-rebase",
               "http://localhost:8000/example/2020-12-ref-needs-rebase",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-ref-needs-rebase",
    "$ref": "/example/2020-12-with-id"
  })JSON");
}

TEST(example_2020_12_ref_noncanonical_key) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-ref-noncanonical-key.json",
               "https://example.com/schemas/2020-12-ref-noncanonical-key",
               "http://localhost:8000/example/2020-12-ref-noncanonical-key",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-ref-noncanonical-key",
    "$ref": "/example/2020-12-with-id"
  })JSON");
}

TEST(example_2020_12_ref_json_alternative) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-ref-json-alternative.json",
               "https://example.com/schemas/2020-12-ref-json-alternative",
               "http://localhost:8000/example/2020-12-ref-json-alternative",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-ref-json-alternative",
    "$ref": "/example/2020-12-with-id"
  })JSON");
}

TEST(example_2020_12_meta) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-meta.json",
               "https://example.com/schemas/2020-12-meta",
               "http://localhost:8000/example/2020-12-meta",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-meta",
    "$vocabulary": {
      "https://json-schema.org/draft/2020-12/vocab/core": true
    }
  })JSON");
}

TEST(example_2020_12_circular) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-circular.json",
               "https://example.com/schemas/2020-12-circular",
               "http://localhost:8000/example/2020-12-circular",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-circular",
    "$ref": "#"
  })JSON");
}

TEST(example_2020_12_meta_schema) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  const auto schema_result{
      RESOLVER_IMPORT(resolver, "example", "2020-12-meta-schema.json")};

  // We can't resolve it yet until we first satisfy the metaschema
  try {
    resolver(schema_result.first.get());
    FAIL();
  } catch (const sourcemeta::core::SchemaResolutionError &error) {
    EXPECT_EQ(error.identifier(), "http://localhost:8000/example/2020-12-meta");
  }

  // Note we add the metaschema AFTER the schema
  RESOLVER_IMPORT(resolver, "example", "2020-12-meta.json");

  RESOLVER_EXPECT(resolver, schema_result.first.get(), R"JSON({
    "$schema": "http://localhost:8000/example/2020-12-meta",
    "$id": "http://localhost:8000/example/2020-12-meta-schema"
  })JSON");
}

TEST(example_2020_12_meta_schema_repeated_resolution) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_IMPORT(resolver, "example", "2020-12-meta-schema.json");
  RESOLVER_IMPORT(resolver, "example", "2020-12-meta.json");

  RESOLVER_EXPECT(resolver, "http://localhost:8000/example/2020-12-meta",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-meta",
    "$vocabulary": {
      "https://json-schema.org/draft/2020-12/vocab/core": true
    }
  })JSON");

  RESOLVER_EXPECT(resolver, "http://localhost:8000/example/2020-12-meta",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-meta",
    "$vocabulary": {
      "https://json-schema.org/draft/2020-12/vocab/core": true
    }
  })JSON");

  RESOLVER_EXPECT(resolver, "http://localhost:8000/example/2020-12-meta",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-meta",
    "$vocabulary": {
      "https://json-schema.org/draft/2020-12/vocab/core": true
    }
  })JSON");
}

TEST(example_2020_12_base_with_trailing_slash) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2020-12-base-with-trailing-slash.json",
               "https://example.com/schemas/2020-12-base-with-trailing-slash",
               "http://localhost:8000/example/2020-12-base-with-trailing-slash",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/example/2020-12-base-with-trailing-slash"
  })JSON");
}

TEST(base_slash_2020_12_equal_to_base) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "base-slash", "2020-12-equal-to-base.json",
               "https://example.com/slash/2020-12-equal-to-base",
               "http://localhost:8000/base-slash/2020-12-equal-to-base",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/base-slash/2020-12-equal-to-base"
  })JSON");
}

TEST(example_2019_09_recursive_ref) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "2019-09-recursive-ref.json",
               "https://example.com/schemas/2019-09-recursive-ref",
               "http://localhost:8000/example/2019-09-recursive-ref",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2019-09/schema",
    "$id": "http://localhost:8000/example/2019-09-recursive-ref",
    "$recursiveAnchor": true,
    "additionalProperties": {
      "$recursiveRef": "#"
    }
  })JSON");
}

TEST(example_draft4_internal_ref) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "draft4-internal-ref.json",
               "https://example.com/schemas/draft4-internal-ref",
               "http://localhost:8000/example/draft4-internal-ref",
               R"JSON({
    "$schema": "http://json-schema.org/draft-04/schema#",
    "id": "http://localhost:8000/example/draft4-internal-ref",
    "allOf": [ { "$ref": "#/definitions/foo" } ],
    "definitions": {
      "foo": {
        "type": "string"
      }
    }
  })JSON");
}

TEST(example_draft4_trailing_hash_with_ref) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "example", "draft4-trailing-hash-with-ref.json",
               "https://example.com/schemas/draft4-trailing-hash-with-ref",
               "http://localhost:8000/example/draft4-trailing-hash-with-ref",
               R"JSON({
    "$schema": "http://json-schema.org/draft-04/schema#",
    "id": "http://localhost:8000/example/draft4-trailing-hash-with-ref",
    "properties": {
      "foo": { "$ref": "#/properties/bar" },
      "bar": {}
    }
  })JSON");
}

TEST(meta_draft4_override) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "meta-draft4", "draft4-override.json",
               "http://json-schema.org/draft-04/schema",
               "http://localhost:8000/meta-draft4/schema",
               R"JSON({
    "$schema": "http://json-schema.org/draft-04/schema#",
    "id": "http://localhost:8000/meta-draft4/schema"
  })JSON");
}

TEST(entry_lookup) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_IMPORT(resolver, "example", "2020-12-with-id.json");

  const auto &entry{
      resolver.entry("http://localhost:8000/example/2020-12-with-id")};
  EXPECT_EQ(entry.relative_path,
            std::filesystem::path{"example/2020-12-with-id"});
  EXPECT_EQ(entry.original_identifier,
            "https://example.com/schemas/2020-12-with-id");
}

TEST(non_schema_file) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  try {
    RESOLVER_IMPORT(resolver, "example", "non-schema-array.json");
    FAIL();
  } catch (const sourcemeta::one::ResolverNotAResourceError &error) {
    EXPECT_EQ(error.path().filename(), "non-schema-array.json");
  }
}

TEST(no_dialect) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  try {
    RESOLVER_IMPORT(resolver, "no-base", "no-dialect.json");
    FAIL();
  } catch (const sourcemeta::one::ResolverUnknownDialectError &error) {
    EXPECT_STREQ(error.what(), "Could not determine the dialect of the schema");
    EXPECT_EQ(error.path().filename(), "no-dialect.json");
  }
}

TEST(non_string_ref_no_crash) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  const auto result{
      RESOLVER_IMPORT(resolver, "example", "non-string-ref.json")};
  try {
    resolver(result.first.get());
    FAIL();
  } catch (const sourcemeta::core::SchemaReferenceObjectResourceError &error) {
    EXPECT_EQ(error.identifier(), result.first.get());
  }
}

TEST(no_base_anonymous) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  RESOLVER_ADD(resolver, "no-base", "anonymous.json",
               "http://localhost:8000/anonymous",
               "http://localhost:8000/no-base/anonymous",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/no-base/anonymous"
  })JSON");
}

// A document that carries the dialect it names keeps the name it wrote, which
// is the only name the resource it names answers to wherever it is served
TEST(no_base_embedded_dialect) {
  sourcemeta::one::Resolver resolver{shared_configuration()};

  RESOLVER_ADD(resolver, "no-base", "embedded-dialect.json",
               "http://localhost:8000/embedded-dialect",
               "http://localhost:8000/no-base/embedded-dialect",
               R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/no-base/embedded-dialect",
    "$defs": {
      "dialect": {
        "$id": "http://localhost:8000/carried-dialect",
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$vocabulary": {
          "https://json-schema.org/draft/2020-12/vocab/core": true,
          "https://json-schema.org/draft/2020-12/vocab/applicator": true,
          "https://json-schema.org/draft/2020-12/vocab/validation": true
        },
        "$dynamicAnchor": "meta"
      },
      "subject": {
        "$id": "http://localhost:8000/subject",
        "$schema": "http://localhost:8000/carried-dialect",
        "type": "string"
      }
    }
  })JSON");
}

TEST(path_url_with_id) {
  sourcemeta::one::Configuration configuration;
  configuration.url = "http://localhost:8000/v1/catalog";
  sourcemeta::one::Resolver resolver{configuration};
  const auto result{
      RESOLVER_IMPORT(resolver, "example", "2020-12-with-id.json")};
  EXPECT_EQ(result.second.get().original_identifier,
            "https://example.com/schemas/2020-12-with-id");
  EXPECT_EQ(result.first.get(),
            "http://localhost:8000/v1/catalog/example/2020-12-with-id");
  RESOLVER_EXPECT(resolver,
                  "http://localhost:8000/v1/catalog/example/2020-12-with-id",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/v1/catalog/example/2020-12-with-id"
  })JSON");
}

TEST(path_url_anonymous) {
  sourcemeta::one::Configuration configuration;
  configuration.url = "http://localhost:8000/v1/catalog";
  sourcemeta::one::Resolver resolver{configuration};
  const auto result{
      RESOLVER_IMPORT(resolver, "example", "2020-12-anonymous.json")};
  EXPECT_EQ(result.second.get().original_identifier,
            "https://example.com/schemas/2020-12-anonymous");
  EXPECT_EQ(result.first.get(),
            "http://localhost:8000/v1/catalog/example/2020-12-anonymous");
  RESOLVER_EXPECT(resolver,
                  "http://localhost:8000/v1/catalog/example/2020-12-anonymous",
                  R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/v1/catalog/example/2020-12-anonymous"
  })JSON");
}

TEST(path_url_absolute_ref) {
  sourcemeta::one::Configuration configuration;
  configuration.url = "http://localhost:8000/v1/catalog";
  sourcemeta::one::Resolver resolver{configuration};
  const auto result{
      RESOLVER_IMPORT(resolver, "example", "2020-12-absolute-ref.json")};
  EXPECT_EQ(result.second.get().original_identifier,
            "https://example.com/schemas/2020-12-absolute-ref");
  EXPECT_EQ(result.first.get(),
            "http://localhost:8000/v1/catalog/example/2020-12-absolute-ref");
  RESOLVER_EXPECT(
      resolver, "http://localhost:8000/v1/catalog/example/2020-12-absolute-ref",
      R"JSON({
    "$schema": "https://json-schema.org/draft/2020-12/schema",
    "$id": "http://localhost:8000/v1/catalog/example/2020-12-absolute-ref",
    "$ref": "2020-12-id"
  })JSON");
}

TEST(emplace_accepts_a_cache_hit_whose_artifact_is_present) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  const auto source_path{std::filesystem::path{SCHEMAS_PATH} / "example" /
                         "2020-12-with-id.json"};
  resolver.emplace(
      "http://localhost:8000/example/2020-12-with-id",
      {.path = source_path,
       .relative_path = "example/2020-12-with-id",
       .mtime = std::filesystem::last_write_time(source_path),
       .evaluate = true,
       .cache_path = source_path,
       .dialect = "https://json-schema.org/draft/2020-12/schema",
       .original_identifier = "https://example.com/schemas/2020-12-with-id",
       .collection = &std::get<sourcemeta::one::Configuration::Collection>(
           shared_configuration().entries.at("example"))});
  EXPECT_EQ(resolver.entry("http://localhost:8000/example/2020-12-with-id")
                .cache_path.value(),
            source_path);
}

TEST(emplace_refuses_a_cache_hit_whose_artifact_cannot_be_examined) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  const auto source_path{std::filesystem::path{SCHEMAS_PATH} / "example" /
                         "2020-12-with-id.json"};
  // A component longer than any filesystem accepts makes examining the path
  // an error rather than a clean answer, in every environment including
  // running as root, where permission denials cannot be provoked
  const auto unexaminable_path{std::filesystem::path{SCHEMAS_PATH} /
                               std::string(300, 'x') / "schema.metapack"};
  try {
    resolver.emplace(
        "http://localhost:8000/example/2020-12-with-id",
        {.path = source_path,
         .relative_path = "example/2020-12-with-id",
         .mtime = std::filesystem::last_write_time(source_path),
         .evaluate = true,
         .cache_path = unexaminable_path,
         .dialect = "https://json-schema.org/draft/2020-12/schema",
         .original_identifier = "https://example.com/schemas/2020-12-with-id",
         .collection = &std::get<sourcemeta::one::Configuration::Collection>(
             shared_configuration().entries.at("example"))});
    FAIL();
  } catch (const sourcemeta::one::ResolverMissingCachedArtifactError &error) {
    EXPECT_STREQ(
        error.what(),
        "The build state references an artifact that no longer exists on disk");
    EXPECT_EQ(error.path(), unexaminable_path);
  }
}

TEST(emplace_refuses_a_cache_hit_whose_artifact_is_gone) {
  sourcemeta::one::Resolver resolver{shared_configuration()};
  const auto source_path{std::filesystem::path{SCHEMAS_PATH} / "example" /
                         "2020-12-with-id.json"};
  const std::filesystem::path missing_path{"/no/such/cache/schema.metapack"};
  try {
    resolver.emplace(
        "http://localhost:8000/example/2020-12-with-id",
        {.path = source_path,
         .relative_path = "example/2020-12-with-id",
         .mtime = std::filesystem::last_write_time(source_path),
         .evaluate = true,
         .cache_path = missing_path,
         .dialect = "https://json-schema.org/draft/2020-12/schema",
         .original_identifier = "https://example.com/schemas/2020-12-with-id",
         .collection = &std::get<sourcemeta::one::Configuration::Collection>(
             shared_configuration().entries.at("example"))});
    FAIL();
  } catch (const sourcemeta::one::ResolverMissingCachedArtifactError &error) {
    EXPECT_STREQ(
        error.what(),
        "The build state references an artifact that no longer exists on disk");
    EXPECT_EQ(error.path(), missing_path);
  }
}
