#!/usr/bin/env bash
# Windows インストーラーの結合テスト（CI の windows ランナー＝管理者権限で実行する）
#   使い方: bash installer/windows/test_installer.sh <Setup.exe> <dist ディレクトリ>
# 1. 全部入りのサイレントインストール → 配置・レジストリ・中身の一致を確認
# 2. 同じインストーラーで上書き（アップグレード）→ 壊れず、アンインストール項目が1つのまま
# 3. アンインストール → ファイル・フォルダ・レジストリが消える
# 4. VST3 だけ選んでインストール → Standalone が入らない → アンインストール
set -euo pipefail
export MSYS_NO_PATHCONV=1   # /VERYSILENT などを Git Bash にパス変換させない

SETUP="$1"
DIST="$2"
NAME=SANA_8bit_VST
APP_ID='{08E427C5-4724-4F8A-B9D0-1FB9BED8C2A3}'
UNINSTALL_KEY="HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\${APP_ID}_is1"
APP_DIR="/c/Program Files/$NAME"
VST3_DIR="/c/Program Files/Common Files/VST3/$NAME.vst3"
VST3_BIN="$VST3_DIR/Contents/x86_64-win/$NAME.vst3"
LOGDIR="${RUNNER_TEMP:-/tmp}/installer-test"
mkdir -p "$LOGDIR"

failures=0
check() {  # check <説明> <コマンド...>
  local desc="$1"; shift
  if "$@"; then echo "  ok   $desc"; else echo "  FAIL $desc"; failures=$((failures + 1)); fi
}
not() { ! "$@"; }
reg_exists() { reg query "$UNINSTALL_KEY" > /dev/null 2>&1; }

install() {  # install <ログ名> [追加引数...]
  local log="$1"; shift
  "$SETUP" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- "/LOG=$(cygpath -w "$LOGDIR/$log.log")" "$@"
}

uninstall() {
  local exe="$APP_DIR/unins000.exe"
  if [ ! -f "$exe" ]; then echo "  FAIL uninstaller not found"; failures=$((failures + 1)); return; fi
  "$exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
  # アンインストーラーは一時フォルダへ自分を複製して実行するので、本体が消えるまで待つ
  for _ in $(seq 1 60); do
    [ -f "$exe" ] || return 0
    sleep 1
  done
  echo "  FAIL uninstaller did not finish within 60s"; failures=$((failures + 1))
}

echo "== 1. full install"
install full
check "VST3 binary installed"            test -f "$VST3_BIN"
check "VST3 binary matches build output" cmp -s "$VST3_BIN" "$DIST/VST3/$NAME.vst3/Contents/x86_64-win/$NAME.vst3"
check "Standalone installed"             test -f "$APP_DIR/$NAME.exe"
check "Standalone matches build output"  cmp -s "$APP_DIR/$NAME.exe" "$DIST/Standalone/$NAME.exe"
check "wave samples installed"           test -n "$(ls "$APP_DIR/WAVE_FORM_SAMPLES"/*.wfm 2>/dev/null)"
check "LICENSE installed"                test -f "$APP_DIR/LICENSE"
check "third-party notices installed"    test -f "$APP_DIR/THIRD_PARTY_NOTICES.txt"
check "uninstaller installed"            test -f "$APP_DIR/unins000.exe"
check "uninstall registry entry exists"  reg_exists
check "start menu shortcut exists"       test -f "/c/ProgramData/Microsoft/Windows/Start Menu/Programs/SANA 8bit VST/SANA 8bit VST.lnk"

echo "== 2. reinstall over existing (upgrade path)"
install upgrade
check "VST3 still installed"             test -f "$VST3_BIN"
check "Standalone still installed"       test -f "$APP_DIR/$NAME.exe"
check "single uninstaller (no unins001)" test ! -f "$APP_DIR/unins001.exe"

echo "== 3. uninstall"
uninstall
check "VST3 bundle removed"              not test -e "$VST3_DIR"
check "app folder removed"               not test -e "$APP_DIR"
check "uninstall registry entry removed" not reg_exists
check "start menu folder removed"        not test -e "/c/ProgramData/Microsoft/Windows/Start Menu/Programs/SANA 8bit VST"

echo "== 4. VST3-only install"
install vst3only /COMPONENTS=vst3
check "VST3 installed"                   test -f "$VST3_BIN"
check "Standalone NOT installed"         not test -e "$APP_DIR/$NAME.exe"
check "samples NOT installed"            not test -e "$APP_DIR/WAVE_FORM_SAMPLES"
uninstall
check "VST3 bundle removed"              not test -e "$VST3_DIR"
check "uninstall registry entry removed" not reg_exists

if [ "$failures" -ne 0 ]; then
  echo "installer test: $failures check(s) failed (logs: $LOGDIR)"
  cat "$LOGDIR"/*.log | tail -n 80
  exit 1
fi
echo "installer test: all checks passed"
