#!/bin/sh
# SANA 8bit VST をアンインストールする（.pkg で入れたもの一式）
#   使い方: sudo sh "/Library/Application Support/SANA_8bit_VST/uninstall.sh"
set -u
NAME=SANA_8bit_VST
ID_PREFIX=com.MasakiMori.SANA

if [ "$(id -u)" -ne 0 ]; then
  echo "Run with sudo: sudo sh \"$0\"" >&2
  exit 1
fi

rm -rf "/Library/Audio/Plug-Ins/VST3/$NAME.vst3" \
       "/Library/Audio/Plug-Ins/Components/$NAME.component" \
       "/Applications/$NAME.app" \
       "/Library/Application Support/$NAME"

for suffix in vst3 au standalone resources; do
  pkgutil --pkgs="$ID_PREFIX.$suffix" > /dev/null 2>&1 && pkgutil --forget "$ID_PREFIX.$suffix" > /dev/null
done

killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "$NAME has been uninstalled."
