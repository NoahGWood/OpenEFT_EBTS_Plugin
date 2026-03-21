#!/usr/bin/env bash
set -euo pipefail


FILES=$(git ls-files \
  'openeft-ebts-plugin/src/**/*.cpp' \
  'openeft-ebts-plugin/include/**/*.h' \
  'openeft-ebts-plugin/tests/**/*.cpp' \
)

if [ -z "$FILES" ]; then
  echo "No files to format."
  exit 0
fi

clang-format -i $FILES
