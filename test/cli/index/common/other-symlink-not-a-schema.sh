#!/bin/sh

# A symlink the collection would never read is no risk, so it is left alone
# rather than refused, and so is one under an ignored path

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
      "ignore": [ "./schemas/vendor" ],
      "defaultDialect": "https://json-schema.org/draft/2020-12/schema"
    }
  }
}
EOF

mkdir "$TMP/schemas" "$TMP/elsewhere"

cat << 'EOF' > "$TMP/schemas/test.json"
{ "type": "string" }
EOF

cat << 'EOF' > "$TMP/elsewhere/other.json"
{ "type": "integer" }
EOF

echo "Hello" > "$TMP/elsewhere/README.md"
ln -s "$TMP/elsewhere/README.md" "$TMP/schemas/README.md"
ln -s "$TMP/elsewhere" "$TMP/schemas/vendor"

"$1" --skip-banner --deterministic "$TMP/one.json" "$TMP/output" \
  > /dev/null 2>&1

test -d "$TMP/output/schemas/example/test/%"
test ! -e "$TMP/output/schemas/example/vendor"
