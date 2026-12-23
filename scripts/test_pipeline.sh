#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
# 101 and 230 overlap; 230 has capacity 1.
out=$(printf '1001\n101\n1001\n230\n1002\n230\n1003\n230\n1001\n101\n0\n' | timeout 25 bash scripts/run.sh)
printf '%s\n' "$out"
for status in REGISTERED CONFLICT WAITLISTED ERROR; do
  printf '%s\n' "$out" | grep -q "Status: $status" || { echo "Missing $status" >&2; exit 1; }
done
echo 'Pipeline test: PASS'
