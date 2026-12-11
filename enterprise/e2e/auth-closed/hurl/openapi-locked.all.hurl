# This registry is closed in its entirety, so an OpenAPI description it holds
# is readable only to a caller one of the registry-wide policies admits. A
# description is where a closed registry leaks most cheaply if it leaks at all,
# because a single document names every route, parameter and payload shape the
# service behind it accepts.
#
# The credential that opens only the MCP endpoint is carried through every
# question below. It reaches the surface and is refused the catalog, which is
# the distinction a surface-level gate alone would miss. Every answer is
# asserted whole, headers included, and round-tripped through the schema its
# own surface advertises.

# No credential, the document: answered as a path that is not there rather than
# as one that exists and is withheld, and with no challenge, since a challenge
# would itself say something is there to be unlocked
GET {{base}}/catalog/private-api.json
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
notfound_body: body
notfound_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
header "WWW-Authenticate" not exists
{
  "type": "urn:sourcemeta:one:not-found",
  "title": "Not Found",
  "status": 404,
  "detail": "There is nothing at this URL"
}

POST {{base}}/self/v1/api/schemas/evaluate{{notfound_schema}}
Authorization: Bearer full-secret-key
```
{{notfound_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The credential that opens the MCP endpoint and nothing else is told the same
# thing, so holding a credential this registry issued is not what admits a
# caller to a description. What it is a credential for is
GET {{base}}/catalog/private-api.json
Authorization: Bearer mcp-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
notfound_mcp_body: body
notfound_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "WWW-Authenticate" not exists
body == {{notfound_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{notfound_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{notfound_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The credential that opens the registry reads the document in full
GET {{base}}/catalog/private-api.json
Authorization: Bearer full-secret-key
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
    "title": "A locked API",
    "version": "1.0.0"
  },
  "paths": {
    "/records": {
      "get": {
        "responses": {
          "200": {
            "description": "Every record this registry holds",
            "content": {
              "application/json": {
                "schema": {
                  "$ref": "#/components/schemas/Record"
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
      "Record": {
        "$ref": "example"
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{document_schema}}
Authorization: Bearer full-secret-key
```
{{document_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The surface that reads a description rather than serving it challenges for a
# credential instead of answering as not-found, because the surface itself is
# what the policy covers. The challenge names the realm and nothing about what
# was asked for, and the problem document says only that something is required
GET {{base}}/self/v1/api/metadata/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
unauthorized_body: body
unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
{
  "type": "urn:sourcemeta:one:authentication-required",
  "title": "Unauthorized",
  "status": 401,
  "detail": "This resource requires authentication"
}

POST {{base}}/self/v1/api/schemas/evaluate{{unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/metadata/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
metadata_unauthorized_mcp_body: body
metadata_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{metadata_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependencies_unauthorized_body: body
dependencies_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{dependencies_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependencies_unauthorized_mcp_body: body
dependencies_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{dependencies_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependents_unauthorized_body: body
dependents_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{dependents_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependents_unauthorized_mcp_body: body
dependents_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{dependents_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
health_unauthorized_body: body
health_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{health_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{health_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
health_unauthorized_mcp_body: body
health_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{health_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{health_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/locations/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
locations_unauthorized_body: body
locations_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{locations_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/locations/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
locations_unauthorized_mcp_body: body
locations_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{locations_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
positions_unauthorized_body: body
positions_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{positions_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
positions_unauthorized_mcp_body: body
positions_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{positions_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/schemas/stats/catalog/private-api
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
stats_unauthorized_body: body
stats_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{stats_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/schemas/stats/catalog/private-api
Authorization: Bearer mcp-secret-key
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
stats_unauthorized_mcp_body: body
stats_unauthorized_mcp_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_unauthorized_mcp_schema}}
Authorization: Bearer full-secret-key
```
{{stats_unauthorized_mcp_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# What the registry credential reads, so the challenges above are the policy
# and not an endpoint that answers for nobody
GET {{base}}/self/v1/api/metadata/catalog/private-api
Authorization: Bearer full-secret-key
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
  "bytes": 576,
  "bytesBundled": 782,
  "identifier": "{{base}}/catalog/private-api",
  "path": "/catalog/private-api",
  "type": "openapi",
  "conformsTo": "https://spec.openapis.org/oas/v3.1",
  "dialect": "https://spec.openapis.org/oas/3.1/dialect/base",
  "baseDialect": "https://json-schema.org/draft/2020-12/schema",
  "title": "A locked API",
  "health": 100,
  "metaschema": false,
  "examples": [],
  "conversions": {},
  "dependencies": 1,
  "alert": null,
  "priority": 50,
  "breadcrumb": [
    {
      "name": "catalog",
      "path": "/catalog/"
    },
    {
      "name": "private-api",
      "path": "/catalog/private-api"
    }
  ],
  "private": true
}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_schema}}
Authorization: Bearer full-secret-key
```
{{metadata_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/catalog/private-api
Authorization: Bearer full-secret-key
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
      "identifier": "{{base}}/catalog/private-api",
      "type": "openapi",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "location": "/components/schemas/Record/$ref"
    },
    "to": {
      "identifier": "{{base}}/catalog/example",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_schema}}
Authorization: Bearer full-secret-key
```
{{dependencies_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Bundling is gated with the description, which matters more here than
# elsewhere: the bundle carries the referenced schema inline, so one served
# without a credential would disclose two resources rather than one
GET {{base}}/catalog/private-api.json?bundle
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
bundle_notfound_body: body
bundle_notfound_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{notfound_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{bundle_notfound_schema}}
Authorization: Bearer full-secret-key
```
{{bundle_notfound_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/catalog/private-api.json?bundle
Authorization: Bearer full-secret-key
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
    "title": "A locked API",
    "version": "1.0.0"
  },
  "paths": {
    "/records": {
      "get": {
        "responses": {
          "200": {
            "description": "Every record this registry holds",
            "content": {
              "application/json": {
                "schema": {
                  "$ref": "#/components/schemas/Record"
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
      "Record": {
        "$ref": "{{base}}/catalog/example"
      },
      "example": {
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "{{base}}/catalog/example",
        "type": "string"
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{bundle_schema}}
Authorization: Bearer full-secret-key
```
{{bundle_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The MCP surface is a second way in. Unauthenticated it challenges, and this
# challenge carries where the protected-resource metadata lives, which the
# plain API surface has no reason to advertise
POST {{base}}/self/v1/mcp
Accept: application/json, text/event-stream
MCP-Protocol-Version: 2025-11-25
Content-Type: application/json
```
{ "jsonrpc": "2.0", "id": 1, "method": "resources/list" }
```
HTTP 401
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag, WWW-Authenticate
WWW-Authenticate: Bearer realm="registry", resource_metadata="{{base}}/.well-known/oauth-protected-resource/self/v1/mcp"
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
mcp_unauthorized_body: body
mcp_unauthorized_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{unauthorized_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{mcp_unauthorized_schema}}
Authorization: Bearer full-secret-key
```
{{mcp_unauthorized_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The credential that opens the endpoint is not a credential for what it
# serves. It is admitted and then handed an empty catalog, rather than being
# refused at the door and told nothing
POST {{base}}/self/v1/mcp
Authorization: Bearer mcp-secret-key
Accept: application/json, text/event-stream
MCP-Protocol-Version: 2025-11-25
Content-Type: application/json
```
{ "jsonrpc": "2.0", "id": 1, "method": "resources/list" }
```
HTTP 200
Content-Type: application/json
Cache-Control: no-store
MCP-Protocol-Version: 2025-11-25
Link: </self/v1/schemas/mcp/response>; rel="describedby"
Access-Control-Allow-Origin: {{base}}
Access-Control-Expose-Headers: Link, ETag
[Captures]
mcp_empty_body: body
mcp_empty_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "Vary" not exists
{
  "jsonrpc": "2.0",
  "id": 1,
  "result": {
    "resources": []
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{mcp_empty_schema}}
Authorization: Bearer full-secret-key
```
{{mcp_empty_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Naming the description outright is refused the same way, so the empty listing
# above is not merely an index that was never built for this credential
POST {{base}}/self/v1/mcp
Authorization: Bearer mcp-secret-key
Accept: application/json, text/event-stream
MCP-Protocol-Version: 2025-11-25
Content-Type: application/json
```
{
  "jsonrpc": "2.0",
  "id": 2,
  "method": "resources/read",
  "params": { "uri": "{{base}}/catalog/private-api" }
}
```
HTTP 200
Content-Type: application/json
Cache-Control: no-store
MCP-Protocol-Version: 2025-11-25
Link: </self/v1/schemas/mcp/response>; rel="describedby"
[Captures]
mcp_read_refused_body: body
mcp_read_refused_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "Vary" not exists
{
  "jsonrpc": "2.0",
  "id": 2,
  "error": {
    "code": -32002,
    "message": "Resource not found"
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{mcp_read_refused_schema}}
Authorization: Bearer full-secret-key
```
{{mcp_read_refused_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# And the credential for the registry reads it over the same surface, so the
# refusal above belongs to the credential rather than to the surface
POST {{base}}/self/v1/mcp
Authorization: Bearer full-secret-key
Accept: application/json, text/event-stream
MCP-Protocol-Version: 2025-11-25
Content-Type: application/json
```
{
  "jsonrpc": "2.0",
  "id": 2,
  "method": "resources/read",
  "params": { "uri": "{{base}}/catalog/private-api" }
}
```
HTTP 200
Content-Type: application/json
Cache-Control: no-store
MCP-Protocol-Version: 2025-11-25
Link: </self/v1/schemas/mcp/response>; rel="describedby"
[Captures]
mcp_read_body: body
mcp_read_schema: header "Link" regex "<([^>]+)>"
[Asserts]
{
  "jsonrpc": "2.0",
  "id": 2,
  "result": {
    "contents": [
      {
        "uri": "{{base}}/catalog/private-api",
        "mimeType": "application/openapi+json",
        "text": "{\n  \"openapi\": \"3.1.1\",\n  \"info\": {\n    \"title\": \"A locked API\",\n    \"version\": \"1.0.0\"\n  },\n  \"paths\": {\n    \"/records\": {\n      \"get\": {\n        \"responses\": {\n          \"200\": {\n            \"description\": \"Every record this registry holds\",\n            \"content\": {\n              \"application/json\": {\n                \"schema\": {\n                  \"$ref\": \"#/components/schemas/Record\"\n                }\n              }\n            }\n          }\n        }\n      }\n    }\n  },\n  \"components\": {\n    \"schemas\": {\n      \"Record\": {\n        \"$ref\": \"example\"\n      }\n    }\n  }\n}"
      }
    ]
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{mcp_read_schema}}
Authorization: Bearer full-secret-key
```
{{mcp_read_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true
