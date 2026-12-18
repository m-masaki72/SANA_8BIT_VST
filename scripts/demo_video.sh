#!/bin/bash
# 紹介動画（AI で音を作るところ、約 1 分）を作る。
#   1. scripts/demo/narration.py: 解説の字幕と声（日本語は VOICEVOX の四国めたん）と、場面ごとの長さ
#   2. Tests/DemoVideo.cpp（テストの Demo）: 本物の画面のコマと音、場面と見せたい所の記録（timeline）
#   3. scripts/demo/compose.py: ズーム・枠・字幕・締めの絵、演奏と声を混ぜて MP4 と表紙
# 使い方: bash scripts/demo_video.sh [ja|en ...]（既定: ja en）
#   日本語の声には VOICEVOX（http://127.0.0.1:50021）が要る。動いていなければ VOICEVOX_ENGINE（既定: 標準の場所）を起動する
#   AI の答えは build/demo/answer_<lang>.json に保存して使い回す（消すと本物のサーバーに聞き直す。1 回 約 $0.01）
#   最後に選ぶ案: SANA_DEMO_PICK=1..3（既定 1）
#   SANA_DEMO_STORY=tweet: Twitter 用の約 35 秒（日本語だけ、伴奏つき）。build/demo_tweet/sana_tweet_ja.mp4
#   出来上がり: site/media/demo_<lang>.mp4, poster_<lang>.jpg、見直し用のコマ build/demo/chk_<lang>_*.png
set -uo pipefail
cd "$(dirname "$0")/.."

langs=("$@")
[ ${#langs[@]} -eq 0 ] && langs=(ja en)
story="${SANA_DEMO_STORY:-}"
[ "$story" = tweet ] && langs=(ja)
VOICEVOX="${VOICEVOX_ENGINE:-$LOCALAPPDATA/Programs/VOICEVOX/vv-engine/run.exe}"
mkdir -p build/demo build/demo_tweet site/media
PY="${PYTHON:-python3}"  # numpy と PIL が入っているもの（scoop の python には無い）

voicevox_up() { curl -s -o /dev/null -m 3 http://127.0.0.1:50021/version; }

for lang in "${langs[@]}"; do
  if [ "$lang" = ja ] && ! voicevox_up; then
    [ -x "$VOICEVOX" ] || { echo "VOICEVOX not running and not found: $VOICEVOX"; exit 1; }
    echo "starting VOICEVOX..."
    "$VOICEVOX" --host 127.0.0.1 --port 50021 > build/voicevox.log 2>&1 &
    for _ in $(seq 60); do voicevox_up && break; sleep 2; done
    voicevox_up || { echo "VOICEVOX did not start (build/voicevox.log)"; exit 1; }
  fi
done

if ! bash scripts/build.sh SANA_8bit_Tests > build/demo_build.log 2>&1; then
  grep -E "error" build/demo_build.log | head -20
  echo "build failed (build/demo_build.log)"
  exit 1
fi

dir="$(pwd)/build/demo"
[ "$story" = tweet ] && dir="$(pwd)/build/demo_tweet"
# 署名の合言葉は表示しない
secret=""
if [ -f server/.dev.vars ]; then
  secret="$(sed -n 's/^SANA_APP_SECRET=//p' server/.dev.vars | tr -d '\r\n ')"
fi

render() {
  SANA_DEMO_DIR="$dir" SANA_DEMO_LANG="$1" SANA_DEMO_SECRET="$secret" \
    ./build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe Demo > "build/demo_$1.log" 2>&1
}

for lang in "${langs[@]}"; do
  # 字幕に案の名前を入れるので、答えがまだ無ければ一度描いて答えをもらう
  if [ ! -f "$dir/answer_$lang.json" ]; then
    "$PY" -X utf8 scripts/demo/narration.py "$dir" "$lang" || exit 1
    render "$lang"
  fi
  "$PY" -X utf8 scripts/demo/narration.py "$dir" "$lang" || exit 1
  if ! render "$lang"; then
    grep -E "FAIL|!!!|demo frames" "build/demo_$lang.log" | head -20
    echo "render failed ($lang, build/demo_$lang.log)"
    exit 1
  fi
  grep "demo frames" "build/demo_$lang.log"
  out="site/media/demo_$lang.mp4"
  [ "$story" = tweet ] && out="$dir/sana_tweet_$lang.mp4"
  "$PY" -X utf8 scripts/demo/compose.py "$dir" "$lang" "$out" \
    Resources/fonts/MPLUS1p-Bold.ttf Resources/icon/sana_icon.png || exit 1
  ls -la "$out"
  echo "check frames: $dir/chk_${lang}_*.png"
done
