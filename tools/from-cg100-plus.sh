#!/bin/sh
# Bring this repository in step with CG100+, which eActivity is built from: copies what the build needs from a checkout of
# cg100-plus, at a commit (default: what is checked out there), and writes that commit into FROM.
#   tools/from-cg100-plus.sh ../cg100-plus [casio-latest]
# Change eActivity in cg100-plus and copy it here; what is changed only here is lost at the next copy.
set -e
[ -d "$1/cgos/src" ] || { echo "usage: $0 CHECKOUT_OF_CG100_PLUS [COMMIT]" >&2; exit 2; }
from=$(cd "$1" && pwd)
at=$(git -C "$from" rev-parse "${2:-HEAD}^{commit}")
cd "$(dirname "$0")/.."
WHAT="eactivity cgos/src cgos/giac cgos/mpy cgos/mpy129 cgos/notes cgos/tools cgos/parts-info.json lib tools build.sh docs/shots/casio/eact-insert.png docs/shots/casio/eact-list.png docs/shots/casio/eact-page.png docs/shots/casio/eact-picture.png docs/shots/casio/eact-text.png docs/g4e.md docs/NOTES.md docs/casio/eactivity.md docs/reports/REPORT-eactnotes.md"
keep=$(mktemp); cp tools/from-cg100-plus.sh "$keep"
for w in $WHAT; do rm -rf "$w"; done
git -C "$from" archive "$at" -- $WHAT | tar x
cp "$keep" tools/from-cg100-plus.sh; chmod +x tools/from-cg100-plus.sh; rm -f "$keep"
echo "cg100-plus $at" > FROM
echo "in step with $(cat FROM)"
