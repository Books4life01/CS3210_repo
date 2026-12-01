#!/bin/sh
# Package the MiniLab source and design writeup without build products or Git.
set -eu
SCRIPT_DIR="$(cd "$(dirname "$0")" > /dev/null 2>&1 && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
OUT="$ROOT_DIR/submission.zip"
BASE_REF="${SUBMISSION_BASE_REF:-}"
STAGING="$(mktemp -d "${TMPDIR:-/tmp}/minilab-submit.XXXXXX")"
trap 'rm -rf "$STAGING"' EXIT HUP INT TERM

cd "$ROOT_DIR"
for path in bootblock include kernel tools user scripts CMakeLists.txt README README.md DESIGN.md .gitignore; do
  [ -e "$path" ] || { echo "Missing required submission path: $path" >&2; exit 1; }
  cp -R "$path" "$STAGING/"
done
if [ -f report.pdf ]; then
  cp report.pdf "$STAGING/"
fi
if [ -f model.txt ]; then
  cp model.txt "$STAGING/"
else
  touch "$STAGING/model.txt"
fi

if git rev-parse --is-inside-work-tree > /dev/null 2>&1; then
  if [ -z "$BASE_REF" ] && git rev-parse --verify refs/remotes/origin/student-side > /dev/null 2>&1; then
    BASE_REF=refs/remotes/origin/student-side
  fi
  if [ -n "$BASE_REF" ]; then
    git log "$BASE_REF..HEAD" > "$STAGING/commits.txt"
  else
    # Do not export inherited staff history when a release baseline is absent.
    printf '%s\n' 'No student-release Git baseline was configured.' > "$STAGING/commits.txt"
  fi
else
  printf '%s\n' 'Git history was unavailable when this archive was created.' > "$STAGING/commits.txt"
fi

# Source directories can accumulate generated files during local work.
find "$STAGING" -type d -name __pycache__ -prune -exec rm -rf {} +
find "$STAGING" -type f \( -name '*.o' -o -name '*.pyc' -o -name '*.img' -o -name '.DS_Store' \) -delete
rm -f "$OUT"
(cd "$STAGING" && zip -qr "$OUT" .)
echo "Created $OUT"
