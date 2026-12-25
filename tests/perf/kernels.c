/* Checks SIMD kernels against C references with random data (like "checkasm"
   in ffmpeg does), and measures them. Without NEON C is compared to itself. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "enc/block_splitter.c"
#include "enc/hash.h"
#include "enc/nonzero_mask.h"
static uint64_t rs = 99;
static uint32_t R(void) {
  rs ^= rs << 13;
  rs ^= rs >> 7;
  rs ^= rs << 17;
  return (uint32_t)(rs >> 16);
}
static double T(void) {
  struct timespec t;
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
  return t.tv_sec + 1e-9 * t.tv_nsec;
}
int main(void) {
  long n = 0;
  for (int t = 0; t < 300000; t++) {
    size_t h = 1 + R() % 100, s = (h + 7) & ~7u;
    double ic[104], a[104], b[104];
    uint8_t sa[13], sb[13];
    for (size_t i = 0; i < s; i++) {
      ic[i] = i < h ? (R() % 5 ? (R() % 4000) / 256.0 : (R() % 3)) : 1e99;
      a[i] = b[i] = (i < h || 1) ? (R() % 3 ? (R() % 9000) / 321.0 : 0) : 0;
    }
    for (size_t i = h; i < s; i++) a[i] = b[i] = 0;
    double c = (R() % 8000) / 300.0 + .1;
    memset(sa, 0, 13);
    memset(sb, 0, 13);
    uint8_t x = UpdateCostsC(h, ic, c, a, sa), y = UpdateCosts(h, ic, c, b, sb);
    /* padding bits of signal are never read */
    if (h & 7) {
      uint8_t m = (1u << (h & 7)) - 1;
      sa[h >> 3] &= m;
      sb[h >> 3] &= m;
    }
    if (x != y || memcmp(a, b, h * 8) || memcmp(sa, sb, 13)) {
      printf("UpdateCosts FAIL h=%zu\n", h);
      return 1;
    }
    n++;
  }
  for (int t = 0; t < 300000; t++) {
    uint32_t d[64];
    for (int i = 0; i < 64; i++) d[i] = R() % 3 ? 0 : 1u << (R() & 31);
    if (NonZeroMask(d, 64) != NonZeroMaskC(d, 64)) {
      puts("NZ FAIL");
      return 1;
    }
    n++;
  }
#if BROTLI_SHORT_MATCH_MASK
  for (int t = 0; t < 300000; t++) {
    uint8_t d[96];
    for (int i = 0; i < 96; i++) d[i] = R() % 3;
    size_t mb = t & 1 ? 16 : 64;
    uint64_t r = 0;
    for (size_t k = 1; k < mb; k++)
      if (d[64 - k] == d[64] && d[65 - k] == d[65]) r |= 1ull << (64 - k);
    if (ShortMatchMask(d + 64, mb) != r) {
      puts("SM FAIL");
      return 1;
    }
    n++;
  }
#endif
  {
    double ic[104], a[104];
    uint8_t s[13];
    uint32_t d[64];
    volatile uint64_t k = 0;
    int N = 2000000;
    for (int i = 0; i < 104; i++) {
      ic[i] = R() % 9;
      a[i] = 0;
    }
    for (int i = 0; i < 64; i++) d[i] = R() % 2;
    double t0 = T();
    for (int i = 0; i < N; i++) k += UpdateCostsC(100, ic, 28.1, a, s);
    double t1 = T();
    for (int i = 0; i < N; i++) k += UpdateCosts(100, ic, 28.1, a, s);
    double t2 = T();
    for (int i = 0; i < N; i++) {
      d[i & 63] ^= 1;
      k += NonZeroMaskC(d, 64);
    }
    double t3 = T();
    for (int i = 0; i < N; i++) {
      d[i & 63] ^= 1;
      k += NonZeroMask(d, 64);
    }
    double t4 = T();
    printf(
        "UpdateCosts C %.1f ns NEON %.1f ns; NonZeroMask C %.1f ns NEON %.1f "
        "ns\n",
        (t1 - t0) / N * 1e9, (t2 - t1) / N * 1e9, (t3 - t2) / N * 1e9,
        (t4 - t3) / N * 1e9);
  }
  printf("kernels ok, %ld checks\n", n);
  return 0;
}
