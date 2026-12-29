/* Deterministic digest of encoder / decoder behaviour, to compare builds.
     stress small <div>                all qualities, tiny / synthetic inputs
     stress files <div> file...        window sizes, postfix / direct codes
     stress dict <div> file...         raw shared dictionary
     stress runs <div>                 few symbols, so many codes of length 0
     stress tags <div> file...         long inputs, tiny blocks, long copies
     stress fuzz <div> <seed> file...  corrupted and truncated streams
   Greater <div> means less cases. Valid streams are checked by a roundtrip. */
#include <brotli/decode.h>
#include <brotli/encode.h>
#include <brotli/shared_dictionary.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint64_t H(uint64_t h, const void* p, size_t n) {
  const uint8_t* b = p;
  while (n--) {
    h = (h ^ *b++) * 1099511628211ull;
  }
  return h;
}
static uint64_t rs = 88172645463325252ull;
static uint32_t R(void) {
  rs ^= rs << 13;
  rs ^= rs >> 7;
  rs ^= rs << 17;
  return (uint32_t)(rs >> 16);
}
static uint8_t* rd(const char* f, size_t* n) {
  FILE* F = fopen(f, "rb");
  if (!F) {
    perror(f);
    exit(2);
  }
  fseek(F, 0, 2);
  *n = ftell(F);
  rewind(F);
  uint8_t* b = malloc(*n + 1);
  if (fread(b, 1, *n, F) != *n) exit(2);
  fclose(F);
  return b;
}
static uint8_t* enc(const uint8_t* in, size_t n, int q, int w, int mode,
                    size_t chunk, int flush, int npost, int ndir,
                    const uint8_t* dict, size_t dn, size_t* on) {
  BrotliEncoderState* s = BrotliEncoderCreateInstance(0, 0, 0);
  BrotliEncoderPreparedDictionary* pd = 0;
  BrotliEncoderSetParameter(s, BROTLI_PARAM_QUALITY, q);
  if (w > 24) BrotliEncoderSetParameter(s, BROTLI_PARAM_LARGE_WINDOW, 1);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_LGWIN, w);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_MODE, mode);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_NPOSTFIX, npost);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_NDIRECT, ndir << npost);
  if (dict) {
    pd = BrotliEncoderPrepareDictionary(BROTLI_SHARED_DICTIONARY_RAW, dn, dict,
                                        q, 0, 0, 0);
    BrotliEncoderAttachPreparedDictionary(s, pd);
  }
  size_t cap = n * 2 + 100000 + (n / chunk + 1) * (flush ? 64 : 0);
  uint8_t *o = malloc(cap), *op = o;
  size_t ao = cap, p = 0;
  while (1) {
    size_t c = n - p < chunk ? n - p : chunk;
    const uint8_t* ip = in + p;
    size_t ai = c;
    p += c;
    BrotliEncoderOperation opn = p == n  ? BROTLI_OPERATION_FINISH
                                 : flush ? BROTLI_OPERATION_FLUSH
                                         : BROTLI_OPERATION_PROCESS;
    do {
      if (!BrotliEncoderCompressStream(s, opn, &ai, &ip, &ao, &op, 0)) {
        printf("ENCFAIL\n");
        exit(3);
      }
    } while (ai || BrotliEncoderHasMoreOutput(s));
    if (p == n) break;
  }
  BrotliEncoderDestroyInstance(s);
  if (pd) BrotliEncoderDestroyPreparedDictionary(pd);
  *on = cap - ao;
  return o;
}
/* returns digest; ok=0 if error */
static uint64_t dec(const uint8_t* z0, size_t zn, int large, size_t ci,
                    size_t co, const uint8_t* dict, size_t dn, size_t lim,
                    const uint8_t* ref, size_t refn, int* ok) {
  uint8_t* z = malloc(zn ? zn : 1);
  memcpy(z, z0, zn); /* exact-size heap block for ASan */
  BrotliDecoderState* s = BrotliDecoderCreateInstance(0, 0, 0);
  if (large) BrotliDecoderSetParameter(s, BROTLI_DECODER_PARAM_LARGE_WINDOW, 1);
  if (dict)
    BrotliDecoderAttachDictionary(s, BROTLI_SHARED_DICTIONARY_RAW, dn, dict);
  uint8_t* o = malloc(co);
  uint64_t h = 1469598103934665603ull;
  size_t p = 0, tot = 0, ai = 0;
  const uint8_t* ip = z;
  BrotliDecoderResult r = BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT;
  while (1) {
    if (r == BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT) {
      if (p == zn) break;
      size_t c = zn - p < ci ? zn - p : ci;
      ai += c;
      p += c;
    }
    size_t ao = co;
    uint8_t* op = o;
    r = BrotliDecoderDecompressStream(s, &ai, &ip, &ao, &op, 0);
    size_t g = co - ao;
    if (ref) {
      if (tot + g > refn || memcmp(ref + tot, o, g)) {
        printf("MISMATCH\n");
        exit(4);
      }
    }
    h = H(h, o, g);
    tot += g;
    if (r == 1 || r == 0 || tot > lim) break;
  }
  int e = BrotliDecoderGetErrorCode(s);
  h = H(h, &r, sizeof r);
  h = H(h, &e, sizeof e);
  h = H(h, &tot, sizeof tot);
  if (r != 0) h = H(h, &ai, sizeof ai);
  if (ok) *ok = (r == 1 && (!ref || tot == refn));
  BrotliDecoderDestroyInstance(s);
  free(o);
  free(z);
  return h;
}
static uint8_t* syn(int k, size_t n) {
  uint8_t* b = malloc(n + 1);
  size_t i;
  for (i = 0; i < n; i++) switch (k) {
      case 0:
        b[i] = R();
        break;
      case 1:
        b[i] = "ab"[R() & 1];
        break;
      case 2:
        b[i] = 0;
        break;
      case 3:
        b[i] = (i % 7) + 'a';
        break;
      case 4:
        b[i] = (i > 40 && (R() & 31)) ? b[i - 1 - (R() % 40)] : R();
        break;
      case 5:
        b[i] = i > 1000 && (i % 500) < 400 ? b[i - 1000]
                                           : (uint8_t)(R() % 20 + 'a');
        break;
      default:
        b[i] =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
                [R() & 63];
    }
  return b;
}
/* Encoder with known input size and tiny flushed blocks, |cut| tells where. */
static uint8_t* enc_cut(const uint8_t* in, size_t n, int q, int w, int lgblock,
                        const size_t* cut, int cuts, size_t* on) {
  BrotliEncoderState* s = BrotliEncoderCreateInstance(0, 0, 0);
  size_t cap = n * 2 + 100000;
  uint8_t *o = malloc(cap), *op = o;
  size_t ao = cap, p = 0;
  BrotliEncoderSetParameter(s, BROTLI_PARAM_QUALITY, q);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_LGWIN, w);
  BrotliEncoderSetParameter(s, BROTLI_PARAM_SIZE_HINT, (uint32_t)n);
  if (lgblock) BrotliEncoderSetParameter(s, BROTLI_PARAM_LGBLOCK, lgblock);
  for (int i = 0; i <= cuts; i++) {
    size_t to = i == cuts ? n : cut[i], ai = to - p;
    const uint8_t* ip = in + p;
    p = to;
    do {
      if (!BrotliEncoderCompressStream(
              s, i == cuts ? BROTLI_OPERATION_FINISH : BROTLI_OPERATION_FLUSH,
              &ai, &ip, &ao, &op, 0)) {
        printf("ENCFAIL\n");
        exit(3);
      }
    } while (ai || BrotliEncoderHasMoreOutput(s));
  }
  BrotliEncoderDestroyInstance(s);
  *on = cap - ao;
  return o;
}
int main(int c, char** v) {
  const char* m = v[1];
  int div = atoi(v[2]);
  uint64_t h = 7;
  long cnt = 0;
  size_t cis[] = {1 << 30, 1, 3, 17, 1000, 65536},
         cos[] = {1 << 20, 1, 7, 300, 40000};
  if (!strcmp(m, "small")) { /* all qualities, tiny and synthetic inputs */
    for (int q = 0; q < 12; q++)
      for (int k = 0; k < 7; k++)
        for (int t = 0; t < 140 / div; t++) {
          size_t n = t < 40 ? (uint32_t)t * 3 : t < 120 ? R() % 3000 : R() % 200000;
          if (q > 9 && n > 30000) n %= 30000;
          uint8_t* b = syn(k, n);
          int w = 10 + R() % 15;
          int mode = R() % 3;
          size_t ch = (R() & 1) ? 1u << 30 : 1 + R() % 5000;
          size_t zn;
          uint8_t* z = enc(b, n, q, w, mode, ch, R() % 4 == 0, 0, 0, 0, 0, &zn);
          h = H(h, z, zn);
          int ok;
          dec(z, zn, 0, cis[R() % 6], cos[R() % 5], 0, 0, ~0ull, b, n, &ok);
          if (!ok) {
            printf("BAD q%d k%d n%zu\n", q, k, n);
            return 5;
          }
          cnt++;
          free(b);
          free(z);
        }
  } else if (!strcmp(m, "files")) {
    for (int a = 3; a < c; a++) {
      size_t n;
      uint8_t* b = rd(v[a], &n);
      for (int q = 0; q < 12; q++) {
        int ws[] = {10, 16, 18, 22, 24, 26, 30};
        for (int i = 0; i < 7; i += div) {
          int w = ws[i];
          size_t m2 =
              q > 9 ? (n < 150000 ? n : 150000) : (n < 1000000 ? n : 1000000);
          int np = (R() & 1) ? R() % 4 : 0, nd = np ? R() % 16 : 0;
          size_t zn;
          uint8_t* z =
              enc(b, m2, q, w, R() % 3, (R() & 1) ? 1u << 30 : 1 + R() % 100000,
                  0, np, nd, 0, 0, &zn);
          h = H(h, z, zn);
          for (int j = 0; j < 3; j++) {
            int ok;
            dec(z, zn, w > 24, cis[R() % 6], cos[R() % 5], 0, 0, ~0ull, b, m2,
                &ok);
            if (!ok) {
              printf("BADF %s q%d w%d\n", v[a], q, w);
              return 5;
            }
            cnt++;
          }
          free(z);
        }
      }
      free(b);
    }
  } else if (!strcmp(m, "runs")) {
    for (int t = 0; t < 1200 / div; t++) {
      size_t n = 200 + R() % 60000, i = 0;
      uint8_t* b = malloc(n);
      int k = R() % 5, syms = 1 + R() % 6;
      while (i < n) {
        size_t l = 1 + R() % 40;
        if (k < 2) {
          b[i++] = k == 1 && R() % 64 == 0 ? 'b' : 'a';
        } else if (i > 100 && R() % 3) {
          size_t d = k == 2 ? 4 : 1 + R() % 90;
          for (; l && i < n; l--, i++) b[i] = b[i - d];
        } else {
          if (k == 3) l = 1;
          for (; l && i < n; l--) b[i++] = (uint8_t)('a' + R() % syms);
        }
      }
      int q = R() % 10 ? R() % 10 : 10 + R() % 2, w = 10 + R() % 15;
      size_t zn;
      uint8_t* z = enc(b, n, q, w, R() % 3, 1u << 30, 0, 0, 0, 0, 0, &zn);
      h = H(h, z, zn);
      for (int j = 0; j < 3; j++) {
        int ok;
        dec(z, zn, 0, j ? 1 + R() % 3000 : 1u << 30, cos[R() % 5], 0, 0, ~0ull,
            b, n, &ok);
        if (!ok) {
          printf("BADR q%d w%d k%d n%zu\n", q, w, k, n);
          return 5;
        }
        cnt++;
      }
      free(b);
      free(z);
    }
  } else if (!strcmp(m, "tags")) {
    for (int a = 3; a < c; a++) {
      size_t fn;
      uint8_t* f = rd(v[a], &fn);
      for (int t = 0; t < 24 / div; t++) {
        size_t n = 2000000 + R() % 500000, p = 1100000 + R() % 100000, i;
        size_t cut[200], zn;
        int cuts = 0, ok;
        uint8_t* b = malloc(n);
        for (i = 0; i < n; i++) b[i] = f[(i + (size_t)t * 777) % fn];
        while (p < n - 200000 && cuts < 190) {
          int k = 1 + R() % 4;
          size_t at = p - 4;
          for (int j = 0; j < k; j++) {
            cut[cuts++] = p;
            p += 1 + R() % 6;
          }
          if (R() % 3 == 0) memset(b + p, 0, R() % 150000);
          /* The bytes at the cut occur once again later. */
          for (i = 0; i < 30; i++) b[at + i] = (uint8_t)R();
          for (i = 0; i < 40; i++) {
            size_t to = p + 2000 + R() % 60000;
            memcpy(b + to, b + at + R() % 5, 5 + R() % 10);
          }
          p += 70000 + R() % 100000;
        }
        int q = 7 + t % 3, w = 19 + R() % 6;
        uint8_t* z = enc_cut(b, n, q, w, R() % 2 ? 16 + R() % 4 : 0, cut, cuts,
                             &zn);
        h = H(h, z, zn);
        dec(z, zn, 0, 1u << 30, 1 << 20, 0, 0, ~0ull, b, n, &ok);
        if (!ok) {
          printf("BADT %s q%d w%d\n", v[a], q, w);
          return 5;
        }
        cnt++;
        free(b);
        free(z);
      }
      free(f);
    }
  } else if (!strcmp(m, "dict")) {
    for (int a = 3; a < c; a++) {
      size_t n;
      uint8_t* b = rd(v[a], &n);
      if (n > 400000) n = 400000;
      size_t dn = n / 2;
      for (int q = 0; q < 12; q++)
        for (int w = 16; w <= 22; w += 6) {
          size_t in = n - dn / 2;
          if (q > 9 && in > 100000) in = 100000;
          size_t zn;
          uint8_t* z =
              enc(b + dn / 2, in, q, w, 0, 1u << 30, 0, 0, 0, b, dn, &zn);
          h = H(h, z, zn);
          for (int j = 0; j < 3; j++) {
            int ok;
            dec(z, zn, 0, cis[R() % 6], cos[R() % 5], b, dn, ~0ull, b + dn / 2,
                in, &ok);
            if (!ok) {
              printf("BADD %s q%d\n", v[a], q);
              return 5;
            }
            cnt++;
          }
          free(z);
        }
      free(b);
    }
  } else { /* fuzz: mutated and truncated streams; behaviour digest */
    rs ^= (uint64_t)atoi(v[3]) * 0x9E3779B97F4A7C15ull;
    for (int a = 4; a < c; a++) {
      size_t n;
      uint8_t* b = rd(v[a], &n);
      for (int q = 0; q < 12; q += (q == 1 || q == 3) ? 2 : 1) {
        size_t off = n > 60000 ? R() % (n - 60000) : 0,
               m2 = n < 60000 ? n : 60000;
        int w = (R() & 3) ? 10 + R() % 14 : 26;
        size_t zn;
        uint8_t* z = enc(b + off, m2, q, w, 0, 1u << 30, 0, 0, 0, 0, 0, &zn);
        for (int t = 0; t < 400 / div; t++) {
          uint8_t* y = malloc(zn + 1);
          memcpy(y, z, zn);
          size_t yn = zn;
          int k = 1 + R() % 4;
          while (k--)
            y[R() % 3 ? R() % zn : R() % (zn < 200 ? zn : 200)] ^=
                (R() & 1) ? 1u << (R() & 7) : R();
          if (R() % 5 == 0) yn = R() % zn;
          uint64_t d = dec(y, yn, w > 24, cis[R() % 6 > 3 ? 0 : R() % 6],
                           cos[R() % 5], 0, 0, 1 << 22, 0, 0, 0);
          h = H(h, &d, 8);
          cnt++;
          free(y);
        }
        free(z);
      }
      free(b);
    }
  }
  printf("%s cases=%ld digest=%016llx\n", m, cnt, (unsigned long long)h);
  return 0;
}
