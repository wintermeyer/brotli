#!/usr/bin/env python3
"""Rewrites the benchmark table in README.md.

Uses results of the last full runs of compare.sh (on an Apple silicon Mac) and
"remote.sh <host> compare.sh" (on x86-64 Linux).
"""

import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
README = HERE.parent.parent / "README.md"
BEGIN = "<!-- benchmark:begin (tests/perf/update_readme.py) -->\n"
END = "<!-- benchmark:end -->\n"
ROW = re.compile(r"^([ed]) q(\d+)\s+([\d.]+)\s+([\d.]+)\s+([+-][\d.]+)%")
EXPECTED = [("e", q) for q in range(12)] + [("d", q) for q in (1, 5, 9, 11)]


def load(platform):
  path = HERE / "bin" / platform / "compare.txt"
  text = path.read_text()
  if "differing outputs: 0" not in text:
    sys.exit(f"{path}: compressed output differs from vanilla")
  rows = {}
  for line in text.splitlines():
    m = ROW.match(line)
    if m:
      rows[m[1], int(m[2])] = (float(m[3]), float(m[4]), float(m[5]))
  if sorted(rows) != sorted(EXPECTED):
    sys.exit(f"{path}: not a full run")
  return rows


def speed(x):
  return f"{x:,.0f}" if x >= 100 else f"{x:.1f}" if x >= 10 else f"{x:.2f}"


def table(mode, title, arm, x86):
  out = [
      f"| {title} | arm64 vanilla | arm64 this repo | gain "
      "| x86-64 vanilla | x86-64 this repo | gain |",
      "|---|--:|--:|--:|--:|--:|--:|",
  ]
  for key in EXPECTED:
    if key[0] == mode:
      cells = [
          f"{speed(old)} | {speed(new)} | **{gain:+.0f} %**"
          for old, new, gain in (arm[key], x86[key])
      ]
      out.append(f"| q{key[1]} | " + " | ".join(cells) + " |")
  return "\n".join(out) + "\n"


def main():
  arm = load("Darwin-arm64")
  x86 = load("remote-x86_64")
  block = (
      BEGIN
      + table("e", "Compression", arm, x86) + "\n"
      + table("d", "Decompression of", arm, x86)
      + END
  )
  text = README.read_text()
  if text.count(BEGIN) != 1 or text.count(END) != 1:
    sys.exit("README.md: markers not found")
  head, rest = text.split(BEGIN)
  README.write_text(head + block + rest.split(END)[1])


if __name__ == "__main__":
  main()
