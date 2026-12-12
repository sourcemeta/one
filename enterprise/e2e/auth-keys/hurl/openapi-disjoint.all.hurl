# Two policies gate this registry and neither admits whom the other does, so a
# description behind one is as unreadable to the other's credential as it is to
# no credential at all. Being governed is not the same as being governed by the
# same policy, and a surface that treated a credential as general admission
# would hand each key the other's API.
#
# There is a description behind each policy, so every refusal below is paired
# with the same question answered for the credential that does admit it. A gate
# that refused everybody would fail those halves rather than pass these. Every
# answer is asserted whole and round-tripped through the schema its own surface
# advertises.

# No credential reads neither description, each answered as a path that is
# not there rather than as one that exists and is withheld
GET {{base}}/vault/secret-api.json
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
anonymous_denial_body: body
anonymous_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
{
  "type": "urn:sourcemeta:one:not-found",
  "title": "Not Found",
  "status": 404,
  "detail": "There is nothing at this URL"
}

POST {{base}}/self/v1/api/schemas/evaluate{{anonymous_denial_schema}}
```
{{anonymous_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/ledger/entry-api.json
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
ledger_anonymous_denial_body: body
ledger_anonymous_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{ledger_anonymous_denial_schema}}
```
{{ledger_anonymous_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The credential of one policy reads that policy's description in full
GET {{base}}/vault/secret-api.json
Authorization: Bearer vault-secret-key
HTTP 200
Content-Type: application/openapi+json
Cache-Control: private, max-age=0, must-revalidate
Vary: User-Agent, Accept-Encoding
Link: </self/v1/schemas/common/openapi/3.1>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
vault_document_body: body
vault_document_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "openapi": "3.1.1",
  "info": {
    "title": "A gated API",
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
                  "$ref": "#/components/schemas/Token"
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
      "Token": {
        "$ref": "../open/string"
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{vault_document_schema}}
Authorization: Bearer vault-secret-key
```
{{vault_document_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# And is turned away from the other policy's description exactly as a caller
# with nothing is. This is the assertion the whole file exists for: the answer
# a credential receives for what it does not open is the answer for a path
# nobody ever wrote, to the byte
GET {{base}}/ledger/entry-api.json
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
vault_sees_no_ledger_body: body
vault_sees_no_ledger_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{vault_sees_no_ledger_schema}}
```
{{vault_sees_no_ledger_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The other policy's credential, the same way round
GET {{base}}/ledger/entry-api.json
Authorization: Bearer ledger-secret-key
HTTP 200
Content-Type: application/openapi+json
Cache-Control: private, max-age=0, must-revalidate
Vary: User-Agent, Accept-Encoding
Link: </self/v1/schemas/common/openapi/3.1>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
ledger_document_body: body
ledger_document_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "openapi": "3.1.1",
  "info": {
    "title": "An API gated by a second policy",
    "version": "1.0.0"
  },
  "paths": {
    "/entries": {
      "get": {
        "responses": {
          "200": {
            "description": "Every entry this ledger holds"
          }
        }
      }
    }
  }
}

POST {{base}}/self/v1/api/schemas/evaluate{{ledger_document_schema}}
Authorization: Bearer ledger-secret-key
```
{{ledger_document_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/vault/secret-api.json
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
ledger_sees_no_vault_body: body
ledger_sees_no_vault_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{ledger_sees_no_vault_schema}}
```
{{ledger_sees_no_vault_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Every endpoint that reads a description rather than serving it draws the
# same line, so none of them is a way around the fetch above

GET {{base}}/self/v1/api/metadata/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
metadata_cross_body: body
metadata_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_cross_schema}}
```
{{metadata_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependencies_cross_body: body
dependencies_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_cross_schema}}
```
{{dependencies_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependents_cross_body: body
dependents_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_cross_schema}}
```
{{dependents_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
health_cross_body: body
health_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{health_cross_schema}}
```
{{health_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/locations/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
locations_cross_body: body
locations_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_cross_schema}}
```
{{locations_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
positions_cross_body: body
positions_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_cross_schema}}
```
{{positions_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/schemas/stats/ledger/entry-api
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
stats_cross_body: body
stats_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_cross_schema}}
```
{{stats_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# And the same sweep the other way round, so the line each endpoint draws
# belongs to the policy rather than to whichever description happened to
# be asked for. Without this half, an endpoint that leaked the vault to the
# ledger credential would pass every assertion above

GET {{base}}/self/v1/api/metadata/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
metadata_mirror_body: body
metadata_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_mirror_schema}}
```
{{metadata_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependencies_mirror_body: body
dependencies_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_mirror_schema}}
```
{{dependencies_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependents_mirror_body: body
dependents_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_mirror_schema}}
```
{{dependents_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
health_mirror_body: body
health_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{health_mirror_schema}}
```
{{health_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/locations/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
locations_mirror_body: body
locations_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_mirror_schema}}
```
{{locations_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
positions_mirror_body: body
positions_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_mirror_schema}}
```
{{positions_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/schemas/stats/vault/secret-api
Authorization: Bearer ledger-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
stats_mirror_body: body
stats_mirror_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_mirror_schema}}
```
{{stats_mirror_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/list/ledger
Authorization: Bearer vault-secret-key
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
list_cross_body: body
list_cross_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Last-Modified" not exists
body == {{anonymous_denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{list_cross_schema}}
```
{{list_cross_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# What the admitted credential reads there, so the refusals above are the
# gate and not an endpoint that answers for nobody
GET {{base}}/self/v1/api/metadata/ledger/entry-api
Authorization: Bearer ledger-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/metadata/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
ledger_metadata_body: body
ledger_metadata_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "bytes": 300,
  "bytesBundled": 300,
  "identifier": "{{base}}/ledger/entry-api",
  "path": "/ledger/entry-api",
  "type": "openapi",
  "conformsTo": "https://spec.openapis.org/oas/v3.1",
  "dialect": "https://spec.openapis.org/oas/3.1/dialect/base",
  "baseDialect": "https://json-schema.org/draft/2020-12/schema",
  "title": "An API gated by a second policy",
  "health": 100,
  "metaschema": false,
  "examples": [],
  "conversions": {},
  "dependencies": 0,
  "alert": null,
  "priority": 50,
  "breadcrumb": [
    {
      "name": "ledger",
      "path": "/ledger/"
    },
    {
      "name": "entry-api",
      "path": "/ledger/entry-api"
    }
  ],
  "private": true
}

POST {{base}}/self/v1/api/schemas/evaluate{{ledger_metadata_schema}}
Authorization: Bearer ledger-secret-key
```
{{ledger_metadata_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# What a description reaches for is read by whoever reads the description,
# and a schema outside every policy is reachable from inside one. So the edge
# is served to the admitted credential and withheld from the other, even
# though what it points at is open to everybody
GET {{base}}/self/v1/api/dependencies/vault/secret-api
Authorization: Bearer vault-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/dependencies/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
vault_dependencies_body: body
vault_dependencies_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
[
  {
    "from": {
      "identifier": "{{base}}/vault/secret-api",
      "type": "openapi",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "location": "/components/schemas/Token/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{vault_dependencies_schema}}
Authorization: Bearer vault-secret-key
```
{{vault_dependencies_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The schema every caller may read names the description that points at it
# only to the callers who may read that description. The open schema is the
# one both policies can reach, so this is where a view built for the wrong
# audience would surface

GET {{base}}/self/v1/api/dependents/open/string
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=0, must-revalidate
Link: </self/v1/schemas/api/dependents/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
dependents_anonymous_body: body
dependents_anonymous_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
[
  {
    "from": {
      "identifier": "{{base}}/open/chain",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#",
      "location": "/properties/next/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/refs",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#"
    }
  },
  {
    "from": {
      "identifier": "{{base}}/open/refs",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#",
      "location": "/properties/string/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_anonymous_schema}}
```
{{dependents_anonymous_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/open/string
Authorization: Bearer vault-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/dependents/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
dependents_vault_body: body
dependents_vault_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
[
  {
    "from": {
      "identifier": "{{base}}/open/chain",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#",
      "location": "/properties/next/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/refs",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#"
    }
  },
  {
    "from": {
      "identifier": "{{base}}/open/refs",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#",
      "location": "/properties/string/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  },
  {
    "from": {
      "identifier": "{{base}}/vault/secret",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "location": "/properties/token/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  },
  {
    "from": {
      "identifier": "{{base}}/vault/secret-api",
      "type": "openapi",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "location": "/components/schemas/Token/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_vault_schema}}
Authorization: Bearer vault-secret-key
```
{{dependents_vault_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/open/string
Authorization: Bearer ledger-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/dependents/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
dependents_ledger_body: body
dependents_ledger_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
[
  {
    "from": {
      "identifier": "{{base}}/open/chain",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#",
      "location": "/properties/next/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/refs",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#"
    }
  },
  {
    "from": {
      "identifier": "{{base}}/open/refs",
      "type": "schema",
      "baseDialect": "http://json-schema.org/draft-04/schema#",
      "location": "/properties/string/$ref"
    },
    "to": {
      "identifier": "{{base}}/open/string",
      "type": "schema",
      "baseDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_ledger_schema}}
Authorization: Bearer ledger-secret-key
```
{{dependents_ledger_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The count in a listing is a disclosure of its own, so each view counts the
# descriptions it may read and no others. Both credentials count one, and
# they are not the same one

GET {{base}}/self/v1/api/list
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=0, must-revalidate
Link: </self/v1/schemas/api/list/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
list_anonymous_body: body
list_anonymous_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "health": 62,
  "resources": {
    "schema": 78,
    "openapi": 0
  },
  "entries": [
    {
      "name": "open",
      "type": "directory",
      "health": 23,
      "resources": {
        "schema": 5,
        "openapi": 0
      },
      "path": "/open/",
      "private": false
    },
    {
      "name": "self",
      "type": "directory",
      "health": 100,
      "resources": {
        "schema": 73,
        "openapi": 0
      },
      "path": "/self/",
      "title": "Self",
      "description": "The schemas that define the current version of this instance",
      "email": "hello@sourcemeta.com",
      "github": "sourcemeta/one",
      "website": "https://www.sourcemeta.com",
      "private": false
    }
  ],
  "private": false,
  "path": "/",
  "url": "{{base}}",
  "breadcrumb": []
}

POST {{base}}/self/v1/api/schemas/evaluate{{list_anonymous_schema}}
```
{{list_anonymous_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/list
Authorization: Bearer vault-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/list/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
list_vault_body: body
list_vault_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "health": 55,
  "resources": {
    "schema": 82,
    "openapi": 1
  },
  "entries": [
    {
      "name": "open",
      "type": "directory",
      "health": 23,
      "resources": {
        "schema": 5,
        "openapi": 0
      },
      "path": "/open/",
      "private": false
    },
    {
      "name": "self",
      "type": "directory",
      "health": 100,
      "resources": {
        "schema": 73,
        "openapi": 0
      },
      "path": "/self/",
      "title": "Self",
      "description": "The schemas that define the current version of this instance",
      "email": "hello@sourcemeta.com",
      "github": "sourcemeta/one",
      "website": "https://www.sourcemeta.com",
      "private": false
    },
    {
      "name": "vault",
      "type": "directory",
      "health": 42,
      "resources": {
        "schema": 4,
        "openapi": 1
      },
      "path": "/vault/",
      "private": true
    }
  ],
  "private": false,
  "path": "/",
  "url": "{{base}}",
  "breadcrumb": []
}

POST {{base}}/self/v1/api/schemas/evaluate{{list_vault_schema}}
Authorization: Bearer vault-secret-key
```
{{list_vault_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/list
Authorization: Bearer ledger-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/list/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
list_ledger_body: body
list_ledger_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "health": 58,
  "resources": {
    "schema": 79,
    "openapi": 1
  },
  "entries": [
    {
      "name": "ledger",
      "type": "directory",
      "health": 50,
      "resources": {
        "schema": 1,
        "openapi": 1
      },
      "path": "/ledger/",
      "title": "Ledger",
      "private": true
    },
    {
      "name": "open",
      "type": "directory",
      "health": 23,
      "resources": {
        "schema": 5,
        "openapi": 0
      },
      "path": "/open/",
      "private": false
    },
    {
      "name": "self",
      "type": "directory",
      "health": 100,
      "resources": {
        "schema": 73,
        "openapi": 0
      },
      "path": "/self/",
      "title": "Self",
      "description": "The schemas that define the current version of this instance",
      "email": "hello@sourcemeta.com",
      "github": "sourcemeta/one",
      "website": "https://www.sourcemeta.com",
      "private": false
    }
  ],
  "private": false,
  "path": "/",
  "url": "{{base}}",
  "breadcrumb": []
}

POST {{base}}/self/v1/api/schemas/evaluate{{list_ledger_schema}}
Authorization: Bearer ledger-secret-key
```
{{list_ledger_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Search is the other way a name escapes a policy, and it is indexed per view
# rather than filtered per answer. What each credential finds is asserted
# whole, so a title crossing between the two would show up as an extra row

GET {{base}}/self/v1/api/search?q=gated
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_anonymous_body: body
search_anonymous_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[]

POST {{base}}/self/v1/api/schemas/evaluate{{search_anonymous_schema}}
```
{{search_anonymous_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/search?q=gated
Authorization: Bearer vault-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_vault_body: body
search_vault_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[
  {
    "type": "openapi",
    "path": "/vault/secret-api",
    "identifier": "{{base}}/vault/secret-api",
    "title": "A gated API",
    "description": "",
    "priority": 50,
    "health": 100
  },
  {
    "type": "schema",
    "path": "/vault/secret",
    "identifier": "{{base}}/vault/secret",
    "title": "A gated object",
    "description": "",
    "priority": 50,
    "health": 67
  },
  {
    "type": "schema",
    "path": "/vault/inner/deeper/bottom",
    "identifier": "{{base}}/vault/inner/deeper/bottom",
    "title": "A gated schema two levels under the policy",
    "description": "",
    "priority": 50,
    "health": 0
  },
  {
    "type": "schema",
    "path": "/vault/inner/hidden",
    "identifier": "{{base}}/vault/inner/hidden",
    "title": "A gated schema one level under the policy",
    "description": "",
    "priority": 50,
    "health": 0
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{search_vault_schema}}
Authorization: Bearer vault-secret-key
```
{{search_vault_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/search?q=gated
Authorization: Bearer ledger-secret-key
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_ledger_body: body
search_ledger_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[
  {
    "type": "openapi",
    "path": "/ledger/entry-api",
    "identifier": "{{base}}/ledger/entry-api",
    "title": "An API gated by a second policy",
    "description": "",
    "priority": 50,
    "health": 100
  },
  {
    "type": "schema",
    "path": "/ledger/entry",
    "identifier": "{{base}}/ledger/entry",
    "title": "A schema gated by a second policy",
    "description": "",
    "priority": 50,
    "health": 0
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{search_ledger_schema}}
Authorization: Bearer ledger-secret-key
```
{{search_ledger_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true
