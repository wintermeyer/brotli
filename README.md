# Brotli, faster

Brotli shrinks files, so that web pages load faster and data takes less space.
This is [the original from Google](https://github.com/google/brotli), made
faster at every level, on every machine we measured.

<!-- headline:begin (tests/perf/update_readme.py) -->
**Packs 11 to 97 % faster, unpacks 19 to 100 % faster. Same files, byte for byte.**
<!-- headline:end -->

> **This repository is a stopgap.** The speed-ups are proposed to Google in
> [pull request #1686](https://github.com/google/brotli/pull/1686), which is
> waiting for review. Use this version if you don't want to wait. Once Google
> has merged the change, go back to
> [google/brotli](https://github.com/google/brotli), the home of Brotli.

### How much faster?

If a job takes the original 100 seconds, how long does it take now? Shorter bars
are better.

<!-- summary:begin (tests/perf/update_readme.py) -->
```text
Pack at level 11: as small as possible (default of the command line tool)
  original                   █████████████████████████ 100 s
  new, Apple M4              █████████████              51 s
  new, Intel Xeon E3-1270 v6 ███████████████            58 s
  new, Intel Xeon Gold 6346  ██████████████             58 s
  new, AMD EPYC 9254         ██████████████             57 s

Pack at level 5: fairly small and fairly quick
  original                   █████████████████████████ 100 s
  new, Apple M4              █████████████████████      85 s
  new, Intel Xeon E3-1270 v6 █████████████████████      84 s
  new, Intel Xeon Gold 6346  █████████████████████      86 s
  new, AMD EPYC 9254         █████████████████████      85 s

Pack at level 1: be quick, size matters less
  original                   █████████████████████████ 100 s
  new, Apple M4              ███████████████████        74 s
  new, Intel Xeon E3-1270 v6 ███████████████████████    90 s
  new, Intel Xeon Gold 6346  ██████████████████████     87 s
  new, AMD EPYC 9254         ████████████████████       82 s

Unpack files made with level 5
  original                   █████████████████████████ 100 s
  new, Apple M4              ██████████████             57 s
  new, Intel Xeon E3-1270 v6 █████████████████          68 s
  new, Intel Xeon Gold 6346  █████████████████          67 s
  new, AMD EPYC 9254         █████████████████          69 s

Unpack files made with level 11
  original                   █████████████████████████ 100 s
  new, Apple M4              ███████████████████        76 s
  new, Intel Xeon E3-1270 v6 ████████████████████       79 s
  new, Intel Xeon Gold 6346  ████████████████████       78 s
  new, AMD EPYC 9254         ████████████████████       82 s
```
<!-- summary:end -->

[Every level on every machine](#every-level-on-every-machine) is further down,
with the details of the measurement.

### Try it

It replaces the original as it is: same commands, same C interface, same file
format. Build the command line tool and the static C libraries with CMake:

    $ git clone https://github.com/wintermeyer/brotli.git
    $ cd brotli && mkdir out && cd out
    $ cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX=./installed ..
    $ cmake --build . --config Release --target install
    $ ./installed/bin/brotli --version

Or install the Python module:

    $ pip install --upgrade git+https://github.com/wintermeyer/brotli

Know this before you use it:

- Google has not reviewed the changes yet.
- It needs more memory: in our measurements up to 2 MB more to unpack, and up to
  8 MB more to pack at levels 7 to 9.
- Very small inputs gain nothing: up to 400 bytes unpacked up to 2 % slower on the
  Xeon E3-1270 v6.
- Windows with MSVC is untested. POWER, MIPS, RISC-V and s390x were checked in
  an emulator only.
- Package managers such as `apt` and Homebrew install the original, not this
  version.

### Every level on every machine

How much more data per second than the original. `+10 %` means a tenth more in
the same time, `+100 %` twice as much, `0 %` no difference, a minus means
slower. Levels run from 0 (quickest) to 11 (smallest files). Packing comes
first, then unpacking of what that level packed.

<!-- benchmark:begin (tests/perf/update_readme.py) -->
| Packing | Apple M4 | Intel Xeon E3-1270 v6 | Intel Xeon Gold 6346 | AMD EPYC 9254 |
|---|--:|--:|--:|--:|
| Level 0 | +13 % | +16 % | +16 % | +21 % |
| Level 1 | +34 % | +11 % | +15 % | +22 % |
| Level 2 | +23 % | +12 % | +11 % | +11 % |
| Level 3 | +20 % | +14 % | +13 % | +14 % |
| Level 4 | +18 % | +12 % | +17 % | +16 % |
| Level 5 | +18 % | +18 % | +17 % | +17 % |
| Level 6 | +15 % | +15 % | +15 % | +17 % |
| Level 7 | +39 % | +44 % | +52 % | +43 % |
| Level 8 | +47 % | +42 % | +59 % | +51 % |
| Level 9 | +48 % | +43 % | +51 % | +48 % |
| Level 10 | +49 % | +34 % | +37 % | +40 % |
| Level 11 | +97 % | +72 % | +72 % | +77 % |
| **in the middle** | **+28 %** | **+17 %** | **+17 %** | **+22 %** |
| **least** | **+13 %** | **+11 %** | **+11 %** | **+11 %** |
| **most** | **+97 %** | **+72 %** | **+72 %** | **+77 %** |

| Unpacking | Apple M4 | Intel Xeon E3-1270 v6 | Intel Xeon Gold 6346 | AMD EPYC 9254 |
|---|--:|--:|--:|--:|
| Level 0 | +100 % | +62 % | +67 % | +59 % |
| Level 1 | +96 % | +62 % | +67 % | +61 % |
| Level 2 | +88 % | +54 % | +59 % | +55 % |
| Level 3 | +88 % | +55 % | +59 % | +56 % |
| Level 4 | +71 % | +47 % | +49 % | +44 % |
| Level 5 | +75 % | +47 % | +50 % | +45 % |
| Level 6 | +77 % | +47 % | +46 % | +44 % |
| Level 7 | +76 % | +47 % | +39 % | +45 % |
| Level 8 | +77 % | +46 % | +42 % | +45 % |
| Level 9 | +75 % | +47 % | +39 % | +46 % |
| Level 10 | +27 % | +25 % | +29 % | +19 % |
| Level 11 | +31 % | +27 % | +28 % | +22 % |
| **in the middle** | **+76 %** | **+47 %** | **+47 %** | **+45 %** |
| **least** | **+27 %** | **+25 %** | **+28 %** | **+19 %** |
| **most** | **+100 %** | **+62 %** | **+67 %** | **+61 %** |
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

Everything below is the README of the original. Its install commands fetch the
original, too.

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
