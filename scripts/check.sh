#!/bin/bash
# コミット前の確認をまとめて行う: C++ のビルドとテスト、clang の警告（Windows では WSL があれば）、サーバーの型チェックとテスト。
# 使い方: bash scripts/check.sh [テストのカテゴリ]   （DSP / Parameters / GUI / Processor / Golden / Performance）
set -euo pipefail
cd "$(dirname "$0")/.."

bash scripts/build.sh SANA_8bit_Tests
tests=build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests
[ -f "$tests.exe" ] && tests="$tests.exe"
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
if ! "$tests" "$@" > "$log" 2>&1; then
  grep -E "FAIL|!!!" "$log" | head -40
  tail -1 "$log"
  exit 1
fi
tail -1 "$log"

if command -v wsl > /dev/null 2>&1; then
  echo "== clang (WSL)"
  drive="$(pwd -W | cut -c1 | tr 'A-Z' 'a-z')"
  repo="/mnt/$drive$(pwd -W | cut -c3-)"
  warnings="$(MSYS_NO_PATHCONV=1 wsl -e bash "$repo/scripts/clang_check.sh")"
  if [ -n "$warnings" ]; then
    echo "$warnings"
    exit 1
  fi
  echo "no warnings"
fi

echo "== server"
cd server
[ -d node_modules ] || npm ci
npm run typecheck > /dev/null
if ! npx vitest run > "$log" 2>&1; then
  tail -40 "$log"
  exit 1
fi
grep -E "Tests +[0-9]" "$log"
echo "all checks passed"
