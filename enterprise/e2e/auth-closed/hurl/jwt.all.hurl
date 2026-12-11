# A token opens the closed registry just as the root key does
POST https://keycloak:8443/realms/main/protocol/openid-connect/token
[FormParams]
grant_type: client_credentials
client_id: ci-service
client_secret: ci-service-secret
HTTP 200
Cache-Control: no-store
[Captures]
access_token: jsonpath "$.access_token"
[Asserts]
header "Content-Type" startsWith "application/json"
jsonpath "$.token_type" == "Bearer"
jsonpath "$.access_token" matches /^[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+$/

# A schema that denies anonymously is served with a token, marked private
GET {{base}}/catalog/example.json
Authorization: Bearer {{access_token}}
HTTP 200
Content-Type: application/schema+json
Cache-Control: private, max-age=0, must-revalidate
Link: <https://json-schema.org/draft/2020-12/schema>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Vary: User-Agent, Accept-Encoding
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "{{base}}/catalog/example",
  "type": "string"
}

# The listing enumerates with a token, marked private like everything here
GET {{base}}/self/v1/api/list/catalog
Authorization: Bearer {{access_token}}
HTTP 200
Content-Type: application/json
Cache-Control: private, max-age=0, must-revalidate
Link: </self/v1/schemas/api/list/response>; rel="describedby"
[Captures]
listing_body: body
listing_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "health": 42,
  "resources": {
    "schema": 3,
    "openapi": 1
  },
  "entries": [
    {
      "name": "nested",
      "type": "directory",
      "health": 0,
      "resources": {
        "schema": 1,
        "openapi": 0
      },
      "path": "/catalog/nested/",
      "private": true
    },
    {
      "name": "classified",
      "type": "schema",
      "path": "/catalog/classified",
      "identifier": "{{base}}/catalog/classified",
      "bytes": 386,
      "bytesBundled": 386,
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "conformsTo": "https://json-schema.org/draft/2020-12/schema",
      "dialect": "https://json-schema.org/draft/2020-12/schema",
      "health": 67,
      "dependencies": 0,
      "priority": 50,
      "title": "Classified Acquisition Schema",
      "description": "Internal-only structure describing a pending acquisition",
      "alert": null,
      "private": true
    },
    {
      "name": "example",
      "type": "schema",
      "path": "/catalog/example",
      "identifier": "{{base}}/catalog/example",
      "bytes": 133,
      "bytesBundled": 133,
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "conformsTo": "https://json-schema.org/draft/2020-12/schema",
      "dialect": "https://json-schema.org/draft/2020-12/schema",
      "health": 0,
      "dependencies": 0,
      "priority": 50,
      "alert": null,
      "private": true
    },
    {
      "name": "private-api",
      "type": "openapi",
      "path": "/catalog/private-api",
      "identifier": "{{base}}/catalog/private-api",
      "bytes": 576,
      "bytesBundled": 782,
      "baseDialect": "https://json-schema.org/draft/2020-12/schema",
      "dialect": "https://spec.openapis.org/oas/3.1/dialect/base",
      "health": 100,
      "dependencies": 1,
      "priority": 50,
      "conformsTo": "https://spec.openapis.org/oas/v3.1",
      "title": "A locked API",
      "alert": null,
      "private": true
    }
  ],
  "private": true,
  "path": "/catalog",
  "url": "{{base}}/catalog",
  "breadcrumb": [
    {
      "name": "catalog",
      "path": "/catalog/"
    }
  ]
}

POST {{base}}/self/v1/api/schemas/evaluate{{listing_schema}}
Authorization: Bearer {{access_token}}
```
{{listing_body}}
```
HTTP 200
[Asserts]
jsonpath "$.valid" == true

# A token minted for a different audience opens nothing
POST https://keycloak:8443/realms/main/protocol/openid-connect/token
[FormParams]
grant_type: client_credentials
client_id: ci-wrong
client_secret: ci-wrong-secret
HTTP 200
[Captures]
wrong_audience_token: jsonpath "$.access_token"

GET {{base}}/catalog/example.json
Authorization: Bearer {{wrong_audience_token}}
HTTP 404
Content-Type: application/problem+json
Cache-Control: no-store
Link: </self/v1/schemas/api/error>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
wrong_audience_denied: body
[Asserts]
header "ETag" not exists
header "WWW-Authenticate" not exists
{
  "type": "urn:sourcemeta:one:not-found",
  "title": "Not Found",
  "status": 404,
  "detail": "There is nothing at this URL"
}

POST {{base}}/self/v1/api/schemas/evaluate/self/v1/schemas/api/error
Authorization: Bearer {{access_token}}
```
{{wrong_audience_denied}}
```
HTTP 200
[Asserts]
jsonpath "$.valid" == true

# A tampered token fails signature verification
GET {{base}}/catalog/example.json
Authorization: Bearer {{access_token}}tampered
HTTP 404
Content-Type: application/problem+json
Cache-Control: no-store
Link: </self/v1/schemas/api/error>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
tampered_denied: body
[Asserts]
header "ETag" not exists
header "WWW-Authenticate" not exists
{
  "type": "urn:sourcemeta:one:not-found",
  "title": "Not Found",
  "status": 404,
  "detail": "There is nothing at this URL"
}

POST {{base}}/self/v1/api/schemas/evaluate/self/v1/schemas/api/error
Authorization: Bearer {{access_token}}
```
{{tampered_denied}}
```
HTTP 200
[Asserts]
jsonpath "$.valid" == true
