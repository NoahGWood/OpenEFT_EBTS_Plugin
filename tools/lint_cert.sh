#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build}"


FILES=$(git ls-files \
  'openeft-ebts-plugin/src/**/*.cpp' \
  'openeft-ebts-plugin/include/**/*.h' \
  'openeft-ebts-plugin/tests/**/*.cpp' \
)

clang-tidy-14 \
  --use-color \
  -p="$BUILD_DIR" \
  -warnings-as-errors='*' \
  $FILES
