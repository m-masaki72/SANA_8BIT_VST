#!/bin/bash
# テストが比べる記録ファイルを作り直し、変わったファイルを出す（意図した変更のあとに使う。差分を見てからコミット）。
# 使い方: bash scripts/update.sh golden|schema|icon ...
#   golden  音の記録 Tests/golden/*.txt（音を変えたとき）
#   schema  schema/*.json・schema/system_prompt.txt・Tests/ai_eval/bases（プリセットの項目や AI のプロンプトを変えたとき）
#   icon    アプリのアイコン Resources/icon/sana_icon.png（キャラの絵を変えたとき）
set -uo pipefail
cd "$(dirname "$0")/.."

[ $# -gt 0 ] || { echo "usage: $0 golden|schema|icon ..."; exit 1; }
status=0
for what in "$@"; do
  case "$what" in
    golden) env=SANA_UPDATE_GOLDEN; category=Golden; paths="Tests/golden" ;;
    schema) env=SANA_UPDATE_SCHEMA; category=""; paths="schema Tests/ai_eval/bases" ;;
    icon) env=SANA_UPDATE_ICON; category=GUI; paths="Resources/icon" ;;
    *) echo "unknown: $what"; exit 1 ;;
  esac
  echo "== $what"
  env "$env=1" bash scripts/test.sh $category || status=1
  # shellcheck disable=SC2086
  changed=$(git status --short $paths)
  if [ -n "$changed" ]; then echo "$changed"; else echo "(no change)"; fi
done
exit $status
