#!/bin/sh
# compare.sh <corpus-dir> : measures vanilla against the working tree on this
# machine and writes bin/<cpu>/compare.txt
set -e
VANILLA=eb91887887564007363be8e098a1809bae3967b0
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
[ -d "$1" ] || { echo "usage: compare.sh <corpus-dir>"; exit 2; }
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
git -C "$ROOT" archive "$VANILLA" c | tar -x -C "$tmp"
python3 "$ROOT/tests/perf/compare.py" "$tmp/c" "$ROOT/c" "$1"
