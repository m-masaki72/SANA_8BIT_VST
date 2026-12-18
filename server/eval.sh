#!/bin/bash
# AI の評価（Tests/ai_eval）を本物の Claude API で回す。料金がかかる（48 件 1 回でおよそ $0.5）。
# キーは server/.dev.vars の ANTHROPIC_API_KEY から読む（表示しない）。署名は見ないので SANA_APP_SECRET は使わない。
# 使い方: bash server/eval.sh   （絞り込み等は環境変数: EVAL_FILTER / EVAL_RUNS / EVAL_MODEL / EVAL_EFFORT）
set -euo pipefail
cd "$(dirname "$0")"

key="$(sed -n 's/^ANTHROPIC_API_KEY=//p' .dev.vars 2>/dev/null | tr -d '\r\n ')"
[ -n "$key" ] || { echo "server/.dev.vars に ANTHROPIC_API_KEY がありません" >&2; exit 1; }
[ -d node_modules ] || npm ci
ANTHROPIC_API_KEY="$key" npm run eval
