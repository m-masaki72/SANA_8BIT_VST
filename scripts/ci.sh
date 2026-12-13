#!/bin/bash
# GitHub Actions でビルドと検証（単体テスト・pluginval / auval）を回し、終わるまで待って結果をまとめる。
# 使い方: bash scripts/ci.sh [ブランチ（既定: 今のブランチ）] [--installer]
#   リリースの下書きは ./release.sh vX.Y.Z（docs/RELEASE_V3.md）
set -euo pipefail
cd "$(dirname "$0")/.."

ref="$(git rev-parse --abbrev-ref HEAD)"
installer=false
for arg in "$@"; do
  case "$arg" in
    --installer) installer=true ;;
    *) ref="$arg" ;;
  esac
done

git fetch -q origin "$ref"
if [ "$(git rev-parse "origin/$ref")" != "$(git rev-parse "$ref" 2>/dev/null || true)" ]; then
  echo "warning: $ref の手元と origin が違います（CI は origin の $ref を使う）" >&2
fi

out="$(gh workflow run build.yml --ref "$ref" -f build_windows=true -f build_macos=true -f validate=true \
  -f build_installer="$installer" 2>&1)"
id="$(echo "$out" | grep -oE 'actions/runs/[0-9]+' | head -1 | cut -d/ -f3 || true)"
if [ -z "$id" ]; then
  sleep 5
  id="$(gh run list --workflow build.yml --branch "$ref" --limit 1 --json databaseId --jq '.[0].databaseId')"
fi
echo "run: $id  https://github.com/$(gh repo view --json nameWithOwner --jq .nameWithOwner)/actions/runs/$id"

# gh の案内文（stderr）は毎回同じなので捨てる
while [ "$(gh run view "$id" --json status --jq .status 2>/dev/null)" != "completed" ]; do
  sleep 60
done
gh run view "$id" --json conclusion,jobs --jq '.conclusion, (.jobs[] | "  " + .name + ": " + .conclusion)' 2>/dev/null
if [ "$(gh run view "$id" --json conclusion --jq .conclusion 2>/dev/null)" = "success" ]; then
  gh run view "$id" --log 2>/dev/null | grep -oE "Total: [0-9]+ test cases.*" | head -4 || true
  exit 0
fi
# 失敗したジョブのログから、落ちたテストとコンパイルエラーだけを出す
gh run view "$id" --log-failed 2>/dev/null | grep -E "Total: [0-9]+ test cases|\[FAIL\]|!!!|error C|error:" | cut -c1-300 | head -30 || true
exit 1
