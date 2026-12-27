#!/usr/bin/env python3
"""Measures vanilla brotli against this repository and writes compare.txt.

  compare.py <vanilla-c-dir> <new-c-dir> <corpus-dir> [out-dir]

Each c-dir is the c/ folder of a brotli source tree, the corpus is a folder
with the 12 files of the Silesia corpus. Builds both libraries and bench.c
with cc -O3 into out-dir (default: bin/<cpu> next to this file), then runs
every job in JOBS: every level, first packing, then unpacking. Run it on an
idle machine.
"""

import pathlib
import platform
import re
import statistics
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
LEVELS = range(0, 12)


# (mode, level): "c" packs, "d" unpacks what that level packed.
JOBS = [(mode, level) for mode in "cd" for level in LEVELS]


def starts(mode, level):
  """Process starts per job, the median counts. Packing at the slow levels
  runs for minutes, which steadies them enough for two."""
  return 2 if mode == "c" and level >= 10 else 4


TOTAL = re.compile(r"TOTAL\s+([\d.]+)\s+([\d.]+)\s+differing (\d+)")


def run(*args):
  return subprocess.run([str(a) for a in args], check=True,
                        capture_output=True, text=True).stdout


def build(c, out):
  sources = [f for d in ("common", "dec", "enc")
             for f in sorted((c / d).glob("*.c"))]
  run("cc", "-O3", "-DNDEBUG", "-fPIC", "-shared", "-w", "-I", c, "-I",
      c / "include",
      *sources, "-lm", "-o", out)


def cpu():
  """The CPU as its maker names it, without the decoration."""
  if platform.system() == "Darwin":
    name = run("sysctl", "-n", "machdep.cpu.brand_string")
  else:
    name = re.search(r"model name\s*:\s*(.+)",
                     pathlib.Path("/proc/cpuinfo").read_text())[1]
  name = re.sub(r"\((R|TM)\)|\bCPU\b|\bProcessor\b|\b\d+-Core\b|@.*", " ",
                name)
  return " ".join(name.split())


def folder(name):
  return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


def main():
  if len(sys.argv) < 4:
    sys.exit(__doc__)
  vanilla, new, corpus = (pathlib.Path(a).resolve() for a in sys.argv[1:4])
  name = cpu()
  out = (pathlib.Path(sys.argv[4]) if len(sys.argv) > 4 else
         HERE / "bin" / folder(name)).resolve()
  packed = out / "packed"
  packed.mkdir(parents=True, exist_ok=True)
  files = sorted(f for f in corpus.iterdir() if not f.name.startswith("."))
  if len(files) != 12:
    sys.exit(f"{corpus}: expected the 12 Silesia files, found {len(files)}")
  libs = [out / "vanilla.so", out / "new.so"]
  build(vanilla, libs[0])
  build(new, libs[1])
  run("cc", "-O2", "-I", new / "include", HERE / "bench.c", "-o",
      out / "bench", "-ldl")
  lines = ["# cpu: " + name,
           "# compiler: " + run("cc", "--version").splitlines()[0]]
  details = []
  differing = 0
  for mode, level in JOBS:
    speeds = ([], [])
    for start in range(starts(mode, level)):
      order = (1, 0) if start % 2 else (0, 1)  # who goes first takes turns
      try:
        text = run(out / "bench", libs[order[0]], libs[order[1]], mode, level,
                   packed, *files)
      except subprocess.CalledProcessError as e:
        text = e.stdout
      m = TOTAL.search(text)
      if not m:
        sys.exit(f"bench failed at {mode} {level}")
      differing += int(m[3])
      speeds[order[0]].append(float(m[1]))
      speeds[order[1]].append(float(m[2]))
      details.append("# first: %s\n%s" % (libs[order[0]].stem, text))
    lines.append("%s %d %.2f %.2f" % (mode, level,
                                      statistics.median(speeds[0]),
                                      statistics.median(speeds[1])))
    print(lines[-1], flush=True)
  lines.append(f"differing outputs: {differing}")
  print(lines[-1])
  (out / "details.txt").write_text("".join(details))
  (out / "compare.txt").write_text("\n".join(lines) + "\n")
  (out / "folder.txt").write_text(folder(name) + "\n")


if __name__ == "__main__":
  main()
