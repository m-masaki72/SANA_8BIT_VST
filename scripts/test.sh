#!/bin/bash
# テストだけをビルドして回し、失敗と合計だけを出す（ふだんの確認用。コミット前は scripts/check.sh）。
# 使い方: bash scripts/test.sh [分類（DSP / Parameters / GUI / Processor / Golden / Performance）] [--shots 保存先]
#   --shots を付けると GUI のテストが画面の PNG（screen_wave.png など、1920 px 幅）をその場所に書く
set -uo pipefail
cd "$(dirname "$0")/.."

category=""
shots=""
while [ $# -gt 0 ]; do
  case "$1" in
    --shots) shots="$2"; shift ;;
    *) category="$1" ;;
  esac
  shift
done

if ! bash scripts/build.sh SANA_8bit_Tests > build/test_build.log 2>&1; then
  grep -E "error|warning C" build/test_build.log | head -20
  echo "build failed (build/test_build.log)"
  exit 1
fi
grep -E "warning C" build/test_build.log | head -10

if [ -n "$shots" ]; then
  mkdir -p "$shots"
  export SANA_SCREENSHOT_DIR="$shots"
fi
build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe $category > build/test_run.log 2>&1
status=$?
grep -E "^\[FAIL|!!!|Total" build/test_run.log | head -30
[ -n "$shots" ] && ls "$shots"
exit $status
