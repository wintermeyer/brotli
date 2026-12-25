/* Copyright 2026 Google Inc. All Rights Reserved.

   Distributed under MIT license.
   See file LICENSE for detail or copy at https://opensource.org/licenses/MIT
*/

/* Function to skip hopeless candidates in hash buckets. */

#ifndef BROTLI_ENC_FIND_CANDIDATE_H_
#define BROTLI_ENC_FIND_CANDIDATE_H_

#include "common/platform.h"

#if defined(__cplusplus) || defined(c_plusplus)
extern "C" {
#endif

/* Longest match for which it is OK to look past the edge of the ring-buffer:
   the beginning of the data is mirrored there for at least 1 << 16 bytes. */
#define BROTLI_MAX_LEN_FOR_CANDIDATE_SCAN (1u << 15)

/* Walks |bucket| down from |it| until 4 bytes at |tail| + (item & |mask|) are
   equal to |tail4|. Items are positions; newer ones have greater index.

   Returns index + 1 of the item found, or |down| if there are no more items
   that are not older than |min_pos|.

   It is deliberately scalar: matches are frequent among the first items, and
   testing several items per branch (NEON / ccmp) turned out to be slower. */
static BROTLI_INLINE size_t FindNextCandidate(
    const uint32_t* BROTLI_RESTRICT bucket, size_t it, size_t down,
    size_t block_mask, const uint8_t* BROTLI_RESTRICT tail, uint32_t tail4,
    uint32_t mask, uint32_t min_pos) {
  /* Unrolled: age and edge are tested once per 4 items; pays off only when
     buckets are big. */
  while (block_mask >= 127 && it >= down + 4) {
    const size_t top = (it - 1) & block_mask;
    const uint32_t* BROTLI_RESTRICT item = bucket + top;
    if (BROTLI_PREDICT_FALSE(top < 3)) break;
    if (BROTLI_PREDICT_FALSE(item[-3] < min_pos)) break;
    if (BrotliUnalignedRead32(tail + (item[0] & mask)) == tail4) return it;
    if (BrotliUnalignedRead32(tail + (item[-1] & mask)) == tail4) return it - 1;
    if (BrotliUnalignedRead32(tail + (item[-2] & mask)) == tail4) return it - 2;
    if (BrotliUnalignedRead32(tail + (item[-3] & mask)) == tail4) return it - 3;
    it -= 4;
  }
  for (; it > down; --it) {
    const uint32_t pos = bucket[(it - 1) & block_mask];
    if (BROTLI_PREDICT_FALSE(pos < min_pos)) return down;
    if (BrotliUnalignedRead32(tail + (pos & mask)) == tail4) return it;
  }
  return down;
}

#if defined(__cplusplus) || defined(c_plusplus)
}  /* extern "C" */
#endif

#endif  /* BROTLI_ENC_FIND_CANDIDATE_H_ */
