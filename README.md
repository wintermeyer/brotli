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
  new, server (Intel Xeon Gold 6346) ██████████████              57 s

Level 5: balanced, fairly small and fairly quick
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ████████████████████████    96 s
  new, server (Intel Xeon Gold 6346) ████████████████████████    97 s

Level 1: be quick, size matters less
  original                           █████████████████████████  100 s
  new, Mac (Apple M4)                ███████████████████         77 s
  new, server (Intel Xeon Gold 6346) ██████████████████████      89 s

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
| Pack, level 1 | 205 KB | 1.5 ms | 1.2 ms | **20 %** | 2.4 ms | 2.3 ms | **5 %** |
| Pack, level 5 | 154 KB | 7.8 ms | 7.0 ms | **10 %** | 15.7 ms | 14.6 ms | **7 %** |
| Pack, level 6 | 152 KB | 8.3 ms | 7.5 ms | **9 %** | 16.8 ms | 15.8 ms | **6 %** |
| Pack, level 11 | 136 KB | 1,031 ms | 443 ms | **57 %** | 1,604 ms | 793 ms | **51 %** |
| Unpack (level 11) | 1,444 KB | 1.0 ms | 0.8 ms | **21 %** | 1.8 ms | 1.4 ms | **18 %** |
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
| q0 | 685 | 824 | **+20 %** | 384 | 424 | **+10 %** |
| q1 | 402 | 522 | **+30 %** | 277 | 311 | **+12 %** |
| q2 | 244 | 275 | **+13 %** | 139 | 143 | **+3 %** |
| q3 | 223 | 260 | **+17 %** | 116 | 120 | **+4 %** |
| q4 | 169 | 188 | **+11 %** | 82.0 | 87.2 | **+6 %** |
| q5 | 95.3 | 99.7 | **+5 %** | 51.6 | 53.2 | **+3 %** |
| q6 | 83.2 | 85.7 | **+3 %** | 45.4 | 46.9 | **+3 %** |
| q7 | 67.5 | 73.1 | **+8 %** | 35.4 | 38.9 | **+10 %** |
| q8 | 59.2 | 66.9 | **+13 %** | 31.3 | 35.1 | **+12 %** |
| q9 | 43.8 | 51.2 | **+17 %** | 23.4 | 27.2 | **+16 %** |
| q10 | 2.41 | 3.91 | **+62 %** | 1.51 | 2.19 | **+45 %** |
| q11 | 0.99 | 1.97 | **+100 %** | 0.62 | 1.09 | **+75 %** |

| Decompression of | Apple M4 vanilla | Apple M4 this repo | gain | Xeon 6346 vanilla | Xeon 6346 this repo | gain |
|---|--:|--:|--:|--:|--:|--:|
| q1 | 533 | 657 | **+23 %** | 360 | 416 | **+15 %** |
| q5 | 610 | 771 | **+26 %** | 419 | 492 | **+18 %** |
| q9 | 653 | 819 | **+25 %** | 440 | 518 | **+18 %** |
| q11 | 558 | 673 | **+20 %** | 364 | 441 | **+21 %** |
<!-- benchmark:end -->

MB/s of uncompressed data on one thread, higher is better. Geometric mean over
7 files of 55 KB to 3 MB, window size 22, best of 6 interleaved runs. Memory is
reused between runs, as in a server that keeps its buffers: the time the
operating system takes to clear fresh memory is not counted. An eighth file,
`compressed_repeated`, is left out of the averages. It is artificial and gains
several times as much, which would lift the level 11 average by about 20 points.
Gains depend on the data:

<!-- range:begin (tests/perf/update_readme.py) -->
single files range from -2 % to +201 %.
<!-- range:end -->

* **Apple M4** (arm64, 10 cores: 4 performance, 6 efficiency), macOS, Apple clang
* **Intel Xeon Gold 6346 @ 3.10 GHz** (x86-64, 16 cores, up to 3.6 GHz), Debian
  13, GCC 14.2

Compressed output was byte-identical to vanilla in every test, also on an AMD
EPYC 9254.

What changed: a fast path in the decoder, SIMD (NEON and SSE2) for the expensive
searches of q10 and q11, fewer memory writes when storing bits in q0 to q4, a
cheaper set-up of the Huffman codes, which shows on small inputs, and hash tables
that start at a cache line, which q5 and q6 notice on Linux.
To reproduce the numbers see [tests/perf](tests/perf/README.md).

### Does the size matter?

Yes. The table shows the gain in speed for the first part of the New York Times
page, up to the whole page. Small files gain less at level 11 on the Xeon and
when unpacking. They never got slower here.

<!-- size:begin (tests/perf/update_readme.py) -->
| Size | M4 level 1 | M4 level 5 | M4 level 11 | M4 unpack | Xeon level 1 | Xeon level 5 | Xeon level 11 | Xeon unpack |
|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| 1 KiB | +29 % | +20 % | +112 % | +13 % | +4 % | +6 % | +46 % | +9 % |
| 4 KiB | +30 % | +11 % | +108 % | +20 % | +16 % | +3 % | +56 % | +9 % |
| 16 KiB | +36 % | +8 % | +71 % | +14 % | +26 % | +4 % | +54 % | +15 % |
| 64 KiB | +37 % | +3 % | +95 % | +16 % | +16 % | +3 % | +73 % | +40 % |
| 256 KiB | +37 % | +2 % | +117 % | +27 % | +4 % | +2 % | +87 % | +21 % |
| 1,024 KiB | +26 % | +12 % | +129 % | +29 % | +6 % | +8 % | +97 % | +23 % |
| 1,410 KiB (all) | +25 % | +11 % | +133 % | +26 % | +6 % | +8 % | +102 % | +23 % |
<!-- size:end -->

### And zstd?

Zstandard won a lot of ground because it is fast. Meta
[replaced zlib with it](https://engineering.fb.com/2018/12/19/core-infra/zstandard/)
in 2018, Chrome 123 and Firefox 126 [accept it](https://caniuse.com/zstd) from web
servers, and Cloudflare [measured](https://blog.cloudflare.com/new-standards/) in
2024 that zstd level 3 packed its traffic 42 % faster than Brotli, at a ratio of
2.86 against 3.08.

Does the faster Brotli change the choice? Each block below is one job: one
gigabyte on the server (Xeon Gold 6346), packed to the same size by both. The
shorter bar wins.

<!-- zstd:begin (tests/perf/update_readme.py) -->
```text
Ordinary files, packed quickly
  Brotli q1, original   █████████████████████████        3.6 s   33.7 % of the size
  Brotli q1, new        ██████████████████████           3.2 s   33.7 % of the size
  zstd level 1          ██████████████████               2.5 s   33.1 % of the size
  => zstd wins: 1.3 times as fast at the same size

Ordinary files, packed to a medium size
  Brotli q5, original   █████████████████████████         19 s   29.8 % of the size
  Brotli q5, new        ████████████████████████          19 s   29.8 % of the size
  zstd level 5          ██████████                       8.0 s   29.6 % of the size
  => zstd wins: 2.3 times as fast at the same size

A web page, packed quickly
  Brotli q1, original   █████████████████████████        1.7 s   14.2 % of the size
  Brotli q1, new        ███████████████████████          1.6 s   14.2 % of the size
  zstd level 1          ███████████████████              1.3 s   13.8 % of the size
  => zstd wins: 1.2 times as fast at the same size

A web page, packed small
  Brotli q5, original   ██████                            11 s   10.7 % of the size
  Brotli q5, new        ██████                            10 s   10.7 % of the size
  zstd level 15         █████████████████████████         43 s   10.7 % of the size
  => Brotli wins: 4.2 times as fast at the same size

Smallest size, whatever it takes (ordinary files)
  Brotli q11, original  █████████████████████████  25 min 15 s   22.0 % of the size
  Brotli q11, new       ██████████████             14 min 29 s   22.0 % of the size
  zstd level 22         ████                        4 min 15 s   25.3 % of the size
  => Brotli wins on size, zstd cannot pack this small. It takes 3.4 times as long

Unpacking the web page that was packed small
  Brotli q5, original   █████████████████████████        1.3 s   10.7 % of the size
  Brotli q5, new        ████████████████████             1.0 s   10.7 % of the size
  zstd level 15         ███████                          0.3 s   10.7 % of the size
  => zstd wins: 3.1 times as fast at the same size
```

<details>
<summary>All levels on both machines</summary>

For every level of Brotli the fastest level of zstd that packs at least as
small. The faster one is bold.

The 6 files, packing in MB/s:

| Brotli | Size | zstd as small | M4 vanilla | M4 new | M4 zstd | Xeon vanilla | Xeon new | Xeon zstd |
|---|--:|---|--:|--:|--:|--:|--:|--:|
| q0 | 36.0 % | level 1 (33.1 %) | 697 | 828 | **828** | 395 | **436** | 401 |
| q1 | 33.7 % | level 1 (33.1 %) | 415 | 529 | **828** | 281 | 316 | **401** |
| q2 | 31.5 % | level 3 (30.8 %) | 255 | 281 | **538** | 141 | 146 | **287** |
| q3 | 31.1 % | level 3 (30.8 %) | 230 | 266 | **538** | 118 | 122 | **287** |
| q4 | 29.8 % | level 5 (29.6 %) | 177 | 195 | **241** | 83.1 | 87.6 | **125** |
| q5 | 29.8 % | level 5 (29.6 %) | 101 | 106 | **241** | 52.3 | 53.6 | **125** |
| q6 | 29.4 % | level 6 (28.8 %) | 87.7 | 90.7 | **178** | 45.7 | 47.0 | **90.8** |
| q7 | 28.9 % | level 6 (28.8 %) | 73.3 | 79.6 | **178** | 36.5 | 40.2 | **90.8** |
| q8 | 28.7 % | level 7 (28.4 %) | 62.3 | 72.2 | **158** | 32.1 | 35.8 | **79.0** |
| q9 | 28.3 % | level 9 (28.1 %) | 46.8 | 53.9 | **121** | 24.1 | 27.9 | **62.8** |
| q10 | 24.8 % | none | 2.74 | **4.40** | – | 1.67 | **2.40** | – |
| q11 | 22.0 % | none | 1.05 | **2.05** | – | 0.66 | **1.15** | – |

The web page, packing in MB/s:

| Brotli | Size | zstd as small | M4 vanilla | M4 new | M4 zstd | Xeon vanilla | Xeon new | Xeon zstd |
|---|--:|---|--:|--:|--:|--:|--:|--:|
| q0 | 15.3 % | level 1 (13.8 %) | 1,656 | **1,771** | 1,697 | 753 | 790 | **799** |
| q1 | 14.2 % | level 1 (13.8 %) | 887 | 1,124 | **1,697** | 600 | 640 | **799** |
| q2 | 12.9 % | level 3 (12.3 %) | 500 | 554 | **1,343** | 284 | 288 | **608** |
| q3 | 12.3 % | level 3 (12.3 %) | 468 | 520 | **1,343** | 241 | 249 | **608** |
| q4 | 11.7 % | level 5 (11.4 %) | 433 | 457 | **468** | 189 | 196 | **246** |
| q5 | 10.7 % | level 15 (10.7 %) | 185 | **205** | 43.0 | 91.3 | **98.4** | 23.4 |
| q6 | 10.6 % | level 17 (10.4 %) | 172 | **191** | 19.9 | 84.8 | **91.0** | 12.5 |
| q7 | 10.5 % | level 17 (10.4 %) | 145 | **165** | 19.9 | 72.7 | **81.7** | 12.5 |
| q8 | 10.5 % | level 17 (10.4 %) | 133 | **151** | 19.9 | 67.3 | **75.6** | 12.5 |
| q9 | 10.4 % | level 17 (10.4 %) | 113 | **130** | 19.9 | 57.4 | **65.1** | 12.5 |
| q10 | 9.6 % | none | 5.30 | **8.81** | – | 3.23 | **4.79** | – |
| q11 | 9.4 % | none | 1.39 | **3.24** | – | 0.90 | **1.82** | – |

Unpacking in MB/s, slowest to fastest level:

| Unpacking | M4 vanilla | M4 new | M4 zstd | Xeon vanilla | Xeon new | Xeon zstd |
|---|--:|--:|--:|--:|--:|--:|
| The 6 files | 530 to 705 | 646 to 902 | 1,780 to 2,154 | 344 to 471 | 427 to 555 | 1,210 to 1,429 |
| The web page | 1,281 to 1,752 | 1,557 to 2,257 | 4,418 to 5,283 | 776 to 1,076 | 944 to 1,299 | 2,521 to 3,018 |

</details>
<!-- zstd:end -->

No. The new code changes none of the winners, it makes Brotli cheaper where it
was already the choice:

* **Take zstd** for ordinary files, for anything packed quickly, and whenever
  unpacking speed counts.
* **Take Brotli** for web pages that are packed small (q5 and up), and when the
  smallest size is worth any time.

The web page is a single sample.

One thread each, memory reused between runs. Brotli has a window of 4 MB at
every level, zstd the window its level picks. `exe` is not among the files here,
it differs between the machines. To reproduce: `tests/perf/zstd.sh`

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
