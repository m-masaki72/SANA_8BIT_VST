#!/bin/bash
# 手元でビルドする（Windows の Git Bash / macOS）。CI と同じく警告はエラー扱い。
# server/.dev.vars に SANA_APP_SECRET があれば、AI サーバーへの署名を埋め込む（値は表示しない）。
# 使い方: bash scripts/build.sh [ターゲット...]   既定: SANA_8bit_Tests と SANA_8bit_VST_Standalone
#   例: bash scripts/build.sh SANA_8bit_VST_VST3
set -euo pipefail
cd "$(dirname "$0")/.."

[ -d JUCE ] || git clone --depth 1 --branch 8.0.17-security https://github.com/juce-framework/JUCE.git JUCE

if [ -z "${SANA_APP_SECRET:-}" ] && [ -f server/.dev.vars ]; then
  SANA_APP_SECRET="$(sed -n 's/^SANA_APP_SECRET=//p' server/.dev.vars | tr -d '\r\n ')"
fi
export SANA_APP_SECRET="${SANA_APP_SECRET:-}"

if [ "$(uname)" = "Darwin" ]; then generator=(-G Xcode); else generator=(-A x64); fi
cmake -B build "${generator[@]}" -DSANA_WARNINGS_AS_ERRORS=ON > /dev/null
echo "AI request signing: $([ -n "$SANA_APP_SECRET" ] && echo on || echo off)"

log="$(mktemp)"
trap 'rm -f "$log"' EXIT
targets=("$@")
[ ${#targets[@]} -gt 0 ] || targets=(SANA_8bit_Tests SANA_8bit_VST_Standalone)
for target in "${targets[@]}"; do
  echo "== $target"
  if ! cmake --build build --config Release --target "$target" > "$log" 2>&1; then
    grep -E "error|warning" "$log" | sort -u | head -40 || tail -40 "$log"
    echo "build failed: $target" >&2
    exit 1
  fi
done
echo "ok: build/SANA_8bit_VST_artefacts/Release/"
