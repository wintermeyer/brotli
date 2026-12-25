/* In-process benchmark: bench <e|d> <quality> <lgwin> <seconds> file...
   Prints best throughput per file (MB/s of uncompressed data, thread time),
   compressed size and hash of the compressed data. Every result is verified by
   a roundtrip. On macOS CYC=1 derives the time from CPU cycles (at 4.4 GHz),
   which is less noisy; use it for ratios only.
   Decoder input is cached next to the file, as <file>.q<quality>.br

   Memory is reused between the runs, the way a server that keeps its buffers
   does it. With plain malloc the operating system hands out fresh memory again
   and again, and filling it with zeros takes up to half of the time. How often
   that happens depends on the allocator and on the order of the files, not on
   the library. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(__APPLE__)
#include <libproc.h>
#include <pthread.h>
#include <unistd.h>
#endif
#include <brotli/decode.h>
#include <brotli/encode.h>
static int use_cycles;
static double now(void) {
  struct timespec ts;
#if defined(__APPLE__)
  if (use_cycles) {
    struct rusage_info_v4 r;
    proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t*)&r);
    return r.ri_cycles / 4.4e9;
  }
#endif
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}
static uint64_t H(const uint8_t* p, size_t n) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
  return h;
}
/* Blocks are never returned to the system; a free one that fits is reused. */
#define POOL_SIZE 256
static struct {
  void* ptr;
  size_t size;
  int used;
} pool[POOL_SIZE];
static int pool_count;
static void* pool_alloc(void* opaque, size_t n) {
  int best = -1;
  (void)opaque;
  for (int i = 0; i < pool_count; i++) {
    if (!pool[i].used && pool[i].size >= n &&
        (best < 0 || pool[i].size < pool[best].size)) {
      best = i;
    }
  }
  if (best < 0) {
    if (pool_count == POOL_SIZE) return malloc(n);
    best = pool_count++;
    pool[best].ptr = malloc(n);
    pool[best].size = n;
  }
  pool[best].used = 1;
  return pool[best].ptr;
}
static void pool_free(void* opaque, void* p) {
  (void)opaque;
  if (!p) return;
  for (int i = 0; i < pool_count; i++) {
    if (pool[i].ptr == p) {
      pool[i].used = 0;
      return;
    }
  }
  free(p);
}
static void pool_reset(void) {
  for (int i = 0; i < pool_count; i++) free(pool[i].ptr);
  pool_count = 0;
}
/* Same as BrotliEncoderCompress, except for the allocator. */
static int compress(int q, int w, size_t n, const uint8_t* in, size_t* on,
                    uint8_t* out) {
  BrotliEncoderState* s = BrotliEncoderCreateInstance(pool_alloc, pool_free, 0);
  size_t available_in = n, available_out = *on, total_out = 0;
  int ok;
  if (!s) return 0;
  BrotliEncoderSetParameter(s, BROTLI_PARAM_QUALITY, (uint32_t)q);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_LGWIN, (uint32_t)w);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_MODE, BROTLI_MODE_GENERIC);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_SIZE_HINT, (uint32_t)n);
  ok = BrotliEncoderCompressStream(s, BROTLI_OPERATION_FINISH, &available_in,
                                   &in, &available_out, &out, &total_out) &&
       BrotliEncoderIsFinished(s);
  BrotliEncoderDestroyInstance(s);
  *on = total_out;
  return ok;
}
/* Same as BrotliDecoderDecompress, except for the allocator. */
static int decompress(size_t n, const uint8_t* in, size_t* on, uint8_t* out) {
  BrotliDecoderState* s = BrotliDecoderCreateInstance(pool_alloc, pool_free, 0);
  size_t available_in = n, available_out = *on, total_out = 0;
  int ok;
  if (!s) return 0;
  ok = BrotliDecoderDecompressStream(s, &available_in, &in, &available_out,
                                     &out, &total_out) ==
       BROTLI_DECODER_RESULT_SUCCESS;
  BrotliDecoderDestroyInstance(s);
  *on = total_out;
  return ok;
}
int main(int c, char** v) {
#if defined(__APPLE__)
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
  if (c < 6) {
    fprintf(stderr, "usage: bench <e|d> <quality> <lgwin> <seconds> file...\n");
    return 1;
  }
  use_cycles = getenv("CYC") != 0;
  int dec = v[1][0] == 'd', q = atoi(v[2]), w = atoi(v[3]);
  double secs = atof(v[4]);
  for (int k = 5; k < c; k++) {
    FILE* f = fopen(v[k], "rb");
    if (!f) {
      perror(v[k]);
      return 1;
    }
    fseek(f, 0, SEEK_END);
    size_t n = ftell(f);
    rewind(f);
    uint8_t* in = malloc(n + 1);
    if (fread(in, 1, n, f) != n) return 1;
    fclose(f);
    size_t cap = BrotliEncoderMaxCompressedSize(n) + 1024;
    uint8_t *out = malloc(cap), *back = malloc(n + 1);
    size_t on = cap, bn;
    double best = 1e9, t0, t, d;
    char cn[512];
    snprintf(cn, 512, "%s.q%d.br", v[k], q);
    if (dec) {
      FILE* g = fopen(cn, "rb");
      if (g) {
        on = fread(out, 1, cap, g);
        fclose(g);
      } else {
        if (!compress(q, w, n, in, &on, out)) return 2;
        g = fopen(cn, "wb");
        fwrite(out, 1, on, g);
        fclose(g);
      }
    }
    int reps = n < 200000 ? (int)(400000 / (n + 1)) + 1 : 1;
    if (!dec && q > 9) reps = 1;
    /* Fill the pool. Not for the slow qualities: they would take twice as long,
       and fresh memory costs them less than 1 %. */
    if (dec) {
      bn = n;
      if (!decompress(on, out, &bn, back)) return 3;
    } else if (q <= 9) {
      on = cap;
      if (!compress(q, w, n, in, &on, out)) return 2;
    }
    t0 = now();
    do {
      t = now();
      for (int r = 0; r < reps; r++)
        if (dec) {
          bn = n;
          if (!decompress(on, out, &bn, back)) return 3;
        } else {
          on = cap;
          if (!compress(q, w, n, in, &on, out)) return 2;
        }
      d = (now() - t) / reps;
      if (d < best) best = d;
    } while (now() - t0 < secs);
    bn = n;
    if (!decompress(on, out, &bn, back) || bn != n || memcmp(in, back, n)) {
      puts("MISMATCH");
      return 4;
    }
    const char* b = strrchr(v[k], '/');
    printf("%s %d %d %s %.2f %zu %016llx\n", v[1], q, w, b ? b + 1 : v[k],
           n / best / 1e6, on, (unsigned long long)H(out, on));
    fflush(stdout);
    free(in);
    free(out);
    free(back);
    pool_reset();
  }
}
