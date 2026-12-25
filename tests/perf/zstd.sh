#!/bin/bash
# Benchmark against zstd: size and speed of the baseline, the working tree and
# zstd, each at several levels, for six files of compare.sh and for the page of
# web.sh. Takes about 6 minutes. The source of zstd is downloaded once and is
# not part of the repository. Run web.sh first, it downloads the page.
. "$(dirname "$0")/common.sh"
set -o pipefail
VERSION=1.6.0
URL=https://github.com/facebook/zstd/releases/download/v$VERSION/zstd-$VERSION.tar.gz
SHA256=2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8
ZSTD=$HERE/bin/zstd
TAR=$ZSTD/zstd-$VERSION.tar.gz
PAGE=$HERE/bin/web/nytimes.html
sha256() { if command -v sha256sum > /dev/null; then sha256sum; else shasum -a 256; fi; }

mkdir -p "$ZSTD"
if [ ! -f "$TAR" ]; then
  curl -fsSL -m 120 -o "$TAR.tmp" "$URL"
  mv "$TAR.tmp" "$TAR"
fi
if [ "$(sha256 < "$TAR" | cut -c1-64)" != "$SHA256" ]; then
  echo "$TAR: unexpected content"
  exit 1
fi
if [ ! -f "$PAGE" ]; then
  echo "$PAGE is missing, run web.sh first"
  exit 1
fi

rm -rf "$OUT/src-zstd" "$OUT/obj-zstd"
mkdir -p "$OUT/src-zstd" "$OUT/obj-zstd"
tar -xzf "$TAR" -C "$OUT/src-zstd" --strip-components 1 "zstd-$VERSION/lib"
LIB=$OUT/src-zstd/lib
SRC=$(ls "$LIB"/common/*.c "$LIB"/compress/*.c "$LIB"/decompress/*.c)
case $(uname -m) in x86_64 | amd64) SRC="$SRC $LIB/decompress/huf_decompress_amd64.S" ;; esac
pids=""
for f in $SRC; do
  "$CC" -O3 -DNDEBUG -c "$f" -o "$OUT/obj-zstd/$(basename "$f").o" &
  pids="$pids $!"
done
for p in $pids; do wait "$p"; done
"$CC" -O3 -DNDEBUG -I"$LIB" "$HERE/zbench.c" "$OUT"/obj-zstd/*.o -o "$OUT/zbench"

fetch_base
build base "$OUT/src-base" -O3 -DNDEBUG
build new "$ROOT" -O3 -DNDEBUG
make_corpus
cp "$PAGE" "$OUT/corpus/nytimes.html"
cd "$OUT/corpus"
# Without "exe": it differs between machines, and sizes should not.
FILES="lcet10.txt plrabn12.txt mapsdatazrh binast3m csource Decode.java
    nytimes.html"
BROTLI=${QB:-0 1 2 3 4 5 6 7 8 9 10 11}
LEVELS=${QZ:-1 2 3 4 5 6 7 9 11 13 15 17 19 22}
for _ in 1 2 3; do
  for m in e d; do
    for q in $BROTLI; do
      for b in base new; do
        # shellcheck disable=SC2086
        "$OUT/bench-$b" $m "$q" 22 "${T:-.05}" $FILES | sed "s/^/brotli-$b /"
      done
    done
    for q in $LEVELS; do
      # shellcheck disable=SC2086
      "$OUT/zbench" $m "$q" "${T:-.05}" $FILES | sed "s/^/zstd /"
    done
  done
done > "$OUT/zstd.raw"
# shellcheck disable=SC2086
wc -c $FILES | awk '$2 != "total" { print "size", $2, $1 }' > "$OUT/zstd.sizes"
rm -f "$OUT"/corpus/*.br "$OUT/corpus/nytimes.html"

# Per compressor and level: packed size in percent of the input, and MB/s of
# packing and unpacking. For "files" sizes are summed up, and speed is the
# geometric mean; "page" is the page alone.
cat "$OUT/zstd.sizes" "$OUT/zstd.raw" | awk -v version="$VERSION" '
  $1 == "size" { size[$2] = $3; next }
  { k = $1 " " $3; f = k " " $5
    if (!(k in seen)) { seen[k] = 1; order[++n] = k }
    if (!(f in known)) { known[f] = k; file[f] = $5 }
    if ($6 > speed[$2, f]) speed[$2, f] = $6
    packed[f] = $7 }
  END {
    printf "%-15s %5s %9s %9s %9s\n", "", "set", "packed", "pack", "unpack"
    for (i = 1; i <= n; i++) { k = order[i]; c = 0; e = 0; d = 0; p = 0; s = 0
      for (f in known) if (known[f] == k) {
        if (file[f] == "nytimes.html") {
          page = sprintf("%-15s %5s %8.2f%% %9.2f %9.2f", k, "page",
              100 * packed[f] / size[file[f]], speed["e", f], speed["d", f])
          continue }
        c++; e += log(speed["e", f]); d += log(speed["d", f])
        p += packed[f]; s += size[file[f]] }
      printf "%-15s %5s %8.2f%% %9.2f %9.2f\n", k, "files", 100 * p / s,
          exp(e / c), exp(d / c)
      print page }
    print "zstd " version "; size in percent of the input, MB/s" }' |
  tee "$OUT/zstd.txt"
