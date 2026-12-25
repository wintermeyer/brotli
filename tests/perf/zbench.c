/* Throughput of zstd on files, as bench.c measures it for brotli: one thread,
   thread time, best run, contexts kept between runs.
     zbench <e|d> <level> <seconds> file...
   Prints "<mode> <level> 0 <file> <MB/s> <packed size> 0" per file. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(__APPLE__)
#include <pthread.h>
#endif

#include <zstd.h>

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

int main(int c, char** v) {
#if defined(__APPLE__)
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
  if (c < 5) {
    fprintf(stderr, "usage: zbench <e|d> <level> <seconds> file...\n");
    return 1;
  }
  int dec = v[1][0] == 'd', q = atoi(v[2]);
  double secs = atof(v[3]);
  ZSTD_CCtx* cctx = ZSTD_createCCtx();
  ZSTD_DCtx* dctx = ZSTD_createDCtx();
  if (!cctx || !dctx) return 1;
  for (int k = 4; k < c; k++) {
    FILE* f = fopen(v[k], "rb");
    if (!f) {
      perror(v[k]);
      return 1;
    }
    fseek(f, 0, SEEK_END);
    size_t n = (size_t)ftell(f);
    rewind(f);
    uint8_t* in = malloc(n + 1);
    if (fread(in, 1, n, f) != n) return 1;
    fclose(f);
    size_t cap = ZSTD_compressBound(n);
    uint8_t *out = malloc(cap), *back = malloc(n + 1);
    size_t on, bn;
    double best = 1e9, t0, t, d;
    /* Also fills the contexts, as the warm-up run of bench.c does. */
    on = ZSTD_compressCCtx(cctx, out, cap, in, n, q);
    if (ZSTD_isError(on)) return 2;
    bn = ZSTD_decompressDCtx(dctx, back, n, out, on);
    if (ZSTD_isError(bn)) return 3;
    int reps = n < 200000 ? (int)(400000 / (n + 1)) + 1 : 1;
    if (!dec && q > 15) reps = 1;
    t0 = now();
    do {
      t = now();
      for (int r = 0; r < reps; r++)
        if (dec) {
          bn = ZSTD_decompressDCtx(dctx, back, n, out, on);
          if (ZSTD_isError(bn)) return 3;
        } else {
          on = ZSTD_compressCCtx(cctx, out, cap, in, n, q);
          if (ZSTD_isError(on)) return 2;
        }
      d = (now() - t) / reps;
      if (d < best) best = d;
    } while (now() - t0 < secs);
    bn = ZSTD_decompressDCtx(dctx, back, n, out, on);
    if (bn != n || memcmp(in, back, n)) {
      puts("MISMATCH");
      return 4;
    }
    const char* b = strrchr(v[k], '/');
    printf("%s %d 0 %s %.2f %zu 0\n", v[1], q, b ? b + 1 : v[k],
           (double)n / best / 1e6, on);
    fflush(stdout);
    free(in);
    free(out);
    free(back);
  }
  ZSTD_freeCCtx(cctx);
  ZSTD_freeDCtx(dctx);
  return 0;
}
