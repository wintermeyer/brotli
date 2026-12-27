#!/bin/bash
# Runs verify.sh as x86-64 Linux on a Mac with Apple silicon.
# Needs https://github.com/apple/container and a started service
# (container system start).
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
exec container run --rm --arch amd64 --rosetta -c 8 -m 8G -v "$ROOT:/w" \
    docker.io/library/gcc:14 bash -c \
    "git config --global --add safe.directory '*'; exec bash /w/tests/perf/verify.sh"
