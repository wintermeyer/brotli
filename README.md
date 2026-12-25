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
  new, server (Intel Xeon Gold 6346) ██████████████              56 s

Level 5: balanced, fairly small and fairly quick
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████████████████    96 s
  new, server (Intel Xeon Gold 6346) ████████████████████████    97 s

Level 1: be quick, size matters less
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████████████        78 s
  new, server (Intel Xeon Gold 6346) ██████████████████████      89 s

Unpack files (made with level 11)
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████████████        82 s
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
| Pack, level 1 | 205 KB | 1.5 ms | 1.2 ms | **19 %** | 2.4 ms | 2.3 ms | **6 %** |
| Pack, level 5 | 154 KB | 7.7 ms | 7.0 ms | **9 %** | 16.1 ms | 15.2 ms | **5 %** |
| Pack, level 6 | 152 KB | 8.3 ms | 7.6 ms | **8 %** | 17.2 ms | 16.3 ms | **5 %** |
| Pack, level 11 | 136 KB | 1,031 ms | 440 ms | **57 %** | 1,604 ms | 793 ms | **51 %** |
| Unpack (level 11) | 1,444 KB | 1.1 ms | 0.8 ms | **26 %** | 1.8 ms | 1.5 ms | **18 %** |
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
| q0 | 715 | 849 | **+19 %** | 384 | 424 | **+10 %** |
| q1 | 421 | 542 | **+29 %** | 277 | 311 | **+12 %** |
| q2 | 248 | 278 | **+12 %** | 138 | 144 | **+4 %** |
| q3 | 228 | 265 | **+16 %** | 116 | 120 | **+4 %** |
| q4 | 172 | 191 | **+11 %** | 82.4 | 87.2 | **+6 %** |
| q5 | 97.3 | 101 | **+4 %** | 51.4 | 52.8 | **+3 %** |
| q6 | 84.8 | 87.8 | **+4 %** | 45.3 | 46.4 | **+2 %** |
| q7 | 69.2 | 74.5 | **+8 %** | 35.4 | 38.9 | **+10 %** |
| q8 | 60.6 | 67.8 | **+12 %** | 31.1 | 35.0 | **+12 %** |
| q9 | 45.6 | 52.1 | **+14 %** | 23.4 | 27.0 | **+16 %** |
| q10 | 2.47 | 4.02 | **+63 %** | 1.52 | 2.20 | **+45 %** |
| q11 | 1.01 | 2.01 | **+100 %** | 0.62 | 1.10 | **+76 %** |

| Decompression of | Apple M4 vanilla | Apple M4 this repo | gain | Xeon 6346 vanilla | Xeon 6346 this repo | gain |
|---|--:|--:|--:|--:|--:|--:|
| q1 | 545 | 677 | **+24 %** | 360 | 415 | **+15 %** |
| q5 | 624 | 788 | **+26 %** | 419 | 492 | **+18 %** |
| q9 | 660 | 825 | **+25 %** | 441 | 519 | **+18 %** |
| q11 | 562 | 689 | **+23 %** | 364 | 440 | **+21 %** |
<!-- benchmark:end -->

MB/s of uncompressed data on one thread, higher is better. Geometric mean over
7 files of 55 KB to 3 MB, window size 22, best of 6 interleaved runs. Memory is
reused between runs, as in a server that keeps its buffers: the time the
operating system takes to clear fresh memory is not counted. An eighth file,
`compressed_repeated`, is left out of the averages. It is artificial and gains
several times as much, which would lift the level 11 average by about 20 points.
Gains depend on the data:

<!-- range:begin (tests/perf/update_readme.py) -->
single files range from -1 % to +199 %.
<!-- range:end -->

* **Apple M4** (arm64, 10 cores: 4 performance, 6 efficiency), macOS, Apple clang
* **Intel Xeon Gold 6346 @ 3.10 GHz** (x86-64, 16 cores, up to 3.6 GHz), Debian
  13, GCC 14.2

Compressed output was byte-identical to vanilla in every test, also on an AMD
EPYC 9254.

What changed: a fast path in the decoder, SIMD (NEON and SSE2) for the expensive
searches of q10 and q11, fewer memory writes when storing bits in q0 to q4, and
a cheaper set-up of the Huffman codes, which shows on small inputs.
To reproduce the numbers see [tests/perf](tests/perf/README.md).

### Does the size matter?

Yes. The table shows the gain in speed for the first part of the New York Times
page, up to the whole page. Small files gain less at level 11 on the Xeon and
when unpacking. They never got slower here.

<!-- size:begin (tests/perf/update_readme.py) -->
| Size | M4 level 1 | M4 level 5 | M4 level 11 | M4 unpack | Xeon level 1 | Xeon level 5 | Xeon level 11 | Xeon unpack |
|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| 1 KiB | +25 % | +18 % | +112 % | +7 % | +5 % | +7 % | +47 % | +9 % |
| 4 KiB | +33 % | +10 % | +106 % | +20 % | +16 % | +3 % | +56 % | +10 % |
| 16 KiB | +33 % | +6 % | +73 % | +10 % | +27 % | +4 % | +54 % | +15 % |
| 64 KiB | +36 % | +11 % | +95 % | +10 % | +16 % | +2 % | +73 % | +39 % |
| 256 KiB | +34 % | +3 % | +118 % | +33 % | +4 % | +2 % | +90 % | +21 % |
| 1,024 KiB | +28 % | +11 % | +130 % | +29 % | +6 % | +6 % | +97 % | +23 % |
| 1,410 KiB (all) | +23 % | +10 % | +134 % | +35 % | +6 % | +6 % | +102 % | +22 % |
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
