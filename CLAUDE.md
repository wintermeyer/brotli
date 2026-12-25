# Brotli, faster

Fork of `google/brotli` with a faster C encoder and decoder. Vanilla is commit
`eb91887`.

## Keep README.md current

- Update `README.md` in the same commit as the change that outdates it. Do it
  automatically, without being asked.
- The benchmark in `README.md` always shows vanilla against the current
  code. Renew it after every change under `c/` that can affect speed:

  ```
  tests/perf/verify.sh
  tests/perf/remote.sh user@host verify.sh
  tests/perf/compare.sh
  tests/perf/web.sh
  tests/perf/remote.sh user@host compare.sh
  tests/perf/remote.sh user@host web.sh
  tests/perf/update_readme.py
  ```

- `README.md` starts with a summary for readers without technical knowledge: plain
  words, no jargon, bars instead of MB/s. The detailed tables come after it.
- No misleading numbers: an outlier must not carry an average. Say what was left out
  and why.
- Never type benchmark numbers by hand. The script writes them.
- Run the benchmarks one after another on an idle machine. Repeat a run whose
  vanilla column is far off the table in `README.md`.
- x86-64 numbers come from real hardware. Take a machine with low load, and name
  its exact CPU in `README.md` and `update_readme.py`, never its host name. Ask for the host if unknown.
- `tests/perf/x86.sh` (Rosetta) is for quick checks only. It needs
  `container system start`; stop the service afterwards if it was not running.

## Rules for the C code

- Compressed output stays byte-identical to vanilla. `verify.sh` proves it.
- Every SIMD kernel keeps a C version and works without SIMD.
- Measure on arm64 and x86-64. A gain on one must not cost the other.
