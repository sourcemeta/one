#!/bin/sh

set -o errexit
set -o nounset

TMP="$(mktemp -d)"
clean() { rm -rf "$TMP"; }
trap clean EXIT

cat << EOF > "$TMP/one.json"
{
  "url": "https://sourcemeta.com",
  "contents": {
    "example": {
      "path": "./schemas",
      "defaultDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
}
EOF

mkdir "$TMP/schemas"

cat << 'EOF' > "$TMP/secrets.json"
{ "password": "secret" }
EOF

ln -s "$TMP/secrets.json" "$TMP/schemas/config.json"

"$1" --skip-banner --deterministic "$TMP/one.json" "$TMP/output" \
  > "$TMP/output.txt" 2>&1 && CODE="$?" || CODE="$?"
test "$CODE" = "1" || exit 1

cat << EOF > "$TMP/expected.txt"
Writing output to: $(realpath "$TMP")/output
Using configuration: $(realpath "$TMP")/one.json
error: Collections cannot contain symlinks
  at path $(realpath "$TMP")/schemas/config.json

For security reasons, Sourcemeta One does not follow symlinks
EOF

diff "$TMP/output.txt" "$TMP/expected.txt"
test ! -e "$TMP/output/schemas/example/secrets"
