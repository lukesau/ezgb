#!/bin/sh
# Builds source/rtccal.c for this machine and runs its checks.
set -e
cd "$(dirname "$0")"
out="${TMPDIR:-/tmp}/test-rtccal.$$"
cc -Wall -Wextra -o "$out" test-rtccal.c
"$out"
rm -f "$out"
