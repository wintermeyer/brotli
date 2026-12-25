#!/bin/bash
# Runs compare.sh, web.sh, zstd.sh or verify.sh on a Linux machine, for the working tree:
#   tests/perf/remote.sh user@host compare.sh
# Needs ssh access, git, gcc and python3 there. Uses a temporary directory, that
# is removed afterwards. The benchmark is pinned to the least busy core; results
# go to tests/perf/bin/remote-<machine>.
set -euo pipefail
HOST=$1
SCRIPT=$2
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
case $SCRIPT in compare.sh | web.sh | zstd.sh | verify.sh) ;; *) echo "unknown: $SCRIPT"; exit 1 ;; esac

remote() { ssh -o BatchMode=yes "$HOST" "$@"; }
DIR=$(remote 'mktemp -d /tmp/brotli-bench.XXXXXX')
case $DIR in /tmp/brotli-bench.??????) ;; *) echo "bad directory: $DIR"; exit 1 ;; esac
trap 'remote "rm -rf $DIR"' EXIT

COPYFILE_DISABLE=1 tar -C "$ROOT" --exclude tests/perf/bin -czf - . |
    remote "tar -C $DIR -xzf - 2> /dev/null"
if [ "$SCRIPT" = web.sh ] || [ "$SCRIPT" = zstd.sh ]; then
  # Run the script locally first, it downloads the page, or the source of zstd.
  remote "mkdir -p $DIR/tests/perf/bin/web $DIR/tests/perf/bin/zstd"
  scp -q "$HERE/bin/web/nytimes.html" "$HOST:$DIR/tests/perf/bin/web/"
fi
if [ "$SCRIPT" = zstd.sh ]; then
  scp -q "$HERE"/bin/zstd/*.tar.gz "$HOST:$DIR/tests/perf/bin/zstd/"
fi
remote "uptime; lscpu | grep 'Model name'"
if [ "$SCRIPT" = verify.sh ]; then
  remote "cd $DIR && nice -n 10 bash tests/perf/verify.sh 2>&1"
else
  remote "cd $DIR && cpu=\$(python3 tests/perf/idle_core.py) &&
      echo \"pinned to CPU \$cpu\" &&
      taskset -c \$cpu bash tests/perf/$SCRIPT 2>&1" | grep -v '^\(base\|new\) '
  OUT=$HERE/bin/remote-$(remote uname -m)
  mkdir -p "$OUT"
  remote "cat $DIR/tests/perf/bin/Linux-*/${SCRIPT%.sh}.txt" > "$OUT/${SCRIPT%.sh}.txt"
fi
remote uptime
