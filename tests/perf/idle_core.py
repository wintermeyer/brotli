#!/usr/bin/env python3
"""Prints number of the CPU, whose core (all its threads) is the least busy."""

import time


def sample():
  result = {}
  with open("/proc/stat") as f:
    for line in f:
      name, *values = line.split()
      if name.startswith("cpu") and name != "cpu":
        ticks = [int(v) for v in values[:8]]
        result[int(name[3:])] = (sum(ticks), ticks[3] + ticks[4])
  return result


before = sample()
time.sleep(5)
after = sample()
cores = {}
for cpu, (total, idle) in after.items():
  path = f"/sys/devices/system/cpu/cpu{cpu}/topology/thread_siblings_list"
  with open(path) as f:
    core = f.read().strip()
  elapsed = max(total - before[cpu][0], 1)
  busy = 1 - (idle - before[cpu][1]) / elapsed
  cores.setdefault(core, []).append((cpu, busy))
print(min(cores.values(), key=lambda c: sum(b for _, b in c))[0][0])
