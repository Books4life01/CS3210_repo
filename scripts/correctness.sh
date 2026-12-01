#!/bin/sh
#
# Run the public Gradescope smoke test inside the course Docker environment.
set -u

SCRIPT_DIR="$(cd "$(dirname "$0")" > /dev/null 2>&1 && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BASE_REF="${CORRECTNESS_BASE_REF:-}"
BASELINE_DIR="${CORRECTNESS_BASELINE_DIR:-}"
CPUS="1"
TIMEOUT="300"
NO_BUILD="0"
KEEP_LOG="0"
STRICT_SCOPE="0"

usage() {
  cat <<USAGE
Usage: sh ./scripts/correctness.sh [options]

Builds xv6 in Release mode, boots to the shell, and checks the output of
echo correctness-ok. Request a permitted-file check with a baseline option
or --strict-scope.

Options:
  --base-ref REF        Starter Git commit/ref (default: origin/student-side).
  --baseline-dir DIR    Clean copy of the original MiniLab starter.
  --strict-scope        Fail if a clean MiniLab baseline is unavailable.
  --cpus N             Run xv6 with N CPUs. Default: 1.
  --timeout N          Seconds to wait for each shell response. Default: 300.
  --no-build           Reuse the existing build directory.
  --keep-log           Keep the temporary run log even when the check passes.
  -h, --help           Show this help.
USAGE
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --base-ref)
      BASE_REF="${2:-}"
      shift 2
      ;;
    --base-ref=*)
      BASE_REF="${1#--base-ref=}"
      shift
      ;;
    --baseline-dir)
      BASELINE_DIR="${2:-}"
      shift 2
      ;;
    --baseline-dir=*)
      BASELINE_DIR="${1#--baseline-dir=}"
      shift
      ;;
    --strict-scope)
      STRICT_SCOPE="1"
      shift
      ;;
    --cpus)
      CPUS="${2:-}"
      shift 2
      ;;
    --cpus=*)
      CPUS="${1#--cpus=}"
      shift
      ;;
    --timeout)
      TIMEOUT="${2:-}"
      shift 2
      ;;
    --timeout=*)
      TIMEOUT="${1#--timeout=}"
      shift
      ;;
    --no-build)
      NO_BUILD="1"
      shift
      ;;
    --keep-log)
      KEEP_LOG="1"
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      usage
      exit 1
      ;;
  esac
done

case "$CPUS" in
  ''|*[!0-9]*|0) echo "--cpus must be a positive integer" >&2; exit 1 ;;
esac
case "$TIMEOUT" in
  ''|*[!0-9]*|0) echo "--timeout must be a positive integer" >&2; exit 1 ;;
esac

failures=0

pass() {
  echo "PASS: $1"
}

fail() {
  echo "FAIL: $1" >&2
  failures=$((failures + 1))
}

note() {
  echo "NOTE: $1"
}

is_permitted_change() {
  case "$1" in
    kernel/src/proc.c|kernel/include/proc.h|kernel/src/trap.c|\
    kernel/src/sched*.c|kernel/include/sched*.h|include/sched.h|\
    kernel/Sources.cmake|kernel/include/defs.h|include/syscall.h|\
    kernel/src/syscall.c|kernel/src/sysproc.c|user/include/user.h|\
    user/asm/usys.S|DESIGN.md|model.txt|report.pdf|commits.txt)
      return 0
      ;;
  esac
  return 1
}

is_ignored_scope_file() {
  case "$1" in
    .git/*|build/*|__pycache__/*|*/__pycache__/*|\
    .DS_Store|*/.DS_Store|submission.zip|compile_commands.json)
      return 0
      ;;
  esac
  return 1
}

check_required_tree() {
  for path in \
    CMakeLists.txt \
    bootblock \
    include \
    kernel \
    tools \
    user \
    scripts/docker.sh \
    scripts/xv6-qemu
  do
    if [ -e "$ROOT_DIR/$path" ]; then
      pass "$path exists"
    else
      fail "$path is missing"
    fi
  done
}

find_scope_files() {
  find . \( -path './.git' -o -path './build' -o -name '__pycache__' \) -prune -o \
    \( -type f -o -type l \) -print | sed 's#^\./##' | LC_ALL=C sort
}

check_changed_files() {
  changed_files="$1"
  found_disallowed="0"

  if [ -z "$changed_files" ]; then
    pass "permitted-file scope check found no changed source files"
    return
  fi

  while IFS= read -r file; do
    [ -z "$file" ] && continue
    is_ignored_scope_file "$file" && continue
    if is_permitted_change "$file"; then
      :
    else
      fail "disallowed modified file: $file"
      found_disallowed="1"
    fi
  done <<FILES
$changed_files
FILES

  if [ "$found_disallowed" = "0" ]; then
    pass "all changed files are within the permitted scheduler scope"
  fi
}

check_scope_against_baseline_dir() {
  baseline="$1"

  if [ ! -d "$baseline" ]; then
    fail "baseline directory '$baseline' is not available"
    return
  fi

  baseline="$(cd "$baseline" && pwd)"
  tmpdir="$(mktemp -d "${TMPDIR:-/tmp}/llm-minilab-scope.XXXXXX")"
  (cd "$ROOT_DIR" && find_scope_files) > "$tmpdir/current"
  (cd "$baseline" && find_scope_files) > "$tmpdir/baseline"

  LC_ALL=C comm -13 "$tmpdir/baseline" "$tmpdir/current" > "$tmpdir/added"
  LC_ALL=C comm -23 "$tmpdir/baseline" "$tmpdir/current" > "$tmpdir/deleted"
  LC_ALL=C comm -12 "$tmpdir/baseline" "$tmpdir/current" > "$tmpdir/common"
  : > "$tmpdir/modified"

  while IFS= read -r file; do
    [ -z "$file" ] && continue
    if [ -L "$baseline/$file" ] || [ -L "$ROOT_DIR/$file" ] ||
       ! cmp -s "$baseline/$file" "$ROOT_DIR/$file"; then
      echo "$file" >> "$tmpdir/modified"
    fi
  done < "$tmpdir/common"

  changed_files="$(LC_ALL=C sort -u "$tmpdir/added" "$tmpdir/deleted" "$tmpdir/modified")"
  rm -rf "$tmpdir"
  check_changed_files "$changed_files"
}

check_scope() {
  ref="$BASE_REF"

  if [ -n "$BASELINE_DIR" ]; then
    check_scope_against_baseline_dir "$BASELINE_DIR"
    return
  fi

  if ! git -C "$ROOT_DIR" rev-parse --is-inside-work-tree > /dev/null 2>&1; then
    if [ "$STRICT_SCOPE" = "1" ]; then
      fail "scope checking requires --baseline-dir outside a Git checkout"
    else
      note "scope check skipped: supply a clean MiniLab starter with --baseline-dir"
    fi
    return
  fi

  if [ -z "$ref" ]; then
    if git -C "$ROOT_DIR" rev-parse --verify refs/remotes/origin/student-side > /dev/null 2>&1; then
      ref="refs/remotes/origin/student-side"
    else
      if [ "$STRICT_SCOPE" = "1" ]; then
        fail "scope checking requires --base-ref or --baseline-dir (no origin/student-side ref)"
      else
        note "scope check skipped: no origin/student-side ref; fetch origin student-side or supply --base-ref or --baseline-dir"
      fi
      return
    fi
  fi

  if ! git -C "$ROOT_DIR" cat-file -e "$ref^{commit}" > /dev/null 2>&1; then
    fail "baseline commit '$ref' is not available"
    return
  fi

  # No rename detection: moving a protected file must also report its deletion.
  if ! tracked="$(git -C "$ROOT_DIR" diff --no-renames --name-only "$ref" -- .)"; then
    fail "could not compare tracked files against '$ref'"
    return
  fi
  if ! untracked="$(git -C "$ROOT_DIR" ls-files --others --exclude-standard)"; then
    fail "could not list newly added files"
    return
  fi
  changed_files="$(printf '%s\n%s\n' "$tracked" "$untracked" | LC_ALL=C sort -u)"
  check_changed_files "$changed_files"
}

require_docker_environment() {
  if [ -f /.dockerenv ]; then
    return
  fi
  if [ -r /proc/1/cgroup ] && grep -Eq 'docker|containerd|kubepods' /proc/1/cgroup; then
    return
  fi

  echo "ERROR: scripts/correctness.sh must be run inside the xv6 Docker container." >&2
  echo "From the project root, first run: sh ./scripts/docker.sh" >&2
  echo "Then inside Docker, run: sh ./scripts/correctness.sh" >&2
  exit 1
}

require_docker_environment
check_required_tree
if [ "$STRICT_SCOPE" = "1" ] || [ -n "$BASE_REF" ] || [ -n "$BASELINE_DIR" ]; then
  check_scope
fi

if [ "$failures" -ne 0 ]; then
  echo "Correctness checks failed before running xv6." >&2
  exit 1
fi

LOG_FILE="$(mktemp "${TMPDIR:-/tmp}/llm-minilab-correctness.XXXXXX")"

echo "Building and booting xv6 for the public correctness gate. Log: $LOG_FILE"
(
  set -eu
  if [ "$NO_BUILD" != "1" ]; then
    rm -rf "$ROOT_DIR/build"
    mkdir -p "$ROOT_DIR/build"
    cd "$ROOT_DIR/build"
    cmake .. -DCMAKE_BUILD_TYPE=Release
    make -j2
  else
    cd "$ROOT_DIR/build"
  fi

  echo "Running xv6 boot smoke test"
  python3 - "$CPUS" "$TIMEOUT" <<'PY'
import os
import re
import select
import signal
import subprocess
import sys
import time


def expect(proc, pending, pattern, description, timeout):
    failure = re.compile(rb"panic:|trap [^\r\n]* err")
    deadline = time.monotonic() + timeout
    while True:
        match = pattern.search(pending)
        crash = failure.search(pending)
        if crash and (not match or crash.start() < match.start()):
            raise RuntimeError(f"xv6 crashed while waiting for {description}")
        if match:
            return pending[match.end():]

        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([proc.stdout], [], [], remaining)[0]:
            raise RuntimeError(f"timed out waiting for {description}")
        output = os.read(proc.stdout.fileno(), 4096)
        if not output:
            raise RuntimeError(f"QEMU exited while waiting for {description}")
        sys.stdout.buffer.write(output)
        sys.stdout.buffer.flush()
        pending += output


cpus, seconds = sys.argv[1:]
timeout = int(seconds)
proc = subprocess.Popen(
    ["bash", "./xv6-qemu", "--num-cpus", cpus],
    stdin=subprocess.PIPE, stdout=subprocess.PIPE,
    stderr=subprocess.STDOUT, start_new_session=True,
)
try:
    pending = expect(proc, b"", re.compile(rb"init: starting sh"), "xv6 to start its shell", timeout)
    pending = expect(proc, pending, re.compile(rb"\$ "), "the shell prompt", timeout)
    proc.stdin.write(b"echo correctness-ok\n")
    proc.stdin.flush()
    pending = expect(
        proc, pending, re.compile(rb"echo correctness-ok\r?\n"),
        "the shell to echo the command", timeout,
    )
    expect(
        proc, pending, re.compile(rb"(?m)^correctness-ok\r?\n"),
        "the command output", timeout,
    )
except (OSError, RuntimeError) as error:
    sys.exit(f"FAIL: {error}")
finally:
    if proc.poll() is None:
        try:
            proc.stdin.write(b"\x01x")
            proc.stdin.flush()
            proc.wait(timeout=5)
        except (OSError, subprocess.TimeoutExpired):
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()
PY
) > "$LOG_FILE" 2>&1
run_status="$?"

cat "$LOG_FILE"

if [ "$run_status" -eq 0 ]; then
  pass "xv6 built, booted, and printed correctness-ok"
  if [ "$KEEP_LOG" = "0" ]; then
    rm -f "$LOG_FILE"
  fi
  exit 0
fi

echo "Correctness checks failed. Log kept at: $LOG_FILE" >&2
exit 1
