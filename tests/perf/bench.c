/* In-process benchmark: bench <e|d> <quality> <lgwin> <seconds> file...
   Prints best throughput per file (MB/s of uncompressed data, thread time),
   compressed size and hash of the compressed data. Every result is verified by
   a roundtrip. On macOS CYC=1 derives the time from CPU cycles (at 4.4 GHz),
   which is less noisy; use it for ratios only.
   Decoder input is cached next to the file, as <file>.q<quality>.br */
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
    double best = 1e9, t0 = now(), t, d;
    char cn[512];
    snprintf(cn, 512, "%s.q%d.br", v[k], q);
    if (dec) {
      FILE* g = fopen(cn, "rb");
      if (g) {
        on = fread(out, 1, cap, g);
        fclose(g);
      } else {
        if (!BrotliEncoderCompress(q, w, 0, n, in, &on, out)) return 2;
        g = fopen(cn, "wb");
        fwrite(out, 1, on, g);
        fclose(g);
      }
    }
    int reps = n < 200000 ? (int)(400000 / (n + 1)) + 1 : 1;
    if (!dec && q > 9) reps = 1;
    do {
      t = now();
      for (int r = 0; r < reps; r++)
        if (dec) {
          bn = n;
          if (BrotliDecoderDecompress(on, out, &bn, back) != 1) return 3;
        } else {
          on = cap;
          if (!BrotliEncoderCompress(q, w, 0, n, in, &on, out)) return 2;
        }
      d = (now() - t) / reps;
      if (d < best) best = d;
    } while (now() - t0 < secs);
    bn = n;
    if (BrotliDecoderDecompress(on, out, &bn, back) != 1 || bn != n ||
        memcmp(in, back, n)) {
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
  }
}
