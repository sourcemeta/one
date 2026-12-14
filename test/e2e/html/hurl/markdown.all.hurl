GET {{base}}/test/doc/markdown
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "boolean(//div[contains(@class, 'text-secondary')]//strong[text()='bold'])" == true
xpath "boolean(//div[contains(@class, 'text-secondary')]//em[text()='italic'])" == true
xpath "boolean(//div[contains(@class, 'text-secondary')]//a[@href='https://example.com'][text()='link'])" == true

# Schema title does NOT render markdown (must stay plain text)
GET {{base}}/test/doc/markdown
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "string(//h2[contains(@class, 'fw-bold')])" == "A **bold** title that must stay plain"
xpath "boolean(//h2[contains(@class, 'fw-bold')]//strong)" == false

GET {{base}}/test/doc
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "boolean(//div[contains(@class, 'text-secondary')]//strong[text()='testing'])" == true
xpath "boolean(//div[contains(@class, 'text-secondary')]//a[@href='https://example.com'][text()='link'])" == true

GET {{base}}/test/doc
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "boolean(//td[contains(@class, 'small')]//strong[text()='bold'])" == true
xpath "boolean(//td[contains(@class, 'small')]//a[@href='https://example.com'])" == true

# File manager table title column does NOT render markdown
GET {{base}}/test/doc
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "boolean(//td//small[contains(text(), '**bold**')])" == true
xpath "boolean(//td//small//strong)" == false

GET {{base}}/test/markdown-alert/example
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "boolean(//div[contains(@class, 'alert')]//strong[text()='important'])" == true
xpath "boolean(//div[contains(@class, 'alert')]//a[@href='https://example.com'][text()='docs'])" == true

GET {{base}}/test/v2.0/schema
Accept: text/html
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: text/html; charset=utf-8
Referrer-Policy: strict-origin-when-cross-origin
Content-Security-Policy: frame-ancestors 'none'
X-Frame-Options: DENY
[Asserts]
header "Vary" == "Accept, Accept-Encoding"
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
xpath "count(//div[@data-sourcemeta-ui-tab-id='health']//div[contains(@class, 'mb-0')]//p)" > 0

# API returns raw markdown text for description, not HTML
GET {{base}}/self/v1/api/metadata/test/doc/markdown
Accept: application/json
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: application/json
[Asserts]
header "Vary" == "Accept-Encoding"
header "Referrer-Policy" not exists
header "Content-Security-Policy" not exists
header "X-Frame-Options" not exists
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
jsonpath "$.description" == "A string with **bold**, *italic*, and a [link](https://example.com)"
jsonpath "$.title" == "A **bold** title that must stay plain"
jsonpath "$.metaschema" == false

# API returns raw markdown text for an alert, not HTML
GET {{base}}/self/v1/api/metadata/test/markdown-alert/example
Accept: application/json
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: application/json
[Asserts]
header "Vary" == "Accept-Encoding"
header "Referrer-Policy" not exists
header "Content-Security-Policy" not exists
header "X-Frame-Options" not exists
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
jsonpath "$.bytes" == 231
jsonpath "$.bytesBundled" == 231
jsonpath "$.identifier" == "http://localhost:8000/test/markdown-alert/example"
jsonpath "$.path" == "/test/markdown-alert/example"
jsonpath "$.type" == "schema"
jsonpath "$.baseDialect" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.conformsTo" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.dialect" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.metaschema" == false
jsonpath "$.title" == "Markdown alert test"
jsonpath "$.description" == "A schema for testing markdown alerts"
jsonpath "$.examples" count == 0
jsonpath "$.health" == 0
jsonpath "$.dependencies" == 0
jsonpath "$.alert" == "This is **important**: check the [docs](https://example.com)"
jsonpath "$.priority" == 50
jsonpath "$.breadcrumb" count == 3
jsonpath "$.breadcrumb[0].name" == "test"
jsonpath "$.breadcrumb[0].path" == "/test/"
jsonpath "$.breadcrumb[1].name" == "markdown-alert"
jsonpath "$.breadcrumb[1].path" == "/test/markdown-alert/"
jsonpath "$.breadcrumb[2].name" == "example"
jsonpath "$.breadcrumb[2].path" == "/test/markdown-alert/example"
jsonpath "$.private" == false

# A listing carries the same alert, equally unrendered
GET {{base}}/self/v1/api/list/test/markdown-alert
Accept: application/json
HTTP 200
Cache-Control: public, max-age=0, must-revalidate
Content-Type: application/json
[Asserts]
header "Vary" == "Accept-Encoding"
header "Referrer-Policy" not exists
header "Content-Security-Policy" not exists
header "X-Frame-Options" not exists
header "Date" matches /^(Mon|Tue|Wed|Thu|Fri|Sat|Sun), (0[1-9]|[12][0-9]|3[01]) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} ([01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9] GMT$/
jsonpath "$.health" == 0
jsonpath "$.resources.schema" == 1
jsonpath "$.resources.openapi" == 0
jsonpath "$.entries" count == 1
jsonpath "$.entries[0].name" == "example"
jsonpath "$.entries[0].type" == "schema"
jsonpath "$.entries[0].path" == "/test/markdown-alert/example"
jsonpath "$.entries[0].identifier" == "http://localhost:8000/test/markdown-alert/example"
jsonpath "$.entries[0].bytes" == 231
jsonpath "$.entries[0].bytesBundled" == 231
jsonpath "$.entries[0].baseDialect" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.entries[0].conformsTo" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.entries[0].dialect" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.entries[0].health" == 0
jsonpath "$.entries[0].dependencies" == 0
jsonpath "$.entries[0].priority" == 50
jsonpath "$.entries[0].title" == "Markdown alert test"
jsonpath "$.entries[0].description" == "A schema for testing markdown alerts"
jsonpath "$.entries[0].alert" == "This is **important**: check the [docs](https://example.com)"
jsonpath "$.entries[0].private" == false
jsonpath "$.private" == false
jsonpath "$.path" == "/test/markdown-alert"
jsonpath "$.url" == "http://localhost:8000/test/markdown-alert"
jsonpath "$.breadcrumb" count == 2
jsonpath "$.breadcrumb[0].name" == "test"
jsonpath "$.breadcrumb[0].path" == "/test/"
jsonpath "$.breadcrumb[1].name" == "markdown-alert"
jsonpath "$.breadcrumb[1].path" == "/test/markdown-alert/"
