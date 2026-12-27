/* bench <libA> <libB> <c|d> <level> <packed-dir> <file>...

   Times two builds of libbrotli (encoder and decoder in one shared library)
   against each other, in one process, on whole files. Prints MB/s of A and B
   per file and in total, and whether both produce the same bytes. A and B take
   turns, and the fastest turn of each counts, so a disturbance hits neither one
   alone. Window size is the default of the library, 22 bits.

   Packed files are kept in <packed-dir>: unpacking takes them from there.

   Memory is reused between the runs, the way a server that keeps its buffers
   does it. With plain malloc the operating system hands out fresh memory again
   and again, and filling it with zeros takes up to half of the time on Linux,
   the same for both builds. */
#define _GNU_SOURCE
#include <brotli/decode.h>
#include <brotli/encode.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MIN_TURNS 3
#define MIN_SECONDS 0.03 /* per build and file */
#define LONG_SECONDS 2.0 /* a file that took this long is timed twice only */

/* Blocks are never returned to the system; a free one that fits is reused. */
#define POOL_SIZE 256
typedef struct {
  struct {
    void* ptr;
    size_t size;
    int used;
  } blocks[POOL_SIZE];
  int count;
} Pool;

typedef struct {
  Pool pool;
  BrotliEncoderState* (*create_encoder)(brotli_alloc_func, brotli_free_func,
                                        void*);
  BROTLI_BOOL (*set_parameter)(BrotliEncoderState*, BrotliEncoderParameter,
                               uint32_t);
  BROTLI_BOOL (*compress)(BrotliEncoderState*, BrotliEncoderOperation, size_t*,
                          const uint8_t**, size_t*, uint8_t**, size_t*);
  void (*destroy_encoder)(BrotliEncoderState*);
  BrotliDecoderState* (*create_decoder)(brotli_alloc_func, brotli_free_func,
                                        void*);
  BrotliDecoderResult (*decompress)(BrotliDecoderState*, size_t*,
                                    const uint8_t**, size_t*, uint8_t**,
                                    size_t*);
  void (*destroy_decoder)(BrotliDecoderState*);
} Lib;

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void* pool_alloc(void* opaque, size_t size) {
  Pool* pool = (Pool*)opaque;
  int best = -1, i;
  for (i = 0; i < pool->count; i++) {
    if (!pool->blocks[i].used && pool->blocks[i].size >= size &&
        (best < 0 || pool->blocks[i].size < pool->blocks[best].size)) {
      best = i;
    }
  }
  if (best < 0) {
    if (pool->count == POOL_SIZE) return malloc(size);
    best = pool->count++;
    pool->blocks[best].ptr = malloc(size);
    pool->blocks[best].size = size;
  }
  pool->blocks[best].used = 1;
  return pool->blocks[best].ptr;
}

static void pool_free(void* opaque, void* ptr) {
  Pool* pool = (Pool*)opaque;
  int i;
  if (!ptr) return;
  for (i = 0; i < pool->count; i++) {
    if (pool->blocks[i].ptr == ptr) {
      pool->blocks[i].used = 0;
      return;
    }
  }
  free(ptr);
}

static void pool_reset(Pool* pool) {
  int i;
  for (i = 0; i < pool->count; i++) free(pool->blocks[i].ptr);
  pool->count = 0;
}

static void load(Lib* lib, const char* path) {
  void* const handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    fprintf(stderr, "%s\n", dlerror());
    exit(2);
  }
  memset(lib, 0, sizeof(*lib));
#define LOAD(FIELD, NAME)                         \
  *(void**)&lib->FIELD = dlsym(handle, NAME);     \
  if (!lib->FIELD) {                              \
    fprintf(stderr, "%s: no %s\n", path, NAME);   \
    exit(2);                                      \
  }
  LOAD(create_encoder, "BrotliEncoderCreateInstance");
  LOAD(set_parameter, "BrotliEncoderSetParameter");
  LOAD(compress, "BrotliEncoderCompressStream");
  LOAD(destroy_encoder, "BrotliEncoderDestroyInstance");
  LOAD(create_decoder, "BrotliDecoderCreateInstance");
  LOAD(decompress, "BrotliDecoderDecompressStream");
  LOAD(destroy_decoder, "BrotliDecoderDestroyInstance");
#undef LOAD
}

/* Same as BrotliEncoderCompress, except for the allocator. */
static size_t pack(Lib* lib, int level, const uint8_t* in, size_t size,
                   uint8_t* out, size_t capacity) {
  BrotliEncoderState* s =
      lib->create_encoder(pool_alloc, pool_free, &lib->pool);
  size_t available_in = size, available_out = capacity, total = 0;
  BROTLI_BOOL ok;
  lib->set_parameter(s, BROTLI_PARAM_QUALITY, (uint32_t)level);
  lib->set_parameter(s, BROTLI_PARAM_LGWIN, BROTLI_DEFAULT_WINDOW);
  lib->set_parameter(s, BROTLI_PARAM_SIZE_HINT, (uint32_t)size);
  ok = lib->compress(s, BROTLI_OPERATION_FINISH, &available_in, &in,
                     &available_out, &out, &total);
  lib->destroy_encoder(s);
  return ok ? total : 0;
}

/* Same as BrotliDecoderDecompress, except for the allocator. */
static size_t unpack(Lib* lib, const uint8_t* in, size_t size, uint8_t* out,
                     size_t capacity) {
  BrotliDecoderState* s =
      lib->create_decoder(pool_alloc, pool_free, &lib->pool);
  size_t available_in = size, available_out = capacity, total = 0;
  BrotliDecoderResult result = lib->decompress(s, &available_in, &in,
                                               &available_out, &out, &total);
  lib->destroy_decoder(s);
  return result == BROTLI_DECODER_RESULT_SUCCESS ? total : 0;
}

static uint8_t* read_file(const char* path, size_t* size) {
  FILE* const file = fopen(path, "rb");
  uint8_t* data;
  if (!file || fseek(file, 0, SEEK_END) != 0) {
    fprintf(stderr, "cannot read %s\n", path);
    exit(2);
  }
  *size = (size_t)ftell(file);
  rewind(file);
  data = (uint8_t*)malloc(*size + 1);
  if (*size == 0 || fread(data, 1, *size, file) != *size) {
    fprintf(stderr, "cannot read %s\n", path);
    exit(2);
  }
  fclose(file);
  return data;
}

int main(int argc, char** argv) {
  static Lib lib[2];
  int decode, level, f, differing = 0;
  size_t total_bytes = 0;
  double total[2] = {0, 0};

  if (argc < 7) {
    fprintf(stderr,
            "usage: bench <libA> <libB> <c|d> <level> <packed-dir> <file>...\n");
    return 2;
  }
  load(&lib[0], argv[1]);
  load(&lib[1], argv[2]);
  decode = (argv[3][0] == 'd');
  level = atoi(argv[4]);

  for (f = 6; f < argc; f++) {
    const char* name = strrchr(argv[f], '/');
    char packed_name[4096];
    size_t size, capacity, packed_size[2] = {0, 0};
    uint8_t* const in = read_file(argv[f], &size);
    uint8_t* packed[2];
    uint8_t* const unpacked = (uint8_t*)malloc(size + 1);
    double best[2] = {1e9, 1e9}, spent[2] = {0, 0};
    /* Small inputs are repeated, so that one turn lasts long enough. */
    const int repeats = size < 1000000 ? (int)(1000000 / size) + 1 : 1;
    int turn, i, same = 1;
    name = name ? name + 1 : argv[f];
    snprintf(packed_name, sizeof(packed_name), "%s/%s.q%d", argv[5], name,
             level);
    capacity = size + size / 100 + 1024;
    packed[0] = packed[1] = NULL;
    if (decode) {
      packed[0] = read_file(packed_name, &packed_size[0]);
      for (i = 0; i < 2; i++) {
        memset(unpacked, 0, size);
        if (unpack(&lib[i], packed[0], packed_size[0], unpacked, size) !=
                size || memcmp(unpacked, in, size)) {
          same = 0;
        }
      }
    } else {
      for (i = 0; i < 2; i++) packed[i] = (uint8_t*)malloc(capacity);
    }

    for (turn = 0; (turn < MIN_TURNS &&
                    !(turn == 2 && spent[0] >= LONG_SECONDS)) ||
                   spent[0] < MIN_SECONDS || spent[1] < MIN_SECONDS;
         turn++) {
      int j;
      for (j = 0; j < 2; j++) {
        const int who = (j + turn) & 1;
        int r;
        double elapsed;
        const double start = now();
        for (r = 0; r < repeats; r++) {
          if (decode) {
            unpack(&lib[who], packed[0], packed_size[0], unpacked, size);
          } else {
            packed_size[who] =
                pack(&lib[who], level, in, size, packed[who], capacity);
          }
        }
        elapsed = now() - start;
        spent[who] += elapsed;
        if (elapsed / repeats < best[who]) best[who] = elapsed / repeats;
      }
    }
    if (!decode) {
      FILE* file;
      if (packed_size[0] == 0 || packed_size[0] != packed_size[1] ||
          memcmp(packed[0], packed[1], packed_size[0]) ||
          unpack(&lib[0], packed[1], packed_size[1], unpacked, size) != size ||
          memcmp(unpacked, in, size)) {
        same = 0;
      }
      file = fopen(packed_name, "wb");
      if (!file || fwrite(packed[0], 1, packed_size[0], file) !=
                       packed_size[0] || fclose(file) != 0) {
        fprintf(stderr, "cannot write %s\n", packed_name);
        return 2;
      }
    }
    differing += !same;
    printf("%c %3d %-10s %9.2f %9.2f  %zu %s\n", argv[3][0], level, name,
           (double)size / best[0] / 1e6, (double)size / best[1] / 1e6,
           packed_size[0], same ? "same" : "DIFF");
    fflush(stdout);
    total[0] += best[0];
    total[1] += best[1];
    total_bytes += size;
    free(in);
    free(unpacked);
    free(packed[0]);
    free(packed[1]);
    pool_reset(&lib[0].pool);
    pool_reset(&lib[1].pool);
  }
  printf("%c %3d %-10s %9.2f %9.2f  differing %d\n", argv[3][0], level, "TOTAL",
         (double)total_bytes / total[0] / 1e6,
         (double)total_bytes / total[1] / 1e6, differing);
  return differing != 0;
}
