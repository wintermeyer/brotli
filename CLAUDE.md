# Brotli, faster

Fork of `google/brotli` with a faster C encoder and decoder. Vanilla is commit
`eb91887`.

## Keep README.md current

- Update `README.md` in the same commit as the change that outdates it. Do it
  automatically, without being asked.
- The benchmark on top of `README.md` always shows vanilla against the current
  code. Renew it after every change under `c/` that can affect speed:

  ```
  tests/perf/verify.sh && tests/perf/x86.sh verify.sh
  tests/perf/compare.sh
  tests/perf/x86.sh compare.sh
  tests/perf/update_readme.py
  ```

- Never type benchmark numbers by hand. The script writes them.
- Run the benchmarks one after another on an idle machine. Repeat a run whose
  vanilla column is far off the table in `README.md`.
- `x86.sh` needs a started service: `container system start`. Stop it afterwards
  if it was not running before.
- Keep the note that x86-64 numbers come from Rosetta until they are measured
  on real hardware.

## Rules for the C code

- Compressed output stays byte-identical to vanilla. `verify.sh` proves it.
- Every SIMD kernel keeps a C version and works without SIMD.
- Measure on arm64 and x86-64. A gain on one must not cost the other.
