#!/bin/sh
# On another machine, for x86-64:
#   remote.sh <user@host> <remote-dir> <remote-corpus-dir> : what compare.sh does
#   remote.sh <user@host> <remote-dir> verify              : what verify.sh does
# Sends vanilla and the working tree to <remote-dir>/perf, builds and runs there
# with the machine's cc. The measurement fetches compare.txt into bin/<cpu>/
set -e
VANILLA=eb91887887564007363be8e098a1809bae3967b0
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
[ $# -eq 3 ] || { echo "usage: remote.sh <user@host> <remote-dir> <remote-corpus-dir>|verify"; exit 2; }
host=$1 dir=$2/perf corpus=$3
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
mkdir -p "$tmp/vanilla" "$tmp/new/tests/perf" "$tmp/new/java/org/brotli/dec"
git -C "$ROOT" archive "$VANILLA" c | tar -x -C "$tmp/vanilla"
cp -R "$ROOT/c" "$tmp/new/c"
cp "$ROOT"/tests/perf/*.* "$tmp/new/tests/perf/"
if [ "$corpus" = verify ]; then
  cp -R "$ROOT/tests/testdata" "$tmp/new/tests/testdata"
  cp "$ROOT/java/org/brotli/dec/Decode.java" "$tmp/new/java/org/brotli/dec/"
  run="VANILLA_DIR=\$PWD/vanilla nice -n 10 bash new/tests/perf/verify.sh"
else
  run="python3 new/tests/perf/compare.py vanilla/c new/c '$corpus' out"
fi
(cd "$tmp" && COPYFILE_DISABLE=1 tar -czf - vanilla new) |
  ssh -o ServerAliveInterval=30 "$host" "mkdir -p '$dir' && cd '$dir' && rm -rf vanilla new && tar -xzmf - 2> /dev/null && $run"
[ "$corpus" != verify ] || exit 0
platform=$(ssh "$host" "cat '$dir/out/folder.txt'")
mkdir -p "$ROOT/tests/perf/bin/$platform"
scp -q "$host:$dir/out/compare.txt" "$host:$dir/out/details.txt" "$ROOT/tests/perf/bin/$platform/"
echo "wrote bin/$platform/compare.txt"
