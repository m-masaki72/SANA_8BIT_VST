#!/bin/bash
# README と配布ページの画面写真を撮り直す（GUI のテストで全画面を撮り、使う 2 枚をコピーする）。
# 使い方: bash scripts/screenshots.sh
#   全部の写真: build/shots/（隅々までの見直し用）
#   README: ScreenShot/SANA_V3.png（英語・波形）, ScreenShot/SANA_V3_ja.png（日本語・エフェクト）
#   配布ページ: site/media/screen_en.png, site/media/screen_ja.png（同じ絵）
set -uo pipefail
cd "$(dirname "$0")/.."

dir="$(pwd)/build/shots"
rm -rf "$dir"
SANA_SCREENSHOT_ALL=1 bash scripts/test.sh GUI --shots "$dir" > /dev/null || { echo "GUI tests failed (build/test_run.log)"; exit 1; }

copy() {
  [ -f "$dir/$1" ] || { echo "missing: $dir/$1"; exit 1; }
  for target in "${@:2}"; do
    mkdir -p "$(dirname "$target")"
    cp "$dir/$1" "$target.tmp" && mv "$target.tmp" "$target"
  done
}
copy full_1x_wave.png ScreenShot/SANA_V3.png site/media/screen_en.png
copy full_ja_1x_effects.png ScreenShot/SANA_V3_ja.png site/media/screen_ja.png
echo "all shots: $dir ($(ls "$dir" | wc -l) files)"
git status --short ScreenShot site/media/screen_*.png
