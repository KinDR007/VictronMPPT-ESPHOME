#!/bin/bash
# Build or preview the documentation site.
#   ./docs.sh serve   live preview on http://localhost:8000
#   ./docs.sh build   static site in site/
set -euo pipefail

cd "$(dirname "$0")"

VENV=.venv-docs
if [ ! -x "$VENV/bin/zensical" ]; then
  python3 -m venv "$VENV"
  "$VENV/bin/pip" install -q -r requirements-docs.txt
fi

"$VENV/bin/python" scripts/generate_entities_doc.py
"$VENV/bin/python" scripts/generate_hex_presets_doc.py

case "${1:-serve}" in
  serve) "$VENV/bin/zensical" serve "${@:2}" ;;
  build) "$VENV/bin/zensical" build --strict "${@:2}" ;;
  *) echo "usage: $0 [serve|build]" >&2; exit 2 ;;
esac
