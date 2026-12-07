#!/usr/bin/env bash
# macOS インストーラー（署名なし .pkg）を作る。pkgbuild で部品ごとの pkg を作り、productbuild で1つにまとめる
#   使い方: bash installer/macos/build_pkg.sh <dist ディレクトリ> <バージョン> <出力ディレクトリ>
#   dist は CI の Package ステップの構成（VST3/ AU/ Standalone/ WAVE_FORM_SAMPLES/ LICENSE README.md）
# 部品（インストーラーの「カスタマイズ」で選べる）:
#   VST3       → /Library/Audio/Plug-Ins/VST3
#   AU         → /Library/Audio/Plug-Ins/Components（入れた後に AU のキャッシュを更新する）
#   Standalone → /Applications
#   共通（必須）→ /Library/Application Support/SANA_8bit_VST（波形サンプル・LICENSE・README・uninstall.sh）
set -euo pipefail

DIST="$1"
VERSION="$2"
OUT="$3"
NAME=SANA_8bit_VST
ID_PREFIX=com.MasakiMori.SANA
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# 部品 pkg を1つ作る: component <id接尾辞> <配置先> <ステージ> [scripts ディレクトリ]
component() {
  local suffix="$1" location="$2" stage="$3" scripts="${4:-}"
  local plist="$WORK/$suffix.plist"
  # 既定ではバンドルが「移動可能」扱いになり、別の場所にある同じ ID のバンドルを上書きしに行くので無効にする
  pkgbuild --analyze --root "$stage" "$plist"
  local i=0
  while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" > /dev/null 2>&1; do
    # キーが無いエントリもあるので Delete（失敗は無視）→ Add で必ず false にする
    /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$plist" > /dev/null 2>&1 || true
    /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$plist"
    i=$((i + 1))
  done
  local args=(--root "$stage" --install-location "$location" --identifier "$ID_PREFIX.$suffix"
              --version "$VERSION" --ownership recommended)
  if [ "$i" -gt 0 ]; then args+=(--component-plist "$plist"); fi
  if [ -n "$scripts" ]; then args+=(--scripts "$scripts"); fi
  pkgbuild "${args[@]}" "$WORK/pkgs/$suffix.pkg"
}

stage() {  # stage <名前> <コピー元...>: ステージ用ディレクトリに ditto でコピー（属性・リンクを保つ）
  local dir="$WORK/stage/$1"; shift
  mkdir -p "$dir"
  for src in "$@"; do ditto "$src" "$dir/$(basename "$src")"; done
  echo "$dir"
}

mkdir -p "$WORK/pkgs" "$WORK/resources" "$OUT"

component vst3 /Library/Audio/Plug-Ins/VST3 "$(stage vst3 "$DIST/VST3/$NAME.vst3")"
component au /Library/Audio/Plug-Ins/Components "$(stage au "$DIST/AU/$NAME.component")" "$HERE/scripts/au"
component standalone /Applications "$(stage standalone "$DIST/Standalone/$NAME.app")"
component resources "/Library/Application Support/$NAME" \
  "$(stage resources "$DIST/WAVE_FORM_SAMPLES" "$DIST/LICENSE" "$DIST/THIRD_PARTY_NOTICES.txt" "$DIST/README.md" "$HERE/uninstall.sh")"

cp "$DIST/LICENSE" "$WORK/resources/LICENSE.txt"
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"

PKG="$OUT/$NAME-$VERSION-macOS-Universal.pkg"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
  --resources "$WORK/resources" "$PKG"
echo "built: $PKG"
