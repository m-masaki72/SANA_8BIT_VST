#!/bin/bash
# Standalone を閉じてビルドし直し、開き直す（開いたままだと exe がロックされてビルドが LNK1104 で落ちる）。
# 使い方: bash scripts/standalone.sh [--no-build]
set -uo pipefail
cd "$(dirname "$0")/.."

taskkill //IM SANA_8bit_VST.exe //F > /dev/null 2>&1 || true
if [ "${1:-}" != "--no-build" ]; then
  if ! bash scripts/build.sh SANA_8bit_VST_Standalone > build/standalone_build.log 2>&1; then
    grep -E "error" build/standalone_build.log | head -20
    echo "build failed (build/standalone_build.log)"
    exit 1
  fi
fi
(./build/SANA_8bit_VST_artefacts/Release/Standalone/SANA_8bit_VST.exe > /dev/null 2>&1 &)
echo "standalone started"
