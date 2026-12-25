#!/bin/bash
# Runs compare.sh or verify.sh as x86-64 Linux on a Mac with Apple silicon:
#   tests/perf/x86.sh compare.sh
# Needs https://github.com/apple/container and a started service
# (container system start). Code is translated by Rosetta, so absolute numbers
# say little about real x86-64 hardware.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VARS=""
for v in M QE QD T BASE; do
  if [ -n "${!v:-}" ]; then VARS="$VARS export $v='${!v}';"; fi
done
exec container run --rm --arch amd64 --rosetta -c 8 -m 8G -v "$ROOT:/w" \
    docker.io/library/gcc:14 bash -c \
    "$VARS git config --global --add safe.directory '*'; exec bash /w/tests/perf/$1"
