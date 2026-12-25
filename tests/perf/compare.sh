#!/bin/bash
# Benchmark: baseline against the working tree. Takes about 4 minutes.
#   M="e d"  modes          QE / QD  qualities for encoder / decoder
#   T=.06    seconds per measurement (at least one pass)
# compressed_repeated is artificial and gains up to 5 times as much as usual files.
# It is measured to compare outputs, but does not count for averages.
. "$(dirname "$0")/common.sh"
set -o pipefail
fetch_base
build base "$OUT/src-base" -O3 -DNDEBUG
build new "$ROOT" -O3 -DNDEBUG
make_corpus
cd "$OUT/corpus"
FILES="lcet10.txt plrabn12.txt mapsdatazrh binast3m csource exe
    compressed_repeated Decode.java"
for m in ${M:-e d}; do
  if [ "$m" = e ]; then Q=${QE:-0 1 2 3 4 5 6 7 8 9 10 11}; else Q=${QD:-1 5 9 11}; fi
  for q in $Q; do
    for b in base new base new base new base new base new base new; do
      # shellcheck disable=SC2086
      "$OUT/bench-$b" "$m" "$q" 22 "${T:-.06}" $FILES | sed "s/^/$b /"
    done
  done
done | tee "$OUT/compare.raw" | awk '
  { k = $2 " q" $3; f = k " " $5
    if (!(k in seen)) { seen[k] = 1; order[++n] = k }
    if (!(f in known)) { known[f] = k }
    if ($6 > speed[$1, f]) speed[$1, f] = $6
    hash[$1, f] = $7 " " $8 }
  END {
    for (f in known) {
      if (hash["base", f] != hash["new", f]) { diff++; print "OUTPUT DIFFERS: " f }
      if (f ~ / compressed_repeated$/) continue
      k = known[f]; r = speed["new", f] / speed["base", f]; c[k]++
      a[k] += log(speed["base", f]); b[k] += log(speed["new", f])
      if (!(k in lo) || r < lo[k]) lo[k] = r
      if (!(k in hi) || r > hi[k]) hi[k] = r
    }
    printf "%-6s %9s %9s %8s   %s\n", "", "base", "new", "gain", "range over files"
    for (i = 1; i <= n; i++) { k = order[i]
      printf "%-6s %9.2f %9.2f %+7.1f%%   %+.1f%% .. %+.1f%%\n", k,
          exp(a[k] / c[k]), exp(b[k] / c[k]), (exp((b[k] - a[k]) / c[k]) - 1) * 100,
          (lo[k] - 1) * 100, (hi[k] - 1) * 100 }
    printf "geometric mean, MB/s; differing outputs: %d\n", diff
    exit diff > 0 }' | tee "$OUT/compare.txt"
