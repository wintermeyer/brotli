#!/usr/bin/env python3
"""Rewrites the summary and the benchmark tables in README.md.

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
SUMMARY_BEGIN = "<!-- summary:begin (tests/perf/update_readme.py) -->\n"
SUMMARY_END = "<!-- summary:end -->\n"
# Everyday words for some of the rows.
JOBS = [
    (("e", 11), "Level 11 (default): make files as small as possible"),
    (("e", 5), "Level 5: balanced, fairly small and fairly quick"),
    (("e", 1), "Level 1: be quick, size matters less"),
    (("d", 11), "Unpack files (made with level 11)"),
]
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


def summary(arm, x86):
  """The same work, that takes vanilla 100 seconds, so that
  seconds are percents too."""
  lines = []
  for key, job in JOBS:
    lines.append(job)
    bars = [("original", 100)]
    for name, rows in (
        ("new, Mac (Apple M4)", arm),
        ("new, server (Intel Xeon Gold 6346)", x86),
    ):
      old, new, _ = rows[key]
      bars.append((name, round(100 * old / new)))
    for name, seconds in bars:
      lines.append(f"  {name:<34} {'█' * round(seconds / 4):<25}  {seconds:>3} s")
    lines.append("")
  return "```text\n" + "\n".join(lines[:-1]) + "\n```\n"


def replace(text, begin, end, body):
  if text.count(begin) != 1 or text.count(end) != 1:
    sys.exit("README.md: markers not found")
  head, rest = text.split(begin)
  return head + begin + body + end + rest.split(end)[1]


def table(mode, title, arm, x86):
  out = [
      f"| {title} | Apple M4 vanilla | Apple M4 this repo | gain "
      "| Xeon 6346 vanilla | Xeon 6346 this repo | gain |",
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
  text = README.read_text()
  text = replace(text, SUMMARY_BEGIN, SUMMARY_END, summary(arm, x86))
  text = replace(
      text, BEGIN, END,
      table("e", "Compression", arm, x86) + "\n"
      + table("d", "Decompression of", arm, x86))
  README.write_text(text)


if __name__ == "__main__":
  main()
