# Sourced by other scripts. Everything generated goes to tests/perf/bin.
set -eu
export LC_ALL=C
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT=$HERE/bin/$(uname -s)-$(uname -m)
CC=${CC:-cc}
# Baseline: the last upstream commit without optimizations.
BASE=${BASE:-eb91887887564007363be8e098a1809bae3967b0}
mkdir -p "$OUT/corpus"

# build <name> <source root> <flags...>: builds bench-<name>, stress-<name>.
build() {
  local name=$1 src=$2 k=0 f pids=""
  shift 2
  rm -rf "$OUT/obj-$name"
  mkdir -p "$OUT/obj-$name"
  for f in "$src"/c/common/*.c "$src"/c/dec/*.c "$src"/c/enc/*.c; do
    "$CC" "$@" -I"$src/c/include" -I"$src/c" -c "$f" \
        -o "$OUT/obj-$name/$(basename "$(dirname "$f")")-$(basename "$f").o" &
    pids="$pids $!"
    k=$((k + 1))
    if [ $((k % 6)) = 0 ]; then
      for p in $pids; do wait "$p"; done
      pids=""
    fi
  done
  for p in $pids; do wait "$p"; done
  for f in bench stress; do
    "$CC" "$@" -I"$src/c/include" "$HERE/$f.c" "$OUT/obj-$name"/*.o -lm \
        -o "$OUT/$f-$name"
  done
}

fetch_base() {
  rm -rf "$OUT/src-base"
  mkdir -p "$OUT/src-base"
  git -C "$ROOT" archive "$BASE" c | tar -x -C "$OUT/src-base"
}

# Test data plus C sources and an executable of the baseline.
# REQUIRES: baseline is built
make_corpus() {
  local f
  for f in lcet10.txt plrabn12.txt mapsdatazrh compressed_repeated; do
    cp "$ROOT/tests/testdata/$f" "$OUT/corpus/$f"
  done
  head -c 3000000 "$ROOT/tests/testdata/bb.binast" > "$OUT/corpus/binast3m"
  cat "$OUT"/src-base/c/*/*.[ch] | head -c 2200000 > "$OUT/corpus/csource"
  cp "$OUT/bench-base" "$OUT/corpus/exe"
  cp "$ROOT/java/org/brotli/dec/Decode.java" "$OUT/corpus/Decode.java"
  rm -f "$OUT"/corpus/*.br
}
