#!/usr/bin/env python3
"""Rewrites the headline, the bars and the benchmark tables in README.md.

Uses the results of the last full runs of compare.sh and remote.sh, one
folder under bin/ for each machine in PLATFORMS.
"""

import pathlib
import statistics
import sys

import compare

HERE = pathlib.Path(__file__).resolve().parent
README = HERE.parent.parent / "README.md"
BEGIN = "<!-- benchmark:begin (tests/perf/update_readme.py) -->\n"
END = "<!-- benchmark:end -->\n"
HEADLINE_BEGIN = "<!-- headline:begin (tests/perf/update_readme.py) -->\n"
HEADLINE_END = "<!-- headline:end -->\n"
SUMMARY_BEGIN = "<!-- summary:begin (tests/perf/update_readme.py) -->\n"
SUMMARY_END = "<!-- summary:end -->\n"
# (folder under bin/, the exact CPU of the machine the numbers come from)
PLATFORMS = [
    ("apple-m4", "Apple M4"),
    ("intel-xeon-e3-1270-v6", "Intel Xeon E3-1270 v6"),
    ("intel-xeon-gold-6346", "Intel Xeon Gold 6346"),
    ("amd-epyc-9254", "AMD EPYC 9254"),
]
MODES = [("c", "Packing"), ("d", "Unpacking")]
# The jobs shown as bars.
SUMMARY = [
    ("c", 11, "Pack at level 11: as small as possible (default of the command line tool)"),
    ("c", 5, "Pack at level 5: fairly small and fairly quick"),
    ("c", 1, "Pack at level 1: be quick, size matters less"),
    ("d", 5, "Unpack files made with level 5"),
    ("d", 11, "Unpack files made with level 11"),
]
BAR = 25


def load(folder):
  """Returns {(mode, level): (vanilla MB/s, new MB/s)}."""
  path = HERE / "bin" / folder / "compare.txt"
  text = path.read_text()
  if "differing outputs: 0\n" not in text:
    sys.exit(f"{path}: output differs from vanilla, or not a full run")
  rows = {}
  for line in text.splitlines():
    p = line.split()
    if len(p) == 4 and p[0] in ("c", "d"):
      rows[p[0], int(p[1])] = (float(p[2]), float(p[3]))
  if sorted(rows) != sorted(compare.JOBS):
    sys.exit(f"{path}: not a full run")
  return rows


def percent(old, new):
  return (new / old - 1) * 100


def gain(value):
  value = round(value)
  return "%+d %%" % value if value else "0 %"


def gains(mode, title, results):
  """How much faster than the original, every level on every machine."""
  names = [name for _, name in PLATFORMS]
  lines = ["| %s | " % title + " | ".join(names) + " |",
           "|---" + "|--:" * len(names) + "|"]
  columns = [[percent(*rows[mode, level]) for level in compare.LEVELS]
             for rows in results]
  for i, level in enumerate(compare.LEVELS):
    lines.append("| Level %d | " % level +
                 " | ".join(gain(c[i]) for c in columns) + " |")
  for label, pick in (("in the middle", statistics.median),
                      ("least", min), ("most", max)):
    lines.append("| **%s** | " % label +
                 " | ".join("**%s**" % gain(pick(c)) for c in columns) + " |")
  return "\n".join(lines) + "\n"


def headline(results):
  """The smallest and the largest gain over all levels and machines."""
  parts = []
  for mode, verb in (("c", "Packs"), ("d", "unpacks")):
    values = [round(percent(*rows[mode, level]))
              for rows in results for level in compare.LEVELS]
    parts.append("%s %d to %d %% faster" % (verb, min(values), max(values)))
  return "**%s. Same files, byte for byte.**\n" % ", ".join(parts)


def summary(results):
  """Bars: how long a job takes that takes the original 100 seconds."""
  names = ["original"] + ["new, " + name for _, name in PLATFORMS]
  width = max(len(name) for name in names)
  blocks = []
  for mode, level, title in SUMMARY:
    seconds = [100] + [100 / (1 + percent(*rows[mode, level]) / 100)
                       for rows in results]
    lines = [title]
    for name, value in zip(names, seconds):
      bar = "█" * round(value * BAR / 100)
      lines.append("  %-*s %-*s %3d s" % (width, name, BAR, bar, round(value)))
    blocks.append("\n".join(lines))
  return "```text\n" + "\n\n".join(blocks) + "\n```\n"


def replace(text, begin, end, body):
  if text.count(begin) != 1 or text.count(end) != 1:
    sys.exit(f"README.md: expected one {begin.strip()} block")
  head, rest = text.split(begin)
  return head + begin + body + end + rest.split(end)[1]


def main():
  results = [load(folder) for folder, _ in PLATFORMS]
  text = README.read_text()
  tables = [gains(mode, title, results) for mode, title in MODES]
  text = replace(text, HEADLINE_BEGIN, HEADLINE_END, headline(results))
  text = replace(text, SUMMARY_BEGIN, SUMMARY_END, summary(results))
  README.write_text(replace(text, BEGIN, END, "\n".join(tables)))


if __name__ == "__main__":
  main()
