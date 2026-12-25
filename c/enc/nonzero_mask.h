/* Copyright 2025 Google Inc. All Rights Reserved.

   Distributed under MIT license.
   See file LICENSE for detail or copy at https://opensource.org/licenses/MIT
*/

/* Function to locate non-zero items of a histogram. */

#ifndef BROTLI_ENC_NONZERO_MASK_H_
#define BROTLI_ENC_NONZERO_MASK_H_

#include "common/platform.h"

#if defined(BROTLI_TARGET_NEON) && defined(BROTLI_TARGET_ARMV8_64) && \
    BROTLI_LITTLE_ENDIAN
#include <arm_neon.h>
#define BROTLI_NONZERO_MASK_NEON 1
#else
#define BROTLI_NONZERO_MASK_NEON 0
#endif

#if defined(__cplusplus) || defined(c_plusplus)
extern "C" {
#endif

/* Bit I of result is set, if data[I] is not zero. REQUIRES: size <= 64 */
static BROTLI_INLINE uint64_t NonZeroMaskC(const uint32_t* data, size_t size) {
  uint64_t result = 0;
  size_t i;
  for (i = 0; i < size; ++i) {
    result |= (uint64_t)(data[i] != 0) << i;
  }
  return result;
}

#if BROTLI_NONZERO_MASK_NEON
static BROTLI_INLINE uint8x16_t NonZeroMask16Neon(
    const uint32_t* data, uint8x16_t bit) {
  const uint32x4x4_t x = vld1q_u32_x4(data);
  const uint8x16_t is_zero = vuzp1q_u8(
      vreinterpretq_u8_u16(vuzp1q_u16(
          vreinterpretq_u16_u32(vceqzq_u32(x.val[0])),
          vreinterpretq_u16_u32(vceqzq_u32(x.val[1])))),
      vreinterpretq_u8_u16(vuzp1q_u16(
          vreinterpretq_u16_u32(vceqzq_u32(x.val[2])),
          vreinterpretq_u16_u32(vceqzq_u32(x.val[3])))));
  return vbicq_u8(bit, is_zero);
}

static BROTLI_INLINE uint64_t NonZeroMask(const uint32_t* data, size_t size) {
  static const uint8_t kBit[16] = {
      1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128};
  if (size == 64) {
    const uint8x16_t bit = vld1q_u8(kBit);
    uint8x16_t m = vpaddq_u8(
        vpaddq_u8(NonZeroMask16Neon(data, bit),
                  NonZeroMask16Neon(data + 16, bit)),
        vpaddq_u8(NonZeroMask16Neon(data + 32, bit),
                  NonZeroMask16Neon(data + 48, bit)));
    m = vpaddq_u8(m, m);
    return vgetq_lane_u64(vreinterpretq_u64_u8(m), 0);
  }
  return NonZeroMaskC(data, size);
}
#else
#define NonZeroMask NonZeroMaskC
#endif

#if defined(__cplusplus) || defined(c_plusplus)
}  /* extern "C" */
#endif

#endif  /* BROTLI_ENC_NONZERO_MASK_H_ */
