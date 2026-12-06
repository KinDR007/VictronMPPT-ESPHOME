#!/usr/bin/env bash
# Build the documentation of one branch checkout into a directory of the Pages site.
#   scripts/build_docs_variant.sh <checkout> <output> <branch>
# main is published at the site root, any other branch below /<branch>/ with
# "(<branch>)" after the site name and edit links to that branch. It edits
# mkdocs.yml of the checkout: use a separate checkout, not your working copy.
set -euo pipefail

src=$(cd "$1" && pwd)
mkdir -p "$2"
out=$(cd "$2" && pwd)
branch=$3
cd "$src"

if [[ "$branch" != main ]]; then
  base=$(sed -n 's/^site_url: *//p' mkdocs.yml)
  sed -i.bak \
    -e "s|^site_url: .*|site_url: ${base%/}/${branch}/|" \
    -e "s|^site_name: \(.*\)|site_name: \1 (${branch})|" \
    -e "s|^edit_uri: edit/main/|edit_uri: edit/${branch}/|" \
    -e "s|^  docs_version: main|  docs_version: ${branch}|" \
    mkdocs.yml
  rm -f mkdocs.yml.bak
fi

# Generated pages; older branches may not have every generator
for gen in scripts/generate_entities_doc.py scripts/generate_hex_presets_doc.py; do
  [[ -f "$gen" ]] && python "$gen"
done

zensical build --strict
cp -R site/. "$out/"
