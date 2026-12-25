# Benchmark and checks for the speed-ups

Both scripts compare the working tree with upstream commit `eb91887`
(set `BASE` to use another one). They need `git`, a C compiler and `bash`;
everything generated goes to `tests/perf/bin`, which git ignores.

    tests/perf/compare.sh   # throughput before / after
    tests/perf/verify.sh    # behaviour before / after

* `compare.sh` reports thread time, best of 3 interleaved runs, and fails if
  compressed output differs. Run it on an idle machine; differences of a few
  percent on a single file are noise. `QE="5 9" M=e` limits the scope.
* `verify.sh` compares digests of output and error behaviour across builds
  (baseline, new, portable, 32-bit code path, ASan + UBSan), including corrupted
  streams, and checks the SIMD kernels against their C references.

So far measured on Apple M4 only.
