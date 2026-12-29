#!/bin/bash
# Checks that the working tree behaves exactly as the baseline does. Takes a few
# minutes, most of them for the sanitizer builds. Digests of all builds must be the same.
. "$(dirname "$0")/common.sh"
fetch_base
build base "$OUT/src-base" -O2
build new "$ROOT" -O2
# What targets without SIMD kernels get, with fast and with slow unaligned loads.
build plain "$ROOT" -O2 -DBROTLI_BUILD_NO_SIMD -DBROTLI_BUILD_NO_RBIT
build slow "$ROOT" -O2 -DBROTLI_BUILD_NO_SIMD -DBROTLI_BUILD_SLOW_UNALIGNED
build 32bit "$ROOT" -O2 -DBROTLI_BUILD_32_BIT
# What POWER and MIPS get: the bit reader keeps its input aligned.
build aligned "$ROOT" -O2 -DBROTLI_BUILD_NO_UNALIGNED_READ_FAST
build neutral "$ROOT" -O2 -DBROTLI_BUILD_NO_SIMD -DBROTLI_BUILD_ENDIAN_NEUTRAL
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
# shellcheck disable=SC2086
{
  build san "$ROOT" $SAN
  build sanplain "$ROOT" $SAN -DBROTLI_BUILD_NO_SIMD
  build sanslow "$ROOT" $SAN -DBROTLI_BUILD_NO_SIMD -DBROTLI_BUILD_SLOW_UNALIGNED
  build sanaligned "$ROOT" $SAN -DBROTLI_BUILD_NO_UNALIGNED_READ_FAST
}
make_corpus
cd "$OUT/corpus"

OBJ=$(ls "$OUT"/obj-new/*.o | grep -v enc-block_splitter.c.o)
# Functions of the baseline that were rewritten, under other names.
RENAME=""
for f in BrotliSetDepth BrotliCreateHuffmanTree BrotliOptimizeHuffmanCountsForRle \
    BrotliWriteHuffmanTree BrotliConvertBitDepthsToSymbols kBrotliShellGaps; do
  RENAME="$RENAME -D$f=Base$f"
done
# shellcheck disable=SC2086
"$CC" -O2 $RENAME -I"$OUT/src-base/c/include" -I"$OUT/src-base/c" \
    -c "$OUT/src-base/c/enc/entropy_encode.c" -o "$OUT/base-entropy_encode.o"
# shellcheck disable=SC2086
"$CC" -O2 -I"$ROOT/c/include" -I"$ROOT/c" "$HERE/kernels.c" $OBJ \
    "$OUT/base-entropy_encode.o" -lm -o "$OUT/kernels"
"$OUT/kernels"
OBJ=$(ls "$OUT"/obj-plain/*.o | grep -v enc-block_splitter.c.o)
# shellcheck disable=SC2086
"$CC" -O2 -DBROTLI_BUILD_NO_SIMD -I"$ROOT/c/include" -I"$ROOT/c" \
    "$HERE/kernels.c" $OBJ "$OUT/base-entropy_encode.o" -lm \
    -o "$OUT/kernels-plain"
"$OUT/kernels-plain"

FILES="lcet10.txt mapsdatazrh exe csource Decode.java"
rm -f "$OUT"/log-*
failed=0
# check <id> <builds> <stress arguments...>
check() {
  local id=$1 builds=$2 b pids="" ok=1
  shift 2
  for b in $builds; do
    "$OUT/stress-$b" "$@" > "$OUT/log-$id-$b" 2>&1 &
    pids="$pids $!"
  done
  for p in $pids; do wait "$p" || ok=0; done
  for b in $builds; do
    cmp -s "$OUT/log-$id-base" "$OUT/log-$id-$b" || ok=0
  done
  if [ $ok = 1 ]; then
    echo "ok    $id [$builds]: $(tail -1 "$OUT/log-$id-base")"
  else
    echo "FAIL  $id [$builds], see $OUT/log-$id-*"
    failed=1
  fi
}
FAST="base new plain slow aligned neutral"
ALL="$FAST 32bit san sanplain sanslow sanaligned"
check small "$ALL" small 1
check runs "$FAST 32bit" runs 1
check runs-short "$ALL" runs 6
# shellcheck disable=SC2086
{
  check files "$FAST" files 1 $FILES
  check files-short "$ALL" files 6 $FILES
  check dict "$ALL" dict 1 $FILES
  check fuzz1 "$FAST" fuzz 1 1 $FILES
  check fuzz2 "$ALL" fuzz 4 2 $FILES
  check tags "$FAST san" tags 2 lcet10.txt csource exe
}
exit $failed
