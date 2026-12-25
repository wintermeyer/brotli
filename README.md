# Brotli, faster

Brotli shrinks files, so that web pages load faster and data takes less space.
This is [the original from Google](https://github.com/google/brotli), made
faster. **The files it creates are exactly the same, you just wait less.**

If a job takes the original 100 seconds, how long does it take now? Read the
seconds as percent, too: 50 s would be 50 % of the original time.

<!-- summary:begin (tests/perf/update_readme.py) -->
```text
Level 11 (default): make files as small as possible
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████                50 s
  new, server (Intel Xeon Gold 6346) ██████████████              58 s

Level 5: balanced, fairly small and fairly quick
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████████████████    98 s
  new, server (Intel Xeon Gold 6346) ████████████████████████    98 s

Level 1: be quick, size matters less
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████████████        78 s
  new, server (Intel Xeon Gold 6346) ██████████████████████      90 s

Unpack files (made with level 11)
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                █████████████████████       83 s
  new, server (Intel Xeon Gold 6346) █████████████████████       83 s
```
<!-- summary:end -->

Shorter bars are better. These are averages over 7 different files. Some files
gain much more, a few gain nothing or even get slightly slower.

### A real example: the home page of The New York Times

The page has 1,444 KB (just the HTML, no pictures).

<!-- web:begin (tests/perf/update_readme.py) -->
| | Size | Apple M4 original | Apple M4 new | time saved | Xeon 6346 original | Xeon 6346 new | time saved |
|---|--:|--:|--:|--:|--:|--:|--:|
| Pack, level 1 | 205 KB | 1.5 ms | 1.3 ms | **17 %** | 2.4 ms | 2.3 ms | **5 %** |
| Pack, level 5 | 154 KB | 8.0 ms | 7.4 ms | **7 %** | 15.7 ms | 15.1 ms | **4 %** |
| Pack, level 6 | 152 KB | 8.6 ms | 8.0 ms | **6 %** | 18.4 ms | 17.7 ms | **4 %** |
| Pack, level 11 | 136 KB | 1,069 ms | 543 ms | **49 %** | 1,586 ms | 820 ms | **48 %** |
| Unpack (level 11) | 1,444 KB | 1.2 ms | 0.9 ms | **24 %** | 1.8 ms | 1.4 ms | **18 %** |
<!-- web:end -->

This is the page of 25 November 2026, the latest usable
[copy in the Internet Archive](https://web.archive.org/web/20261125014202/https://www.nytimes.com/).
Newer copies contain only an error page.

## The numbers in detail

Vanilla is `google/brotli` at commit `eb91887`. q0 to q11 are the
compression levels: 0 is the quickest, 11 creates the smallest files.

<!-- benchmark:begin (tests/perf/update_readme.py) -->
| Compression | Apple M4 vanilla | Apple M4 this repo | gain | Xeon 6346 vanilla | Xeon 6346 this repo | gain |
|---|--:|--:|--:|--:|--:|--:|
| q0 | 682 | 816 | **+20 %** | 381 | 422 | **+11 %** |
| q1 | 400 | 514 | **+28 %** | 271 | 301 | **+11 %** |
| q2 | 239 | 270 | **+13 %** | 139 | 143 | **+3 %** |
| q3 | 220 | 254 | **+16 %** | 116 | 119 | **+3 %** |
| q4 | 165 | 184 | **+12 %** | 79.2 | 83.3 | **+5 %** |
| q5 | 93.6 | 96.0 | **+3 %** | 50.6 | 51.4 | **+2 %** |
| q6 | 81.0 | 82.6 | **+2 %** | 43.6 | 44.4 | **+2 %** |
| q7 | 65.8 | 69.8 | **+6 %** | 32.4 | 35.8 | **+10 %** |
| q8 | 59.6 | 67.5 | **+13 %** | 30.9 | 34.4 | **+12 %** |
| q9 | 45.4 | 51.2 | **+13 %** | 17.6 | 20.0 | **+14 %** |
| q10 | 2.49 | 3.73 | **+50 %** | 1.54 | 2.21 | **+44 %** |
| q11 | 0.97 | 1.95 | **+100 %** | 0.63 | 1.09 | **+74 %** |

| Decompression of | Apple M4 vanilla | Apple M4 this repo | gain | Xeon 6346 vanilla | Xeon 6346 this repo | gain |
|---|--:|--:|--:|--:|--:|--:|
| q1 | 537 | 650 | **+21 %** | 359 | 367 | **+2 %** |
| q5 | 616 | 760 | **+23 %** | 419 | 492 | **+18 %** |
| q9 | 648 | 803 | **+24 %** | 440 | 518 | **+18 %** |
| q11 | 546 | 658 | **+20 %** | 364 | 441 | **+21 %** |
<!-- benchmark:end -->

MB/s of uncompressed data on one thread, higher is better. Geometric mean over
7 files of 55 KB to 3 MB, window size 22, best of 6 interleaved runs. Gains depend
on the data: single files range from about -10 % to +195 %. An eighth file,
`compressed_repeated`, is left out of the averages. It is artificial and gains
several times as much, which would lift the level 11 average by about 20 points.

* **Apple M4** (arm64, 10 cores: 4 performance, 6 efficiency), macOS, Apple clang
* **Intel Xeon Gold 6346 @ 3.10 GHz** (x86-64, 16 cores, up to 3.6 GHz), Debian
  13, GCC 14.2

Compressed output was byte-identical to vanilla in every test, also on an AMD
EPYC 9254.

What changed: a fast path in the decoder, SIMD (NEON and SSE2) for the expensive
searches of q10 and q11, and fewer memory writes when storing bits in q0 to q4.
To reproduce the numbers see [tests/perf](tests/perf/README.md).

### Does the size matter?

Yes. The table shows the gain in speed for the first part of the New York Times
page, up to the whole page. Small files gain less at level 11 on the Xeon and
when unpacking. They never got slower here.

<!-- size:begin (tests/perf/update_readme.py) -->
| Size | M4 level 1 | M4 level 5 | M4 level 11 | M4 unpack | Xeon level 1 | Xeon level 5 | Xeon level 11 | Xeon unpack |
|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| 1 KiB | +18 % | +6 % | +108 % | +9 % | +11 % | +5 % | +46 % | +6 % |
| 4 KiB | +25 % | +3 % | +98 % | +29 % | +20 % | +3 % | +55 % | +9 % |
| 16 KiB | +32 % | +6 % | +68 % | +26 % | +20 % | +1 % | +53 % | +14 % |
| 64 KiB | +36 % | +1 % | +73 % | +26 % | +10 % | +1 % | +67 % | +40 % |
| 256 KiB | +31 % | +2 % | +105 % | +30 % | +2 % | +1 % | +85 % | +20 % |
| 1,024 KiB | +20 % | +9 % | +98 % | +38 % | +5 % | +5 % | +91 % | +23 % |
| 1,410 KiB (all) | +20 % | +8 % | +97 % | +31 % | +5 % | +4 % | +93 % | +22 % |
<!-- size:end -->

---

<p align="center">
  <img src="https://github.com/google/brotli/actions/workflows/build_test.yml/badge.svg" alt="GitHub Actions Build Status" href="https://github.com/google/brotli/actions?query=branch%3Amaster">
  <img src="https://oss-fuzz-build-logs.storage.googleapis.com/badges/brotli.svg" alt="Fuzzing Status" href="https://oss-fuzz-build-logs.storage.googleapis.com/index.html#brotli">
</p>
<p align="center"><img src="https://brotli.org/brotli.svg" alt="Brotli" width="64"></p>

### Introduction

Brotli is a generic-purpose lossless compression algorithm that compresses data
using a combination of a modern variant of the LZ77 algorithm, Huffman coding
and 2nd order context modeling, with a compression ratio comparable to the best
currently available general-purpose compression methods. It is similar in speed
with deflate but offers more dense compression.

The specification of the Brotli Compressed Data Format is defined in
[RFC 7932](https://datatracker.ietf.org/doc/html/rfc7932).

Brotli is open-sourced under the MIT License, see the LICENSE file.

> **Please note:** brotli is a "stream" format; it does not contain
> meta-information, like checksums or uncompressed data length. It is possible
> to modify "raw" ranges of the compressed stream and the decoder will not
> notice that.

### Installation

In most Linux distributions, installing `brotli` is just a matter of using
the package management system. For example in Debian-based distributions:
`apt install brotli` will install `brotli`. On MacOS, you can use
[Homebrew](https://brew.sh/): `brew install brotli`.

[![brotli packaging status](https://repology.org/badge/vertical-allrepos/brotli.svg?exclude_unsupported=1&columns=3&exclude_sources=modules,site&header=brotli%20packaging%20status)](https://repology.org/project/brotli/versions)

Of course you can also build brotli from sources.

### Build instructions

#### Vcpkg

You can download and install brotli using the
[vcpkg](https://github.com/Microsoft/vcpkg/) dependency manager:

    git clone https://github.com/Microsoft/vcpkg.git
    cd vcpkg
    ./bootstrap-vcpkg.sh
    ./vcpkg integrate install
    ./vcpkg install brotli

The brotli port in vcpkg is kept up to date by Microsoft team members and
community contributors. If the version is out of date, please [create an issue
or pull request](https://github.com/Microsoft/vcpkg) on the vcpkg repository.

#### Bazel

See [Bazel](https://www.bazel.build/)

#### CMake

The basic commands to build and install brotli are:

    $ mkdir out && cd out
    $ cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=./installed ..
    $ cmake --build . --config Release --target install

You can use other [CMake](https://cmake.org/) configuration.

#### Python

To install the latest release of the Python module, run the following:

    $ pip install brotli

To install the tip-of-the-tree version, run:

    $ pip install --upgrade git+https://github.com/google/brotli

See the [Python readme](python/README.md) for more details on installing
from source, development, and testing.

### Contributing

We glad to answer/library related questions in
[brotli mailing list](https://groups.google.com/g/brotli).

Regular issues / feature requests should be reported in
[issue tracker](https://github.com/google/brotli/issues).

For reporting vulnerability please read [SECURITY](SECURITY.md).

For contributing changes please read [CONTRIBUTING](CONTRIBUTING.md).

### Benchmarks
* [Squash Compression Benchmark](https://quixdb.github.io/squash-benchmark/) / [Unstable Squash Compression Benchmark](https://quixdb.github.io/squash-benchmark/unstable/)
* [Large Text Compression Benchmark](https://mattmahoney.net/dc/text.html)
* [Lzturbo Benchmark](https://sites.google.com/site/powturbo/home/benchmark)

### Related projects
> **Disclaimer:** Brotli authors take no responsibility for the third party projects mentioned in this section.

Independent [decoder](https://github.com/madler/brotli) implementation
by Mark Adler, based entirely on format specification.

JavaScript port of brotli [decoder](https://github.com/devongovett/brotli.js).
Could be used directly via `npm install brotli`

Hand ported [decoder / encoder](https://github.com/dominikhlbg/BrotliHaxe)
in haxe by Dominik Homberger.
Output source code: JavaScript, PHP, Python, Java and C#

7Zip [plugin](https://github.com/mcmilk/7-Zip-Zstd)

Dart compression framework with
[fast FFI-based Brotli implementation](https://pub.dev/documentation/es_compression/latest/brotli/)
with ready-to-use prebuilt binaries for Win/Linux/Mac
