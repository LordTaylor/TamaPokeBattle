#!/bin/bash
# Keep Arduino's flat sketch layout while grouping sources by feature in Git.
set -euo pipefail
out="${1:?Usage: bash tools/stage_sketch.sh path/to/empty/TamaPoke}"
mkdir -p "$out"
root="$(cd "$(dirname "$0")/.." && pwd)"
for file in "$root"/firmware/TamaPoke.ino "$root"/firmware/*/*.{h,cpp,def}; do
  [[ -f "$file" ]] || continue
  dest="$out/${file##*/}"
  if [[ -e "$dest" ]]; then
    echo "Duplicate sketch file: $dest" >&2
    exit 1
  fi
  cp "$file" "$dest"
done
