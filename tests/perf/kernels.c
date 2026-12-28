/* Checks SIMD kernels and their fast plain C versions against simple C
   references with random data (like "checkasm" in ffmpeg does), and measures
   them. Built with BROTLI_BUILD_NO_SIMD, it measures plain C.
   Rewritten functions are checked against those of the baseline. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "enc/block_splitter.c"
#include "enc/entropy_encode.h"
#include "enc/find_candidate.h"
#include "enc/hash.h"
#include "enc/nonzero_mask.h"
static uint64_t rs = 99;
static uint32_t R(void) {
  rs ^= rs << 13;
  rs ^= rs >> 7;
  rs ^= rs << 17;
  return (uint32_t)(rs >> 16);
}
/* From entropy_encode.c of the baseline, see verify.sh. */
void BaseBrotliCreateHuffmanTree(const uint32_t* data, const size_t length,
                                 const int tree_limit, HuffmanTree* tree,
                                 uint8_t* depth);
void BaseBrotliConvertBitDepthsToSymbols(const uint8_t* depth, size_t len,
                                         uint16_t* bits);
static double T(void) {
  struct timespec t;
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
  return t.tv_sec + 1e-9 * t.tv_nsec;
}
typedef uint8_t (*UpdateCostsFn)(size_t, const double*, double, double*,
                                 double*, uint8_t*);
static uint8_t CostsC(size_t n, const double* i, double b, double* m, double* c,
                      uint8_t* s) {
  return UpdateCostsC(n, i, b, m, c, s);
}
static uint8_t Costs(size_t n, const double* i, double b, double* m, double* c,
                     uint8_t* s) {
  return UpdateCosts(n, i, b, m, c, s);
}
#if defined(BROTLI_TZCNT64)
static uint8_t CostsUnrolled(size_t n, const double* i, double b, double* m,
                             double* c, uint8_t* s) {
  return UpdateCostsUnrolled(n, i, b, m, c, s);
}
#else
#define CostsUnrolled Costs
#endif
#if BROTLI_UPDATE_COSTS_AVX2
static BROTLI_TARGET_AVX2 uint8_t CostsAvx2(size_t n, const double* i, double b,
                                            double* m, double* c, uint8_t* s) {
  return UpdateCostsAvx2(n, i, b, m, c, s);
}
#endif
static UpdateCostsFn BestCosts(void) {
#if BROTLI_UPDATE_COSTS_AVX2
  if (BROTLI_HAS_AVX2()) return CostsAvx2;
#endif
  return Costs;
}
int main(void) {
  long n = 0;
  for (int t = 0; t < 300000; t++) {
    size_t h = 1 + R() % 100, s = (h + 7) & ~7u;
    double ic[104], a[104], b[104], ma = 1e99, mb;
    uint8_t sa[13], sb[13];
    UpdateCostsFn f = t % 3 == 0 ? Costs : t % 3 == 1 ? CostsUnrolled
                                                      : BestCosts();
    for (size_t i = 0; i < s; i++) {
      ic[i] = i < h ? (R() % 5 ? (R() % 4000) / 256.0 : (R() % 3)) : 1e99;
      a[i] = b[i] = i < h ? (R() % 3 ? (R() % 9000) / 321.0 : 3) : 1e99;
      if (a[i] < ma) ma = a[i];
    }
    mb = ma;
    double c = (R() % 8000) / 300.0 + .1;
    memset(sa, 0, 13);
    memset(sb, 0, 13);
    uint8_t x = CostsC(h, ic, c, &ma, a, sa), y = f(h, ic, c, &mb, b, sb);
    /* padding bits of signal are never read */
    if (h & 7) {
      uint8_t m = (1u << (h & 7)) - 1;
      sa[h >> 3] &= m;
      sb[h >> 3] &= m;
    }
    if (x != y || ma != mb || memcmp(a, b, h * 8) || memcmp(sa, sb, 13)) {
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
  for (int t = 0; t < 300000; t++) {
    enum { MAX = 704 };
    static HuffmanTree ta[2 * MAX + 1], tb[2 * MAX + 1];
    uint32_t histo[MAX];
    uint8_t da[MAX], db[MAX];
    uint16_t ba[MAX], bb[MAX];
    /* The limit of 7 is for the alphabet of code lengths only. */
    int limit = t % 3 == 0 ? 7 : 14 + (t & 1);
    size_t len = 1 + R() % (limit == 7 ? 18 : t % 5 ? 96 : MAX);
    int kind = R() % 5, any = 0;
    /* Counts stay as small as in real blocks: the sum fits 32 bits. */
    for (size_t i = 0; i < len; i++) {
      uint32_t c = R();
      switch (kind) {
        case 0:
          c %= 4;
          break; /* many equal counts */
        case 1:
          c = c % 4 ? 0 : 1 + R() % 1000;
          break; /* sparse */
        case 2:
          c = 1u << (c % 20);
          break; /* too deep trees */
        case 3:
          c %= 100000;
          break;
        default:
          c = c % 9 ? 1 : R() >> 12;
          break;
      }
      histo[i] = c;
      any |= c != 0;
    }
    if (!any) histo[R() % len] = 1 + R() % 9;
    memset(da, 0, MAX);
    memset(db, 0, MAX);
    memset(ba, 0, sizeof(ba));
    memset(bb, 0, sizeof(bb));
    BaseBrotliCreateHuffmanTree(histo, len, limit, ta, da);
    BrotliCreateHuffmanTree(histo, len, limit, tb, db);
    BaseBrotliConvertBitDepthsToSymbols(da, len, ba);
    BrotliConvertBitDepthsToSymbols(db, len, bb);
    if (memcmp(da, db, MAX) || memcmp(ba, bb, sizeof(ba))) {
      printf("Huffman FAIL len=%zu limit=%d kind=%d\n", len, limit, kind);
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
#if BROTLI_BYTES_IN_WORD
    if (ShortMatchMaskC(d + 64, mb) != r) {
      puts("SM C FAIL");
      return 1;
    }
#endif
    n++;
  }
#endif
#if BROTLI_TAG_SCAN
  for (int t = 0; t < 300000; t++) {
    uint8_t d[64], tag = (uint8_t)R();
    uint64_t r = 0;
    /* Neighbours of the tag and bytes with the highest bit are the hard ones. */
    for (int i = 0; i < 64; i++) {
      d[i] = R() % 3 ? (uint8_t)(tag + R() % 3 - 1) : (uint8_t)(tag ^ 0x80);
      if (d[i] == tag) r |= 1ull << i;
    }
    if (TagMask64(d, tag) != r) {
      puts("TAG FAIL");
      return 1;
    }
#if BROTLI_BYTES_IN_WORD
    if (TagMask64C(d, tag) != r) {
      puts("TAG C FAIL");
      return 1;
    }
#endif
    n++;
  }
#endif
  {
    double ic[104], a[104], m = 0;
    uint8_t s[13];
    uint32_t d[64];
    UpdateCostsFn best = BestCosts();
    volatile uint64_t k = 0;
    int N = 2000000;
    for (int i = 0; i < 104; i++) {
      ic[i] = R() % 9;
      a[i] = 0;
    }
    for (int i = 0; i < 64; i++) d[i] = R() % 2;
    double t0 = T();
    for (int i = 0; i < N; i++) k += CostsC(100, ic, 28.1, &m, a, s);
    double t1 = T();
    for (int i = 0; i < N; i++) k += best(100, ic, 28.1, &m, a, s);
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
        "UpdateCosts C %.1f ns SIMD %.1f ns; NonZeroMask C %.1f ns SIMD %.1f "
        "ns\n",
        (t1 - t0) / N * 1e9, (t2 - t1) / N * 1e9, (t3 - t2) / N * 1e9,
        (t4 - t3) / N * 1e9);
  }
  printf("kernels ok, %ld checks\n", n);
  return 0;
}
