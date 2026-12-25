#!/bin/bash
# Benchmark with a real web page: the home page of The New York Times, as
# captured by the Internet Archive. Also measures the beginning of the page, to
# show how the gain depends on the size. The page is not part of the repository.
. "$(dirname "$0")/common.sh"
set -o pipefail
URL=https://web.archive.org/web/20261125014202id_/https://www.nytimes.com/
SHA256=fe26b0e31b24d8f9125a0b214b1f44bcc107d0e2e0b03f04c5ed21f7209c0cff
WEB=$HERE/bin/web
PAGE=$WEB/nytimes.html
sha256() { if command -v sha256sum > /dev/null; then sha256sum; else shasum -a 256; fi; }

mkdir -p "$WEB"
if [ ! -f "$PAGE" ]; then
  curl -fsS -m 120 --compressed -o "$PAGE.tmp" "$URL"
  mv "$PAGE.tmp" "$PAGE"
fi
if [ "$(sha256 < "$PAGE" | cut -c1-64)" != "$SHA256" ]; then
  echo "$PAGE: unexpected content"
  exit 1
fi

fetch_base
build base "$OUT/src-base" -O3 -DNDEBUG
build new "$ROOT" -O3 -DNDEBUG
rm -rf "$OUT/web"
mkdir -p "$OUT/web"
cd "$OUT/web"
FILES=""
for size in 1024 4096 16384 65536 262144 1048576; do
  head -c $size "$PAGE" > $size
  FILES="$FILES $size"
done
cp "$PAGE" full
FILES="$FILES full"

for job in "e 1" "e 5" "e 6" "e 11" "d 11"; do
  for _ in 1 2 3 4 5; do
    for b in base new; do
      # shellcheck disable=SC2086
      "$OUT/bench-$b" $job 22 "${T:-.05}" $FILES | sed "s/^/$b /"
    done
  done
done > "$OUT/web.raw"
awk -v total="$(wc -c < "$PAGE")" '
  { f = $2 " q" $3 " " ($5 == "full" ? total : $5)
    if (!(f in seen)) { seen[f] = 1; order[++n] = f }
    if ($6 > speed[$1, f]) speed[$1, f] = $6
    packed[$1, f] = $7; hash[$1, f] = $7 " " $8 }
  END {
    printf "%-14s %9s %9s %8s %10s\n", "", "base", "new", "gain", "packed"
    for (i = 1; i <= n; i++) { f = order[i]
      if (hash["base", f] != hash["new", f]) diff++
      printf "%-14s %9.2f %9.2f %+7.1f%% %10d\n", f, speed["base", f],
          speed["new", f], (speed["new", f] / speed["base", f] - 1) * 100, packed["new", f] }
    printf "MB/s; differing outputs: %d\n", diff
    exit diff > 0 }' "$OUT/web.raw" | tee "$OUT/web.txt"
