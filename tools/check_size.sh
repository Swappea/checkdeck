#!/bin/bash
# No file with C++ over 400 lines: one that long does more than one thing. (How long and how
# tangled a function may be is in .clang-tidy.) Those from before this rule are listed here with
# the most they may have: lower the number when one gets shorter, never raise it.
cd "$(dirname "$0")/.." || exit 1
declare -A before=([src/xplane/plugin.cpp]=1905 [src/Checklist.cpp]=460 [tests/tests.cpp]=710)
bad=0
for f in $(git ls-files --cached --others --exclude-standard "src/*.h" "src/*.cpp" "tests/*.h" "tests/*.cpp"); do
  [ -f "$f" ] || continue
  lines=$(awk 'END { print NR }' "$f")
  most=${before[$f]:-400}
  if [ "$lines" -gt "$most" ]; then
    echo "$f has $lines lines, more than $most: split it by what its parts do"
    bad=1
  fi
done
exit $bad
