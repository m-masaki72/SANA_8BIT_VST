#!/bin/bash
# AI サーバーの公開・更新（Git Bash / macOS / Linux）。何度実行してもよい。
#   1. 型チェックとテスト
#   2. server/.dev.vars の ANTHROPIC_API_KEY と SANA_APP_SECRET を Cloudflare に登録する
#      （SANA_APP_SECRET がなければ作って .dev.vars に足す。同じ値を GitHub の secret にも入れる。CI のビルドが埋め込む）
#   3. npm run deploy
# 秘密の値は画面に出さない。前提: `npx wrangler login` と `gh auth login` が済んでいること。
# 使い方: bash server/publish.sh [--no-secrets]   （--no-secrets: コードだけ更新）
set -euo pipefail
cd "$(dirname "$0")"

VARS=.dev.vars
value() { sed -n "s/^$1=//p" "$VARS" | tr -d '\r\n '; }

[ -f "$VARS" ] || { echo "server/.dev.vars がありません（ANTHROPIC_API_KEY=... を書いてください）" >&2; exit 1; }
[ -n "$(value ANTHROPIC_API_KEY)" ] || { echo "server/.dev.vars に ANTHROPIC_API_KEY がありません" >&2; exit 1; }

[ -d node_modules ] || npm ci
npm run typecheck
npx vitest run

if [ "${1:-}" != "--no-secrets" ]; then
  if [ -z "$(value SANA_APP_SECRET)" ]; then
    # 最後の行に改行がなくても別の行になるように
    [ -z "$(tail -c1 "$VARS")" ] || echo >> "$VARS"
    echo "SANA_APP_SECRET=$(openssl rand -hex 32)" >> "$VARS"
    echo "署名の合言葉を作って server/.dev.vars に足しました"
  fi
  printf '%s' "$(value ANTHROPIC_API_KEY)" | npx wrangler secret put ANTHROPIC_API_KEY
  printf '%s' "$(value SANA_APP_SECRET)" | npx wrangler secret put SANA_APP_SECRET
  printf '%s' "$(value SANA_APP_SECRET)" | gh secret set SANA_APP_SECRET
fi

npm run deploy
