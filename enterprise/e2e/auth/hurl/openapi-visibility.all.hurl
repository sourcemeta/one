# An OpenAPI description is a resource of this catalog like any other, so every
# policy that decides who reads a schema decides who reads a description. This
# walks the whole per-resource surface of one the reports policy gates, against
# a caller it turns away and a caller it admits, so a surface that answered for
# the gated description would fail here rather than quietly serve it.
#
# What makes a description worth walking separately is how much of it is
# readable without the document: a title, what specification it conforms to,
# what it reaches for, and how large it becomes once bundled. Each of those is
# served by its own endpoint, and each is a disclosure of its own. Every answer
# is asserted whole and round-tripped through the schema its own surface
# advertises, so neither what it says nor the shape it says it in can drift.

# The document itself, to a caller the policy turns away. The description
# that anybody may read is fetched further down, so a gate that refused
# everybody would fail there rather than pass here
GET {{base}}/private/vault-api.json
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
denied_body: body
denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
{
  "type": "urn:sourcemeta:one:not-found",
  "title": "Not Found",
  "status": 404,
  "detail": "There is nothing at this URL"
}

POST {{base}}/self/v1/api/schemas/evaluate{{denied_schema}}
```
{{denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# A description that was never there, under the same gated prefix. The answer
# matches the one above to the byte, so asking cannot tell a description this
# catalog holds from a name invented on the spot
GET {{base}}/private/ghost-api.json
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
ghost_body: body
ghost_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{ghost_schema}}
```
{{ghost_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The credential the policy accepts reads the document in full, served
# private because the same URL answers differently depending on who asks
GET {{base}}/private/vault-api.json
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/openapi+json
Cache-Control: private, max-age=0, must-revalidate
Vary: User-Agent, Accept-Encoding
Link: </self/v1/schemas/common/openapi/3.1>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
document_body: body
document_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "openapi": "3.1.1",
  "info": {
    "title": "Vault",
    "version": "1.0.0"
  },
  "paths": {
    "/tokens": {
      "get": {
        "responses": {
          "200": {
            "description": "Every token this vault holds",
            "content": {
              "application/json": {
                "schema": {
                  "$ref": "#/components/schemas/Label"
                }
              }
            }
          }
        }
      }
    }
  },
  "components": {
    "schemas": {
      "Label": {
        "$ref": "/public/string"
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{document_schema}}
Authorization: Bearer primary-secret-key
```
{{document_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The description anybody may read, which the same catalog serves without a
# credential. Served public, as this is the answer every caller receives
GET {{base}}/public/catalog-api.json
HTTP 200
Content-Type: application/openapi+json
Cache-Control: public, max-age=0, must-revalidate
Link: </self/v1/schemas/common/openapi/3.1>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
public_document_body: body
public_document_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "openapi": "3.1.1",
  "info": {
    "title": "Catalog",
    "version": "1.0.0"
  },
  "paths": {
    "/labels": {
      "get": {
        "responses": {
          "200": {
            "description": "Every label this catalog publishes",
            "content": {
              "application/json": {
                "schema": {
                  "type": "array"
                }
              }
            }
          }
        }
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{public_document_schema}}
```
{{public_document_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Every endpoint that reads a description without serving the document answers
# for the gated one only once the policy admits the caller. A single one of
# these left open would hand over what the document says without handing over
# the document, so each is walked both ways and each answer asserted whole

GET {{base}}/self/v1/api/metadata/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
metadata_denied_body: body
metadata_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_denied_schema}}
```
{{metadata_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/metadata/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/metadata/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
metadata_body: body
metadata_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "bytes": 569,
  "bytesBundled": 763,
  "identifier": "{{base}}/private/vault-api",
  "path": "/private/vault-api",
  "type": "openapi",
  "conformsTo": "https://spec.openapis.org/oas/v3.1",
  "dialect": "https://spec.openapis.org/oas/3.1/dialect/base",
  "baseDialect": "https://json-schema.org/draft/2020-12/schema",
  "title": "Vault",
  "health": 100,
  "metaschema": false,
  "examples": [],
  "conversions": {},
  "dependencies": 1,
  "alert": null,
  "priority": 50,
  "breadcrumb": [
    {
      "name": "private",
      "path": "/private/"
    },
    {
      "name": "vault-api",
      "path": "/private/vault-api"
    }
  ],
  "private": true
}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_schema}}
Authorization: Bearer primary-secret-key
```
{{metadata_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependencies_denied_body: body
dependencies_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_denied_schema}}
```
{{dependencies_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# What a gated description reaches for is gated with it, even though what it
# reaches is a schema anybody may read. The edge names the description, so
# serving it would disclose both that the description exists and what it
# points at
GET {{base}}/self/v1/api/dependencies/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/dependencies/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
dependencies_body: body
dependencies_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
[
  {
    "from": {
      "identifier": "{{base}}/private/vault-api",
      "type": "openapi",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "location": "/components/schemas/Label/$ref"
    },
    "to": {
      "identifier": "{{base}}/public/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_schema}}
Authorization: Bearer primary-secret-key
```
{{dependencies_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependents_denied_body: body
dependents_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_denied_schema}}
```
{{dependents_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Nothing in this catalog points at the description, and an empty graph is
# still an answer that names it, so it is gated the same way
GET {{base}}/self/v1/api/dependents/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/dependents/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
dependents_body: body
dependents_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
[]

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_schema}}
Authorization: Bearer primary-secret-key
```
{{dependents_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
health_denied_body: body
health_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{health_denied_schema}}
```
{{health_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/health/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
health_body: body
health_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "score": 100,
  "errors": []
}

POST {{base}}/self/v1/api/schemas/evaluate{{health_schema}}
Authorization: Bearer primary-secret-key
```
{{health_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/locations/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
locations_denied_body: body
locations_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_denied_schema}}
```
{{locations_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# What this frames the description into is the shape of the document, down
# to where each part of it sits, so it is gated as the document is
GET {{base}}/self/v1/api/locations/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/locations/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
locations_body: body
locations_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "static": {
    "{{base}}/private/vault-api#/components/schemas/Label": {
      "parent": "/components",
      "type": "schema",
      "root": null,
      "base": "{{base}}/private/vault-api",
      "pointer": "/components/schemas/Label",
      "position": [ 27, 7, 29, 7 ],
      "relativePointer": "/components/schemas/Label",
      "dialect": "https://spec.openapis.org/oas/3.1/dialect/base",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "propertyName": false,
      "orphan": false,
      "defaultDialect": "https://spec.openapis.org/oas/3.1/dialect/base"
    },
    "{{base}}/private/vault-api#/paths/~1tokens/get/responses/200/content/application~1json/schema": {
      "parent": "/paths/~1tokens/get/responses/200/content/application~1json",
      "type": "schema",
      "root": null,
      "base": "{{base}}/private/vault-api",
      "pointer": "/paths/~1tokens/get/responses/200/content/application~1json/schema",
      "position": [ 15, 17, 17, 17 ],
      "relativePointer": "/paths/~1tokens/get/responses/200/content/application~1json/schema",
      "dialect": "https://spec.openapis.org/oas/3.1/dialect/base",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "propertyName": false,
      "orphan": false,
      "defaultDialect": "https://spec.openapis.org/oas/3.1/dialect/base"
    },
    "{{base}}/private/vault-api": {
      "pointer": "",
      "position": [ 1, 1, 32, 1 ],
      "type": "openapi",
      "parent": null,
      "defaultDialect": "https://spec.openapis.org/oas/3.1/dialect/base"
    },
    "{{base}}/private/vault-api#/components": {
      "pointer": "/components",
      "position": [ 25, 3, 31, 3 ],
      "type": "components",
      "parent": ""
    },
    "{{base}}/private/vault-api#/info": {
      "pointer": "/info",
      "position": [ 3, 3, 6, 3 ],
      "type": "info",
      "parent": ""
    },
    "{{base}}/private/vault-api#/paths": {
      "pointer": "/paths",
      "position": [ 7, 3, 24, 3 ],
      "type": "paths",
      "parent": ""
    },
    "{{base}}/private/vault-api#/paths/~1tokens": {
      "pointer": "/paths/~1tokens",
      "position": [ 8, 5, 23, 5 ],
      "type": "path-item",
      "parent": "/paths"
    },
    "{{base}}/private/vault-api#/paths/~1tokens/get": {
      "pointer": "/paths/~1tokens/get",
      "position": [ 9, 7, 22, 7 ],
      "type": "operation",
      "parent": "/paths/~1tokens"
    },
    "{{base}}/private/vault-api#/paths/~1tokens/get/responses": {
      "pointer": "/paths/~1tokens/get/responses",
      "position": [ 10, 9, 21, 9 ],
      "type": "responses",
      "parent": "/paths/~1tokens/get"
    },
    "{{base}}/private/vault-api#/paths/~1tokens/get/responses/200": {
      "pointer": "/paths/~1tokens/get/responses/200",
      "position": [ 11, 11, 20, 11 ],
      "type": "response",
      "parent": "/paths/~1tokens/get/responses"
    },
    "{{base}}/private/vault-api#/paths/~1tokens/get/responses/200/content/application~1json": {
      "pointer": "/paths/~1tokens/get/responses/200/content/application~1json",
      "position": [ 14, 15, 18, 15 ],
      "type": "media-type",
      "parent": "/paths/~1tokens/get/responses/200"
    }
  },
  "dynamic": {}
}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_schema}}
Authorization: Bearer primary-secret-key
```
{{locations_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
positions_denied_body: body
positions_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_denied_schema}}
```
{{positions_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/positions/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
positions_body: body
positions_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "/openapi": [ 2, 3, 2, 20 ],
  "/info/title": [ 4, 5, 4, 20 ],
  "/info/version": [ 5, 5, 5, 22 ],
  "/info": [ 3, 3, 6, 3 ],
  "/paths/~1tokens/get/responses/200/description": [ 12, 13, 12, 57 ],
  "/paths/~1tokens/get/responses/200/content/application~1json/schema/$ref": [
    16,
    19,
    16,
    54
  ],
  "/paths/~1tokens/get/responses/200/content/application~1json/schema": [
    15,
    17,
    17,
    17
  ],
  "/paths/~1tokens/get/responses/200/content/application~1json": [
    14,
    15,
    18,
    15
  ],
  "/paths/~1tokens/get/responses/200/content": [ 13, 13, 19, 13 ],
  "/paths/~1tokens/get/responses/200": [ 11, 11, 20, 11 ],
  "/paths/~1tokens/get/responses": [ 10, 9, 21, 9 ],
  "/paths/~1tokens/get": [ 9, 7, 22, 7 ],
  "/paths/~1tokens": [ 8, 5, 23, 5 ],
  "/paths": [ 7, 3, 24, 3 ],
  "/components/schemas/Label/$ref": [ 28, 9, 28, 32 ],
  "/components/schemas/Label": [ 27, 7, 29, 7 ],
  "/components/schemas": [ 26, 5, 30, 5 ],
  "/components": [ 25, 3, 31, 3 ],
  "": [ 1, 1, 32, 1 ]
}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_schema}}
Authorization: Bearer primary-secret-key
```
{{positions_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/schemas/stats/private/vault-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
stats_denied_body: body
stats_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_denied_schema}}
```
{{stats_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The one thing a description discloses over the schema surface is what its
# embedded Schema Objects add up to, so that is gated with it as well
GET {{base}}/self/v1/api/schemas/stats/private/vault-api
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/schemas/stats/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
stats_body: body
stats_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "https://json-schema.org/draft/2020-12/vocab/core": {
    "$ref": 2
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_schema}}
Authorization: Bearer primary-secret-key
```
{{stats_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Bundling embeds whatever the description reaches, so the bundle of a gated
# description is gated as the description is
GET {{base}}/private/vault-api.json?bundle
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
bundle_denied_body: body
bundle_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{bundle_denied_schema}}
```
{{bundle_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Granted, the bundle carries the schema anybody may read, which is the
# direction a reference is allowed to run: a description nobody may read may
# reach what everybody may
GET {{base}}/private/vault-api.json?bundle
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/openapi+json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/common/openapi/3.1>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
bundle_body: body
bundle_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "openapi": "3.1.1",
  "info": {
    "title": "Vault",
    "version": "1.0.0"
  },
  "paths": {
    "/tokens": {
      "get": {
        "responses": {
          "200": {
            "description": "Every token this vault holds",
            "content": {
              "application/json": {
                "schema": {
                  "$ref": "#/components/schemas/Label"
                }
              }
            }
          }
        }
      }
    }
  },
  "components": {
    "schemas": {
      "Label": {
        "$ref": "{{base}}/public/string"
      },
      "string": {
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "{{base}}/public/string",
        "type": "string"
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{bundle_schema}}
Authorization: Bearer primary-secret-key
```
{{bundle_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# This catalog refuses to evaluate against a description, trace one, or read
# one as RDF, because the schemas it holds are embedded rather than standalone.
# That refusal names the reason, which says a description is there to be
# refused over, so it is itself withheld from a caller the policy turns away:
# what that caller receives is the answer a path nobody ever wrote receives

POST {{base}}/self/v1/api/schemas/evaluate/private/vault-api
Content-Type: application/json
```
{}
```
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
evaluate_refused_denied_body: body
evaluate_refused_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{evaluate_refused_denied_schema}}
```
{{evaluate_refused_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/evaluate/private/vault-api
Authorization: Bearer primary-secret-key
Content-Type: application/json
```
{}
```
HTTP 405
Cache-Control: no-store
Content-Type: application/problem+json
Allow: OPTIONS
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
evaluate_refused_body: body
evaluate_refused_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
{
  "type": "urn:sourcemeta:one:openapi-embedded-schema-unsupported",
  "title": "Method Not Allowed",
  "status": 405,
  "detail": "This operation is not supported on schemas embedded in an OpenAPI description, so add them to the catalog as standalone schemas"
}

POST {{base}}/self/v1/api/schemas/evaluate{{evaluate_refused_schema}}
Authorization: Bearer primary-secret-key
```
{{evaluate_refused_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/trace/private/vault-api
Content-Type: application/json
```
{}
```
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
trace_refused_denied_body: body
trace_refused_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{trace_refused_denied_schema}}
```
{{trace_refused_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/trace/private/vault-api
Authorization: Bearer primary-secret-key
Content-Type: application/json
```
{}
```
HTTP 405
Cache-Control: no-store
Content-Type: application/problem+json
Allow: OPTIONS
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
trace_refused_body: body
trace_refused_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
{
  "type": "urn:sourcemeta:one:openapi-embedded-schema-unsupported",
  "title": "Method Not Allowed",
  "status": 405,
  "detail": "This operation is not supported on schemas embedded in an OpenAPI description, so add them to the catalog as standalone schemas"
}

POST {{base}}/self/v1/api/schemas/evaluate{{trace_refused_schema}}
Authorization: Bearer primary-secret-key
```
{{trace_refused_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/rdf/private/vault-api
Content-Type: application/json
```
{}
```
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
rdf_refused_denied_body: body
rdf_refused_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denied_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{rdf_refused_denied_schema}}
```
{{rdf_refused_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/rdf/private/vault-api
Authorization: Bearer primary-secret-key
Content-Type: application/json
```
{}
```
HTTP 405
Cache-Control: no-store
Content-Type: application/problem+json
Allow: OPTIONS
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
rdf_refused_body: body
rdf_refused_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
{
  "type": "urn:sourcemeta:one:openapi-embedded-schema-unsupported",
  "title": "Method Not Allowed",
  "status": 405,
  "detail": "This operation is not supported on schemas embedded in an OpenAPI description, so add them to the catalog as standalone schemas"
}

POST {{base}}/self/v1/api/schemas/evaluate{{rdf_refused_schema}}
Authorization: Bearer primary-secret-key
```
{{rdf_refused_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The same refusal on the description anybody may read is served to anybody, so
# the refusal is not what the gate withholds above. The existence is
POST {{base}}/self/v1/api/schemas/evaluate/public/catalog-api
Content-Type: application/json
```
{}
```
HTTP 405
Cache-Control: no-store
Content-Type: application/problem+json
Allow: OPTIONS
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
public_refused_body: body
public_refused_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
{
  "type": "urn:sourcemeta:one:openapi-embedded-schema-unsupported",
  "title": "Method Not Allowed",
  "status": 405,
  "detail": "This operation is not supported on schemas embedded in an OpenAPI description, so add them to the catalog as standalone schemas"
}

POST {{base}}/self/v1/api/schemas/evaluate{{public_refused_schema}}
```
{{public_refused_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Search ranks over titles, and a description carries one. A gated description
# is absent from the index a turned-away caller searches rather than present
# and filtered out of the answer
GET {{base}}/self/v1/api/search?q=Vault
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_denied_body: body
search_denied_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[]

POST {{base}}/self/v1/api/schemas/evaluate{{search_denied_schema}}
```
{{search_denied_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/search?q=Vault
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_body: body
search_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[
  {
    "type": "openapi",
    "path": "/private/vault-api",
    "identifier": "{{base}}/private/vault-api",
    "title": "Vault",
    "description": "",
    "priority": 50,
    "health": 100
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{search_schema}}
Authorization: Bearer primary-secret-key
```
{{search_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The description anybody may read is found by anybody, so the index is not
# simply empty for a caller without a credential
GET {{base}}/self/v1/api/search?q=catalog-api
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_public_body: body
search_public_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[
  {
    "type": "openapi",
    "path": "/public/catalog-api",
    "identifier": "{{base}}/public/catalog-api",
    "title": "Catalog",
    "description": "",
    "priority": 50,
    "health": 100
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{search_public_schema}}
```
{{search_public_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The browsable page of a description is gated with the description. A turned
# away caller is given the page for a path that is not there, which carries no
# trace of the description it stands in for. HTML is not a JSON surface, so
# what is asserted here is the whole page's identity through its validator
# rather than a round-trip
GET {{base}}/private/vault-api
Accept: text/html
HTTP 404
Cache-Control: no-store
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
Vary: Accept, Accept-Encoding
[Captures]
missing_page: body
missing_page_etag: header "ETag"
[Asserts]
header "Location" not exists
header "WWW-Authenticate" not exists
xpath "string(//title)" == "Not Found"
body not contains "Vault"
body not contains "vault-api"

# The same page for a description that was never there, so the page is not a
# rendering of anything the gate is holding back
GET {{base}}/private/ghost-api
Accept: text/html
HTTP 404
Cache-Control: no-store
Content-Type: text/html; charset=utf-8
[Asserts]
header "ETag" == {{missing_page_etag}}
body == {{missing_page}}

GET {{base}}/private/vault-api
Accept: text/html
Authorization: Bearer primary-secret-key
HTTP 200
Content-Type: text/html; charset=utf-8
Cache-Control: private, max-age=0, must-revalidate
[Asserts]
header "ETag" != {{missing_page_etag}}
xpath "string(//title)" != "Not Found"
body contains "Vault"
