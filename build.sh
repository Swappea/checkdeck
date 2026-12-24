#!/bin/bash
# Builds the plugin and runs its tests. On Windows: from Git Bash or MSYS2, with
# MSYS2's MinGW-w64 in C:/msys64. The result is build/CheckDeck, ready to copy.
set -e
cd "$(dirname "$0")"
[ -d /c/msys64/mingw64/bin ] && export PATH="/c/msys64/mingw64/bin:$PATH"
cmake -S . -B build -G Ninja "$@"
cmake --build build
build/checkdeck_tests
cp -r com.checkdeck.efb README.md build/CheckDeck/ 2>/dev/null || true
