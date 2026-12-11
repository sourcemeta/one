# An interactive policy governs the private tree, and an OpenAPI description
# under it is a dead end to a caller without a session, in the same way a
# schema under it is. A description is the worst thing to leak by accident,
# since one document names every route and payload shape the service behind it
# accepts, and the pages here are compared to the byte for that reason.
#
# There is a description outside the policy too, served to anybody further
# down. So a registry that simply refused every description would fail there
# rather than pass here, and these refusals say something about the policy.
# Every JSON answer is asserted whole and round-tripped through the schema its
# own surface advertises.

# The browsable page of a gated description: that view's own missing page. It
# names no provider and offers no way in, because signing in is somewhere a
# caller goes rather than something a dead end hands them
GET {{base}}/private/secret-api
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
missing_etag: header "ETag"
[Asserts]
header "Location" not exists
header "Set-Cookie" not exists
header "WWW-Authenticate" not exists
xpath "string(//title)" == "Not Found"
xpath "string(//h2[@class='fw-bold'])" == "Oops! What you are looking for is not here"
xpath "string(//p[@class='lead'])" == "Are you sure the link you got is correct?"
xpath "count(//a[@data-sourcemeta-ui-login])" == 0
body not contains "gated API"
body not contains "secret-api"

# A description that was never there, under the same policy. The same bytes, so
# the page cannot be read as confirmation that the one above is real
GET {{base}}/private/ghost-api
Accept: text/html
HTTP 404
Cache-Control: no-store
Content-Type: text/html; charset=utf-8
[Asserts]
header "ETag" == {{missing_etag}}
body == {{missing_page}}

# And the same bytes again for a gated schema, so the kind of resource asked
# for is not disclosed either. One page answers for everything behind the
# policy, present or absent, description or schema
GET {{base}}/private/secret
Accept: text/html
HTTP 404
Cache-Control: no-store
Content-Type: text/html; charset=utf-8
[Asserts]
header "ETag" == {{missing_etag}}
body == {{missing_page}}

# The document itself, over the JSON surface, as an RFC 9457 problem document
GET {{base}}/private/secret-api.json
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
denial_body: body
denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
{
  "type": "urn:sourcemeta:one:not-found",
  "title": "Not Found",
  "status": 404,
  "detail": "There is nothing at this URL"
}

POST {{base}}/self/v1/api/schemas/evaluate{{denial_schema}}
```
{{denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Bundling it, which would carry the referenced schema inline as well
GET {{base}}/private/secret-api.json?bundle
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
bundle_denial_body: body
bundle_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{bundle_denial_schema}}
```
{{bundle_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# Every endpoint that reads a description without serving the document, each
# answered as a path that is not there and each answer asserted whole

GET {{base}}/self/v1/api/metadata/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
metadata_denial_body: body
metadata_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{metadata_denial_schema}}
```
{{metadata_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependencies/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependencies_denial_body: body
dependencies_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependencies_denial_schema}}
```
{{dependencies_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/dependents/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
dependents_denial_body: body
dependents_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{dependents_denial_schema}}
```
{{dependents_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/health/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
health_denial_body: body
health_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{health_denial_schema}}
```
{{health_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/locations/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
locations_denial_body: body
locations_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{locations_denial_schema}}
```
{{locations_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/positions/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
positions_denial_body: body
positions_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{positions_denial_schema}}
```
{{positions_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/schemas/stats/private/secret-api
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
stats_denial_body: body
stats_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{stats_denial_schema}}
```
{{stats_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

GET {{base}}/self/v1/api/list/private
HTTP 404
Cache-Control: no-store
Content-Type: application/problem+json
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
Link: </self/v1/schemas/api/error>; rel="describedby"
[Captures]
list_denial_body: body
list_denial_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
header "Location" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{list_denial_schema}}
```
{{list_denial_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# This catalog refuses to evaluate against a description, and that refusal
# says a description is there to be refused over. So it is withheld too, and
# what comes back is the answer for a path nobody ever wrote

POST {{base}}/self/v1/api/schemas/evaluate/private/secret-api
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
evaluate_refusal_body: body
evaluate_refusal_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{evaluate_refusal_schema}}
```
{{evaluate_refusal_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/trace/private/secret-api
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
trace_refusal_body: body
trace_refusal_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{trace_refusal_schema}}
```
{{trace_refusal_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

POST {{base}}/self/v1/api/schemas/rdf/private/secret-api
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
rdf_refusal_body: body
rdf_refusal_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
body == {{denial_body}}

POST {{base}}/self/v1/api/schemas/evaluate{{rdf_refusal_schema}}
```
{{rdf_refusal_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The gated tree is not listed, and the count of descriptions is the count of
# the ones this view may read rather than the count this catalog holds
GET {{base}}/self/v1/api/list
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=0, must-revalidate
Link: </self/v1/schemas/api/list/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
listing_body: body
listing_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" matches /^"[0-9a-f]{64}"$/
{
  "health": 75,
  "resources": {
    "schema": 74,
    "openapi": 1
  },
  "entries": [
    {
      "name": "public",
      "type": "directory",
      "health": 50,
      "resources": {
        "schema": 1,
        "openapi": 1
      },
      "path": "/public/",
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

POST {{base}}/self/v1/api/schemas/evaluate{{listing_schema}}
```
{{listing_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The title of a gated description is indexed only for the views that may read
# it, so searching cannot recover the name the listing withheld
GET {{base}}/self/v1/api/search?q=gated
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_gated_body: body
search_gated_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[]

POST {{base}}/self/v1/api/schemas/evaluate{{search_gated_schema}}
```
{{search_gated_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# The description outside the policy, served to a caller with no session at
# all. This is what makes every refusal above a statement about the policy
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
    "title": "An open API",
    "version": "1.0.0"
  },
  "paths": {
    "/labels": {
      "get": {
        "responses": {
          "200": {
            "description": "Every label this catalog publishes"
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

GET {{base}}/self/v1/api/search?q=open%20API
HTTP 200
Content-Type: application/json
Cache-Control: public, max-age=60
Vary: Accept-Encoding, Authorization, Cookie
Link: </self/v1/schemas/api/search/response>; rel="describedby"
Access-Control-Allow-Origin: *
Access-Control-Expose-Headers: Link, ETag
[Captures]
search_open_body: body
search_open_schema: header "Link" regex "<([^>]+)>"
[Asserts]
header "ETag" not exists
[
  {
    "type": "openapi",
    "path": "/public/catalog-api",
    "identifier": "{{base}}/public/catalog-api",
    "title": "An open API",
    "description": "",
    "priority": 50,
    "health": 100
  }
]

POST {{base}}/self/v1/api/schemas/evaluate{{search_open_schema}}
```
{{search_open_body}}
```
HTTP 200
Cache-Control: no-store
Link: </self/v1/schemas/api/schemas/evaluate/response>; rel="describedby"
[Asserts]
jsonpath "$.valid" == true

# And its page is browsable by anybody, so the dead end at the top of this file
# is the policy and not how this instance treats a description
GET {{base}}/public/catalog-api
Accept: text/html
HTTP 200
Content-Type: text/html; charset=utf-8
[Asserts]
header "ETag" != {{missing_etag}}
xpath "string(//title)" != "Not Found"
body contains "An open API"
