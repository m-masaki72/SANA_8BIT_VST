#!/usr/bin/env bash
# 配布ページ（site/）を gh-pages ブランチへ出す。履歴は普通のコミットで積む（force push しない）。
# 初回は gh-pages を作り、GitHub Pages を gh-pages / ルートで有効にする。
# 使い方: bash scripts/pages.sh
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$(pwd)
REPO=$(gh repo view --json nameWithOwner -q .nameWithOwner)
WT="$ROOT/build/gh-pages"

[ -f site/index.html ] || { echo "site/index.html がありません"; exit 1; }
# ページの文字だけに絞ったフォントを作り直す（文章を変えて増えた字も入るように）
python3 scripts/site_fonts.py . > /dev/null || { echo "フォントの作り直しに失敗しました（fontTools が要ります）"; exit 1; }
for lang in ja en; do
  [ -f "site/media/demo_$lang.mp4" ] || echo "注意: site/media/demo_$lang.mp4 がありません（bash scripts/demo_video.sh $lang）"
done

git fetch -q origin gh-pages 2>/dev/null || true
git worktree remove --force "$WT" 2>/dev/null || true
rm -rf "$WT"
if git rev-parse -q --verify origin/gh-pages >/dev/null; then
  git worktree add -q -B gh-pages "$WT" origin/gh-pages
else
  git worktree add -q --detach "$WT"
  git -C "$WT" checkout -q --orphan gh-pages
  git -C "$WT" rm -rfq . >/dev/null
fi

# 中身を site/ と同じにする（.git だけ残す）
find "$WT" -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
cp -r site/. "$WT/"
touch "$WT/.nojekyll"

git -C "$WT" add -A
if git -C "$WT" diff --cached --quiet; then
  echo "変更なし"
else
  git -C "$WT" commit -qm "pages: $(git rev-parse --short HEAD) の site/ を公開"
  git -C "$WT" push -q origin gh-pages
  echo "gh-pages を更新しました"
fi
git worktree remove --force "$WT"

# Pages を有効にする（済みなら何もしない）
if ! gh api "repos/$REPO/pages" >/dev/null 2>&1; then
  gh api -X POST "repos/$REPO/pages" -f "source[branch]=gh-pages" -f "source[path]=/" >/dev/null
  echo "GitHub Pages を有効にしました"
fi
URL=$(gh api "repos/$REPO/pages" -q .html_url)
echo "ページ: $URL（反映まで 1〜2 分）"
