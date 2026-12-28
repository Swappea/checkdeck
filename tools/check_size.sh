#!/bin/bash
# No file with C++ over 400 lines: one that long does more than one thing. (How long and how
# tangled a function may be is in .clang-tidy.)
cd "$(dirname "$0")/.." || exit 1
bad=0
while IFS= read -r -d "" f; do
  lines=$(awk 'END { print NR }' "$f")
  if [ "$lines" -gt 400 ]; then
    echo "$f has $lines lines, more than 400: split it by what its parts do"
    bad=1
  fi
done < <(find src tests -type f \( -name '*.h' -o -name '*.cpp' \) -print0)
exit $bad
