#!/bin/sh
# Build and run the single public MiniLab workload inside the course container.
set -eu

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
CPUS=1
NO_BUILD=0
HEADLESS=0
TIMEOUT=900
LOG=""

usage() {
  cat <<USAGE
Usage: sh ./scripts/workload.sh [options]

Runs the public mixed workload using the student scheduler. Implement
setscheduler before running it. Timing is collected by the applications.

Options:
  --OTHER         Explicitly select the student policy (also the default).
  --cpus N        Virtual CPUs. Default: 1.
  --no-build      Reuse build/.
  --headless      Save a log and quit QEMU when the workload finishes.
  --log FILE      Headless log. Default: build/workload-OTHER.log.
  --timeout SECS  Headless timeout. Default: 900.
  -h, --help      Show this help.
USAGE
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --OTHER) shift ;;
    --cpus|--log|--timeout)
      [ "$#" -ge 2 ] || { usage >&2; exit 1; }
      case "$1" in
        --cpus) CPUS="$2" ;;
        --log) LOG="$2" ;;
        --timeout) TIMEOUT="$2" ;;
      esac
      shift 2 ;;
    --no-build) NO_BUILD=1; shift ;;
    --headless) HEADLESS=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown option: $1 (only SCHED_OTHER is supported)." >&2; usage >&2; exit 1 ;;
  esac
done
case "$CPUS" in ''|*[!0-9]*|0) echo "--cpus must be positive" >&2; exit 1 ;; esac
case "$TIMEOUT" in ''|*[!0-9]*|0) echo "--timeout must be positive" >&2; exit 1 ;; esac
case "$LOG" in ''|/*) ;; *) LOG="$(pwd)/$LOG" ;; esac

if [ ! -f /.dockerenv ] && ! { [ -r /proc/1/cgroup ] && grep -Eq 'docker|containerd|kubepods' /proc/1/cgroup; }; then
  echo "Run this script inside the course container: sh ./scripts/docker.sh" >&2
  exit 1
fi

if [ "$NO_BUILD" != 1 ]; then
  mkdir -p "$ROOT_DIR/build"
  cd "$ROOT_DIR/build"
  cmake .. -DCMAKE_BUILD_TYPE=Debug
  make -j2
else
  cd "$ROOT_DIR/build"
fi

if [ "$HEADLESS" = 1 ]; then
  LOG="${LOG:-$ROOT_DIR/build/workload-OTHER.log}"
  mkdir -p "$(dirname "$LOG")"
  echo "Running public workload (timeout ${TIMEOUT}s). Log: $LOG"
  # Bound the entire run and stop the emulator if the workload stalls.
  python3 -B - "$CPUS" "$TIMEOUT" "$LOG" "$SCRIPT_DIR" <<'PY'
import os
import re
import select
import signal
import subprocess
import sys
import time
from pathlib import Path

cpus, timeout, log, scripts = sys.argv[1:]
sys.path.insert(0, scripts)
from stats import parse, print_summary

# QEMU's monitor is controlled through stdin. Wait for the shell before sending
# the command and for a complete workload before requesting a clean shutdown.
proc = subprocess.Popen(["./xv6-qemu", "--num-cpus", cpus],
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                        stderr=subprocess.STDOUT, start_new_session=True)
output = bytearray()
sent = False
finished = False
status = 1
errors = re.compile(
    rb"BENCHFAIL [^\r\n]+\r?\n|panic:|fork failed|fork error|pipe error|read error|write error|"
    rb"wait failed|exec .* failed|compress:|compression/decompression mismatch|"
    rb"compressed size is greater|Error opening file|overshot|trap .* err",
    re.IGNORECASE,
)
finished_line = re.compile(rb"(?m)^student_scheduler mixed total time ticks: \d+\r?\n")
deadline = time.monotonic() + int(timeout)
try:
    while time.monotonic() < deadline:
        ready, _, _ = select.select([proc.stdout], [], [], 0.25)
        if ready:
            chunk = os.read(proc.stdout.fileno(), 4096)
            if not chunk:
                break
            output.extend(chunk)
            if not sent and b"init: starting sh" in output and b"$ " in output:
                proc.stdin.write(b"workload\n")
                proc.stdin.flush()
                sent = True
            if errors.search(output):
                break
            if finished_line.search(output):
                finished = True
                proc.stdin.write(b"\x01x")
                proc.stdin.flush()
                break
    if finished:
        tail, _ = proc.communicate(timeout=5)
        output.extend(tail)
        status = 0 if proc.returncode == 0 else 1
    else:
        print("Public workload failed or timed out.", file=sys.stderr)
except (OSError, subprocess.TimeoutExpired) as exc:
    print(f"Public workload failed: {exc}", file=sys.stderr)
finally:
    if proc.poll() is None:
        os.killpg(proc.pid, signal.SIGKILL)
        tail, _ = proc.communicate()
        output.extend(tail)
Path(log).write_bytes(output)
sys.stdout.buffer.write(output)
if errors.search(output):
    status = 1
if status == 0:
    try:
        print_summary(parse(output.decode(errors="replace")))
    except (ValueError, KeyError) as exc:
        print(f"Invalid public workload log: {exc}", file=sys.stderr)
        status = 1
raise SystemExit(status)
PY
  exit
fi

echo "Running the public workload. Quit QEMU with Ctrl-a then x."
(sleep 4; printf 'workload\n'; cat) | ./xv6-qemu --num-cpus "$CPUS"
