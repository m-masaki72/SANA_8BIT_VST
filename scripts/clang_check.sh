#!/bin/bash
# WSL 内で実行: JUCE の推奨警告フラグ（clang）でプロジェクトのソースを構文チェックする
# 使い方（Windows）: bash scripts/check.sh から呼ばれる。単独なら wsl -e bash /mnt/c/<リポジトリ>/scripts/clang_check.sh [ファイル...]
# 前提: WSL に clang++ と、build/ に一度テストをビルドしたもの（生成されたヘッダーを使う）
cd "$(dirname "$0")/.." || exit 1
FLAGS="-std=c++17 -fsyntax-only -Wall -Wshadow-all -Wshorten-64-to-32 -Wstrict-aliasing -Wuninitialized -Wunused-parameter -Wconversion -Wsign-compare -Wint-conversion -Wconditional-uninitialized -Wconstant-conversion -Wsign-conversion -Wbool-conversion -Wextra-semi -Wunreachable-code -Wcast-align -Wshift-sign-overflow -Wmissing-prototypes -Wnullable-to-nonnull-conversion -Wno-ignored-qualifiers -Wswitch-enum -Wpedantic -Wdeprecated -Wfloat-equal -Wmissing-field-initializers -Wzero-as-null-pointer-constant -Wunused-private-field -Woverloaded-virtual -Wreorder -Winconsistent-missing-destructor-override"
DEFS="-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_WEB_BROWSER=0 -DJUCE_USE_CURL=0 -DJucePlugin_Name=\"SANA_8bit_VST\" -DJucePlugin_IsSynth=1 -DJucePlugin_WantsMidiInput=1 -DJucePlugin_ProducesMidiOutput=0 -DJucePlugin_IsMidiEffect=0 -DJucePlugin_VersionString=\"2.0.0\" -DNDEBUG=1 -DJUCE_STANDALONE_APPLICATION=1 -DSANA_TESTS_DIR=\"Tests\" -DJUCE_MODAL_LOOPS_PERMITTED=1"
INC="-isystem JUCE/modules -Ibuild/juce_binarydata_SANA_8bit_BinaryData/JuceLibraryCode -Ibuild/SANA_8bit_Tests_artefacts/JuceLibraryCode -ISource -ISource/DSP -ISource/GUI -ITests"
if [ $# -eq 0 ]; then
  set -- Source/*.cpp Source/DSP/*.cpp Source/GUI/*.cpp Tests/*.cpp
fi
for f in "$@"; do
  clang++ $FLAGS $DEFS $INC "$f" 2>&1
done | grep -E "(warning|error):" | grep -v "^JUCE/" | sort -u
