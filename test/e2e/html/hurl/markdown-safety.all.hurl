GET {{base}}/test/doc/unsafe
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
xpath "count(//div[contains(@class, 'text-secondary')]//script)" == 0
xpath "count(//div[contains(@class, 'text-secondary')]//iframe)" == 0

GET {{base}}/test/unsafe-alert/example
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
xpath "count(//div[contains(@class, 'alert')]//script)" == 0
xpath "count(//div[contains(@class, 'alert')]//iframe)" == 0

GET {{base}}/self/v1/api/metadata/test/doc/unsafe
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
jsonpath "$.description" contains "<script>"
jsonpath "$.description" contains "<iframe"
jsonpath "$.metaschema" == false

GET {{base}}/self/v1/api/metadata/test/unsafe-alert/example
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
jsonpath "$.bytes" == 234
jsonpath "$.bytesBundled" == 234
jsonpath "$.identifier" == "http://localhost:8000/test/unsafe-alert/example"
jsonpath "$.path" == "/test/unsafe-alert/example"
jsonpath "$.type" == "schema"
jsonpath "$.baseDialect" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.conformsTo" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.dialect" == "http://json-schema.org/draft-07/schema#"
jsonpath "$.metaschema" == false
jsonpath "$.title" == "Unsafe alert test"
jsonpath "$.description" == "A schema for testing unsafe alert filtering"
jsonpath "$.examples" count == 0
jsonpath "$.health" == 0
jsonpath "$.dependencies" == 0
jsonpath "$.alert" == "Safe text <script>alert('xss')</script> end <iframe src='evil'></iframe>"
jsonpath "$.priority" == 50
jsonpath "$.breadcrumb" count == 3
jsonpath "$.breadcrumb[0].name" == "test"
jsonpath "$.breadcrumb[0].path" == "/test/"
jsonpath "$.breadcrumb[1].name" == "unsafe-alert"
jsonpath "$.breadcrumb[1].path" == "/test/unsafe-alert/"
jsonpath "$.breadcrumb[2].name" == "example"
jsonpath "$.breadcrumb[2].path" == "/test/unsafe-alert/example"
jsonpath "$.private" == false
