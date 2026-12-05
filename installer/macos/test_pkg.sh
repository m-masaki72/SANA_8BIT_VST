#!/usr/bin/env bash
# macOS インストーラー（.pkg）の結合テスト（CI の macos ランナーで sudo を使って実行する）
#   使い方: bash installer/macos/test_pkg.sh <.pkg> <dist ディレクトリ>
# 1. 全部入りでインストール → 配置・受領記録（pkgutil）・中身の一致を確認
# 2. 同じ pkg で上書き（アップグレード）→ 壊れない
# 3. 同梱の uninstall.sh → ファイルと受領記録が消える
# 4. VST3 だけ選んでインストール（AU / Standalone を外す）→ それらが入らない → アンインストール
set -euo pipefail

PKG="$1"
DIST="$2"
NAME=SANA_8bit_VST
ID_PREFIX=com.MasakiMori.SANA
VST3="/Library/Audio/Plug-Ins/VST3/$NAME.vst3"
AU="/Library/Audio/Plug-Ins/Components/$NAME.component"
APP="/Applications/$NAME.app"
SUPPORT="/Library/Application Support/$NAME"

failures=0
check() {  # check <説明> <コマンド...>
  local desc="$1"; shift
  if "$@"; then echo "  ok   $desc"; else echo "  FAIL $desc"; failures=$((failures + 1)); fi
}
not() { ! "$@"; }
receipt() { pkgutil --pkgs="$ID_PREFIX.$1" > /dev/null 2>&1; }
same() { diff -rq "$1" "$2" > /dev/null; }

install() {  # install [choices.xml]
  local args=(-pkg "$PKG" -target /)
  if [ $# -gt 0 ]; then args+=(-applyChoiceChangesXML "$1"); fi
  sudo installer "${args[@]}"
}
uninstall() { sudo sh "$SUPPORT/uninstall.sh"; }

echo "== 1. full install"
install
check "VST3 installed"                 test -d "$VST3"
check "AU installed"                   test -d "$AU"
check "Standalone installed"           test -d "$APP"
check "wave samples installed"         test -d "$SUPPORT/WAVE_FORM_SAMPLES"
check "uninstaller installed"          test -f "$SUPPORT/uninstall.sh"
check "VST3 matches build output"      same "$DIST/VST3/$NAME.vst3" "$VST3"
check "AU matches build output"        same "$DIST/AU/$NAME.component" "$AU"
check "Standalone matches build output" same "$DIST/Standalone/$NAME.app" "$APP"
for suffix in vst3 au standalone resources; do
  check "receipt $suffix"              receipt "$suffix"
done

echo "== 2. reinstall (upgrade)"
install
check "VST3 still matches"             same "$DIST/VST3/$NAME.vst3" "$VST3"
check "Standalone still matches"       same "$DIST/Standalone/$NAME.app" "$APP"

echo "== 3. uninstall"
uninstall
for path in "$VST3" "$AU" "$APP" "$SUPPORT"; do
  check "removed $path"                not test -e "$path"
done
for suffix in vst3 au standalone resources; do
  check "receipt $suffix forgotten"    not receipt "$suffix"
done

echo "== 4. VST3 only"
choices="$(mktemp).plist"
deselect() {
  printf '<dict><key>choiceIdentifier</key><string>%s</string><key>choiceAttribute</key><string>selected</string><key>attributeSetting</key><integer>0</integer></dict>' "$1"
}
printf '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><array>%s%s</array></plist>\n' \
  "$(deselect au)" "$(deselect standalone)" > "$choices"
plutil -lint "$choices"
install "$choices"
check "VST3 installed"                 test -d "$VST3"
check "AU not installed"               not test -e "$AU"
check "Standalone not installed"       not test -e "$APP"
check "resources installed"            test -f "$SUPPORT/uninstall.sh"
uninstall
check "VST3 removed"                   not test -e "$VST3"

if [ "$failures" -gt 0 ]; then
  echo "$failures check(s) failed"
  exit 1
fi
echo "all installer checks passed"
