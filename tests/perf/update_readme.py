#!/usr/bin/env python3
"""Rewrites the summary and the benchmark tables in README.md.

Uses results of the last full runs of compare.sh, web.sh and zstd.sh, on an Apple
silicon Mac, and on x86-64 Linux by "remote.sh <host> compare.sh" and so on.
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
WEB_BEGIN = "<!-- web:begin (tests/perf/update_readme.py) -->\n"
WEB_END = "<!-- web:end -->\n"
SIZE_BEGIN = "<!-- size:begin (tests/perf/update_readme.py) -->\n"
SIZE_END = "<!-- size:end -->\n"
RANGE_BEGIN = "<!-- range:begin (tests/perf/update_readme.py) -->\n"
RANGE_END = "<!-- range:end -->\n"
ZSTD_BEGIN = "<!-- zstd:begin (tests/perf/update_readme.py) -->\n"
ZSTD_END = "<!-- zstd:end -->\n"
ZSTD_ROW = re.compile(
    r"^(brotli-base|brotli-new|zstd) (\d+)\s+(files|page)\s+([\d.]+)%"
    r"\s+([\d.]+)\s+([\d.]+)$")
WEB_ROW = re.compile(
    r"^([ed]) q(\d+)\s+(\d+)\s+([\d.]+)\s+([\d.]+)\s+([+-][\d.]+)%\s+(\d+)$")
WEB_JOBS = [("e", 1), ("e", 5), ("e", 6), ("e", 11), ("d", 11)]
# Everyday words for some of the rows.
JOBS = [
    (("e", 11), "Level 11 (default): make files as small as possible"),
    (("e", 5), "Level 5: balanced, fairly small and fairly quick"),
    (("e", 1), "Level 1: be quick, size matters less"),
    (("d", 11), "Unpack files (made with level 11)"),
]
ROW = re.compile(r"^([ed]) q(\d+)\s+([\d.]+)\s+([\d.]+)\s+([+-][\d.]+)%"
                 r"\s+([+-][\d.]+)% \.\. ([+-][\d.]+)%")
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
      rows[m[1], int(m[2])] = tuple(float(m[i]) for i in range(3, 8))
  if sorted(rows) != sorted(EXPECTED):
    sys.exit(f"{path}: not a full run")
  return rows


def load_web(platform):
  """Returns {(mode, level): {size: (old, new, gain, packed size)}}."""
  path = HERE / "bin" / platform / "web.txt"
  text = path.read_text()
  if "differing outputs: 0" not in text:
    sys.exit(f"{path}: compressed output differs from vanilla")
  rows = {}
  for line in text.splitlines():
    m = WEB_ROW.match(line)
    if m:
      rows.setdefault((m[1], int(m[2])), {})[int(m[3])] = (
          float(m[4]), float(m[5]), float(m[6]), int(m[7]))
  if sorted(rows) != sorted(WEB_JOBS):
    sys.exit(f"{path}: not a full run")
  return rows


def web(arm, x86):
  """Real durations for the whole page."""
  def ms(size, rate):
    x = size / rate / 1000
    return f"{x:,.0f} ms" if x >= 100 else f"{x:.1f} ms"

  out = [
      "| | Size | Apple M4 original | Apple M4 new | time saved "
      "| Xeon 6346 original | Xeon 6346 new | time saved |",
      "|---|--:|--:|--:|--:|--:|--:|--:|",
  ]
  for key in WEB_JOBS:
    size = max(arm[key])
    name = f"Pack, level {key[1]}" if key[0] == "e" else "Unpack (level 11)"
    result = arm[key][size][3] if key[0] == "e" else size
    cells = [name, f"{result / 1000:,.0f} KB"]
    for rows in (arm, x86):
      old, new, _, _ = rows[key][size]
      cells += [ms(size, old), ms(size, new), f"**{100 - 100 * old / new:.0f} %**"]
    out.append("| " + " | ".join(cells) + " |")
  return "\n".join(out) + "\n"


def sizes(arm, x86):
  jobs = [("e", 1), ("e", 5), ("e", 11), ("d", 11)]
  names = ["level 1", "level 5", "level 11", "unpack"]
  out = [
      "| Size | " + " | ".join(
          f"{cpu} {n}" for cpu in ("M4", "Xeon") for n in names) + " |",
      "|--:|" + "--:|" * 8,
  ]
  for size in sorted(arm["e", 1]):
    whole = size == max(arm["e", 1])
    label = f"{size / 1024:,.0f} KiB" + (" (all)" if whole else "")
    cells = [f"{rows[job][size][2]:+.0f} %" for rows in (arm, x86) for job in jobs]
    out.append(f"| {label} | " + " | ".join(cells) + " |")
  return "\n".join(out) + "\n"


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
      old, new = rows[key][:2]
      bars.append((name, round(100 * old / new)))
    for name, seconds in bars:
      lines.append(f"  {name:<34} {'█' * round(seconds / 4):<25}  {seconds:>3} s")
    lines.append("")
  return "```text\n" + "\n".join(lines[:-1]) + "\n```\n"


def spread(arm, x86):
  """The least and the greatest gain of a single file."""
  low = min(row[3] for rows in (arm, x86) for row in rows.values())
  high = max(row[4] for rows in (arm, x86) for row in rows.values())
  return f"single files range from {low:+.0f} % to {high:+.0f} %.\n"


def load_zstd(platform):
  """Returns {(set, compressor, level): (size in percent, pack, unpack)}."""
  path = HERE / "bin" / platform / "zstd.txt"
  rows = {}
  for line in path.read_text().splitlines():
    m = ZSTD_ROW.match(line)
    if m:
      rows[m[3], m[1], int(m[2])] = (float(m[4]), float(m[5]), float(m[6]))
  levels = {key[2] for key in rows if key[1] == "brotli-new"}
  if levels != set(range(12)):
    sys.exit(f"{path}: not a full run")
  return rows


def zstd_match(rows, data, size):
  """The fastest level of zstd, that packs at least as small, to a tenth of a
  percent as the table shows it."""
  fits = [(row[1], key[2]) for key, row in rows.items()
          if key[:2] == (data, "zstd") and round(row[0], 1) <= round(size, 1)]
  return max(fits)[1] if fits else None


def zstd_table(data, arm, x86):
  out = [
      "| Brotli | Size | zstd as small | M4 vanilla | M4 new | M4 zstd "
      "| Xeon vanilla | Xeon new | Xeon zstd |",
      "|---|--:|---|--:|--:|--:|--:|--:|--:|",
  ]
  for q in range(12):
    size = arm[data, "brotli-new", q][0]
    for rows in (arm, x86):
      if rows[data, "brotli-new", q][0] != size:
        sys.exit("zstd.txt: sizes differ between machines")
      if rows[data, "brotli-base", q][0] != size:
        sys.exit("zstd.txt: sizes differ from vanilla")
    level = zstd_match(arm, data, size)
    if level != zstd_match(x86, data, size):
      level = None if level is None else min(level, zstd_match(x86, data, size))
    cells = []
    for rows in (arm, x86):
      old = rows[data, "brotli-base", q][1]
      new = rows[data, "brotli-new", q][1]
      other = rows[data, "zstd", level][1] if level is not None else None
      cells.append(speed(old))
      if other is None:
        cells += [f"**{speed(new)}**", "–"]
      elif new >= other:
        cells += [f"**{speed(new)}**", speed(other)]
      else:
        cells += [speed(new), f"**{speed(other)}**"]
    match = "none" if level is None else (
        f"level {level} ({arm[data, 'zstd', level][0]:.1f} %)")
    out.append(f"| q{q} | {size:.1f} % | {match} | " + " | ".join(cells) + " |")
  return "\n".join(out) + "\n"


def zstd_unpack(arm, x86):
  out = [
      "| Unpacking | M4 vanilla | M4 new | M4 zstd "
      "| Xeon vanilla | Xeon new | Xeon zstd |",
      "|---|--:|--:|--:|--:|--:|--:|",
  ]
  for data, name in (("files", "The 6 files"), ("page", "The web page")):
    cells = []
    for rows in (arm, x86):
      for kind in ("brotli-base", "brotli-new", "zstd"):
        values = [row[2] for key, row in rows.items() if key[:2] == (data, kind)]
        cells.append(f"{speed(min(values))} to {speed(max(values))}")
    out.append(f"| {name} | " + " | ".join(cells) + " |")
  return "\n".join(out) + "\n"


def duration(seconds):
  if seconds < 10:
    return f"{seconds:.1f} s"
  if seconds < 60:
    return f"{seconds:.0f} s"
  return f"{int(seconds // 60)} min {int(seconds % 60):02d} s"


# Title, data, level of Brotli, column of the speed (1 pack, 2 unpack).
ZSTD_CASES = [
    ("Ordinary files, packed quickly", "files", 1, 1),
    ("Ordinary files, packed to a medium size", "files", 5, 1),
    ("A web page, packed quickly", "page", 1, 1),
    ("A web page, packed small", "page", 5, 1),
    ("Smallest size, whatever it takes (ordinary files)", "files", 11, 1),
    ("Unpacking the web page that was packed small", "page", 5, 2),
]


def zstd_summary(arm, x86):
  """One gigabyte on the server: bars are time, at the same packed size."""
  lines = []
  for title, data, q, column in ZSTD_CASES:
    size = x86[data, "brotli-new", q][0]
    level = zstd_match(x86, data, size)
    verdicts = []
    for rows in (x86, arm):
      other = level if level is not None else 22
      new = rows[data, "brotli-new", q][column]
      old = rows[data, "brotli-base", q][column]
      z = rows[data, "zstd", other][column]
      if level is None:
        verdicts.append(("Brotli", None))
      else:
        verdicts.append(("Brotli", new / z) if new > z else ("zstd", z / new))
        # The text of README.md says, that the new code changes no winner.
        if (old > z) != (new > z):
          sys.exit(f"{title}: the winner is not the one of vanilla anymore")
    if verdicts[0][0] != verdicts[1][0]:
      sys.exit(f"{title}: the winner depends on the machine")
    other = level if level is not None else 22
    bars = [
        (f"Brotli q{q}, original", x86[data, "brotli-base", q]),
        (f"Brotli q{q}, new", x86[data, "brotli-new", q]),
        (f"zstd level {other}", x86[data, "zstd", other]),
    ]
    longest = max(1000 / row[column] for _, row in bars)
    lines.append(title)
    for name, row in bars:
      seconds = 1000 / row[column]
      bar = "█" * max(1, round(25 * seconds / longest))
      lines.append(f"  {name:<21} {bar:<25} {duration(seconds):>12}"
                   f"   {row[0]:.1f} % of the size")
    winner, factor = verdicts[0]
    if factor is None:
      slower = bars[2][1][column] / bars[1][1][column]
      lines.append("  => Brotli wins on size, zstd cannot pack this small. "
                   f"It takes {slower:.1f} times as long")
    else:
      lines.append(f"  => {winner} wins: {factor:.1f} times as fast at the same size")
    lines.append("")
  return "```text\n" + "\n".join(lines[:-1]) + "\n```\n"


def zstd(arm, x86):
  return (zstd_summary(arm, x86)
          + "\n<details>\n<summary>All levels on both machines</summary>\n\n"
          "For every level of Brotli the fastest level of zstd that packs at "
          "least as\nsmall. The faster one is bold.\n\n" + zstd_tables(arm, x86)
          + "\n</details>\n")


def zstd_tables(arm, x86):
  return ("The 6 files, packing in MB/s:\n\n" + zstd_table("files", arm, x86)
          + "\nThe web page, packing in MB/s:\n\n"
          + zstd_table("page", arm, x86)
          + "\nUnpacking in MB/s, slowest to fastest level:\n\n"
          + zstd_unpack(arm, x86))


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
          for old, new, gain, _, _ in (arm[key], x86[key])
      ]
      out.append(f"| q{key[1]} | " + " | ".join(cells) + " |")
  return "\n".join(out) + "\n"


def main():
  arm = load("Darwin-arm64")
  x86 = load("remote-x86_64")
  arm_web = load_web("Darwin-arm64")
  x86_web = load_web("remote-x86_64")
  text = README.read_text()
  text = replace(text, WEB_BEGIN, WEB_END, web(arm_web, x86_web))
  text = replace(text, SIZE_BEGIN, SIZE_END, sizes(arm_web, x86_web))
  text = replace(text, RANGE_BEGIN, RANGE_END, spread(arm, x86))
  text = replace(text, ZSTD_BEGIN, ZSTD_END,
                 zstd(load_zstd("Darwin-arm64"), load_zstd("remote-x86_64")))
  text = replace(text, SUMMARY_BEGIN, SUMMARY_END, summary(arm, x86))
  text = replace(
      text, BEGIN, END,
      table("e", "Compression", arm, x86) + "\n"
      + table("d", "Decompression of", arm, x86))
  README.write_text(text)


if __name__ == "__main__":
  main()
