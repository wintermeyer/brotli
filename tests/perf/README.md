# Benchmark and checks

The benchmark at the top of the main `README.md` is written by a script, never
by hand. To renew it after a change under `c/` that can affect speed, run these
one after another on idle machines:

```
tests/perf/compare.sh <corpus-dir>
tests/perf/remote.sh <user@host> <remote-dir> <remote-corpus-dir>
tests/perf/update_readme.py
```

`<corpus-dir>` holds the 12 files of the Silesia corpus. `compare.sh` measures
on this machine, `remote.sh` on another one with `cc` and `python3`. A run takes
every level from 0 to 11, first packing, then unpacking. Original and working
tree are built with `cc -O3` and take turns in `bench.c`. If any output differs,
`update_readme.py` refuses the result. Results land in `bin/<cpu>/`, which git
ignores. The machines are named in `PLATFORMS` in `update_readme.py`.

To check that behaviour did not change:

```
tests/perf/verify.sh
tests/perf/remote.sh <user@host> <remote-dir> verify
```

`verify.sh` compares digests of output and errors across builds (original, new,
plain C without SIMD, the same for slow unaligned loads, 32-bit code path, aligned
input as on POWER and MIPS, endian-neutral code, ASan + UBSan), including corrupted
streams, streams of few symbols, and long inputs with tiny blocks. It also checks SIMD kernels and their plain
C versions against simple references and the Huffman set-up against the original.
`BROTLI_BUILD_NO_SIMD` selects plain C, `BROTLI_BUILD_SLOW_UNALIGNED` the slow
loads. `x86.sh` does the same as x86-64 Linux on a Mac with Apple silicon.
