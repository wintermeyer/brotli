# Benchmark and checks for the speed-ups

`compare.sh` and `verify.sh` compare the working tree with upstream commit `eb91887`
(set `BASE` to use another one). They need `git`, a C compiler and `bash`;
everything generated goes to `tests/perf/bin`, which git ignores.

    tests/perf/compare.sh   # throughput before / after
    tests/perf/verify.sh    # behaviour before / after

* `compare.sh` reports thread time, best of 6 interleaved runs, and fails if
  compressed output differs. `bench.c` hands the library memory it used before,
  as a server does that keeps its buffers. Otherwise the operating system
  clearing fresh memory takes up to half of the time on Linux, the same for
  both builds, and how much depends on the order of the files. Run it on an idle machine; differences of a few
  percent on a single file are noise. `QE="5 9" M=e` limits the scope.
* `verify.sh` compares digests of output and error behaviour across builds
  (baseline, new, portable, 32-bit code path, ASan + UBSan), including corrupted
  streams, and checks the SIMD kernels against their C references and the rewritten
  Huffman set-up against the one of the baseline.

* `web.sh` measures the home page of The New York Times, whole and cut to smaller
  sizes. It downloads the page from the Internet Archive once and checks its hash;
  the page is not part of the repository.
* `zstd.sh` measures size and speed against zstd, for six of the files and for
  the page of `web.sh`. It downloads a release of zstd once and checks its hash;
  zstd is not part of the repository.
* `x86.sh compare.sh` or `x86.sh verify.sh` does the same as x86-64 Linux on a
  Mac with Apple silicon. Speed under Rosetta is only an indication.
* `remote.sh user@host compare.sh` (also `web.sh`, `zstd.sh`, `verify.sh`) does it on
  a real Linux machine over ssh, pinned to an idle core, and cleans up.
* `update_readme.py` writes the results of the last `compare.sh`, `web.sh` and `zstd.sh`, both
  local and by `remote.sh`, to the summary and the tables of the main `README.md`.
