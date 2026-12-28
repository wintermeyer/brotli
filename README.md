# Brotli, faster

Brotli shrinks files, so that web pages load faster and data takes less space.
This is [the original from Google](https://github.com/google/brotli), made
faster. **The files it creates are exactly the same, you just wait less.**

### Every level on every machine

How much more data per second than the original. `+10 %` means a tenth more in
the same time, `+100 %` twice as much, `0 %` no difference, a minus means
slower. Levels run from 0 (quickest) to 11 (smallest files). Packing comes
first, then unpacking of what that level packed.

<!-- benchmark:begin (tests/perf/update_readme.py) -->
| Packing | Apple M4 | Intel Xeon E3-1270 v6 | Intel Xeon Gold 6346 | AMD EPYC 9254 |
|---|--:|--:|--:|--:|
| Level 0 | +12 % | +16 % | +16 % | +21 % |
| Level 1 | +36 % | +11 % | +15 % | +22 % |
| Level 2 | +22 % | +12 % | +11 % | +12 % |
| Level 3 | +20 % | +14 % | +13 % | +14 % |
| Level 4 | +19 % | +12 % | +16 % | +14 % |
| Level 5 | +17 % | +17 % | +19 % | +18 % |
| Level 6 | +15 % | +17 % | +16 % | +16 % |
| Level 7 | +40 % | +43 % | +54 % | +39 % |
| Level 8 | +44 % | +42 % | +58 % | +47 % |
| Level 9 | +47 % | +42 % | +53 % | +45 % |
| Level 10 | +50 % | +34 % | +38 % | +36 % |
| Level 11 | +94 % | +70 % | +79 % | +78 % |
| **in the middle** | **+29 %** | **+17 %** | **+18 %** | **+21 %** |
| **least** | **+12 %** | **+11 %** | **+11 %** | **+12 %** |
| **most** | **+94 %** | **+70 %** | **+79 %** | **+78 %** |

| Unpacking | Apple M4 | Intel Xeon E3-1270 v6 | Intel Xeon Gold 6346 | AMD EPYC 9254 |
|---|--:|--:|--:|--:|
| Level 0 | +100 % | +60 % | +65 % | +60 % |
| Level 1 | +95 % | +60 % | +66 % | +60 % |
| Level 2 | +88 % | +53 % | +61 % | +55 % |
| Level 3 | +88 % | +54 % | +60 % | +55 % |
| Level 4 | +70 % | +46 % | +44 % | +46 % |
| Level 5 | +76 % | +47 % | +51 % | +46 % |
| Level 6 | +78 % | +47 % | +47 % | +46 % |
| Level 7 | +77 % | +46 % | +47 % | +47 % |
| Level 8 | +77 % | +47 % | +47 % | +46 % |
| Level 9 | +77 % | +47 % | +48 % | +48 % |
| Level 10 | +26 % | +28 % | +28 % | +19 % |
| Level 11 | +32 % | +27 % | +30 % | +21 % |
| **in the middle** | **+77 %** | **+47 %** | **+47 %** | **+47 %** |
| **least** | **+26 %** | **+27 %** | **+28 %** | **+19 %** |
| **most** | **+100 %** | **+60 %** | **+66 %** | **+60 %** |
<!-- benchmark:end -->

The benchmark packs and unpacks the 12 files of the
[Silesia corpus](https://sun.aei.polsl.pl/~sdeor/index.php?page=silesia), a
standard test set of 211.9 MB, each file whole. It mixes English and Polish
text, source code, executables, databases, XML and medical images, so the result
does not depend on one kind of data. Each number is the total over all 12 files:
at some levels a file gains more than 100 %, another next to nothing.

Original is `google/brotli` at commit `eb91887`. Everything runs on one core.
The Mac build is Apple clang, the others are GCC 14.2, all with `-O3`. The Xeon
Gold 6346 and the EPYC 9254 run other jobs at the same time, so their speed
moves between runs. Original and new take turns within one run, which keeps the
comparison fair. The scripts in [tests/perf](tests/perf) measure this, write
the tables and check that the output is byte-identical.

Most of the gain is plain C, so processors without hand-tuned code, such as
RISC-V, get faster too. ARM and x86-64 use their vector instructions on top of
that; the tables show both together. RISC-V was checked in an emulator only: the
output is byte-identical, the speed on real hardware is not measured.

Some ideas for levels 0 to 9 come from two open pull requests by the Brotli
team at Google: [#1639](https://github.com/google/brotli/pull/1639) and
[#1641](https://github.com/google/brotli/pull/1641), both under the MIT license.
Comments in the code mark the places. The parts that change the output were left
out.

Everything below is the README of the original.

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
