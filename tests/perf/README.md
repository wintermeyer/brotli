# Benchmark and checks for the speed-ups

`compare.sh` and `verify.sh` compare the working tree with upstream commit `eb91887`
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

* `x86.sh compare.sh` or `x86.sh verify.sh` does the same as x86-64 Linux on a
  Mac with Apple silicon. Speed under Rosetta is only an indication.
* `remote.sh user@host compare.sh` or `remote.sh user@host verify.sh` does it on
  a real Linux machine over ssh, pinned to an idle core, and cleans up.
* `update_readme.py` writes the results of the last full `compare.sh` and
  `remote.sh user@host compare.sh` to the summary and the tables of the main `README.md`.
