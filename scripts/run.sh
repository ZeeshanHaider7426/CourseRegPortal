#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
# Only one instance may own these fixed FIFO paths.
exec 9>/tmp/course-regportal.lock
flock -n 9 || { echo 'Another pipeline is running' >&2; exit 1; }
mkdir -p /tmp/regportal
for f in registration_request allocation_result clash_result allocation_ack; do
  path="/tmp/regportal/$f.fifo"
  if [ -e "$path" ] || [ -L "$path" ]; then
    [ -p "$path" ] || { echo "Not a FIFO: $path" >&2; exit 1; }
    rm -- "$path"
  fi
done
pids=()
cleanup() {
  for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
  for pid in "${pids[@]}"; do wait "$pid" 2>/dev/null || true; done
  for f in registration_request allocation_result clash_result allocation_ack; do
    rm -f -- "/tmp/regportal/$f.fifo"
  done
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
./build/checker & pids+=("$!")
./build/allocator & pids+=("$!")
./build/portal app/data/courses.csv app/data/students.csv
