/*
  ==============================================================================

    VoiceEngine.h
    ボイスが読む音色のデータ。プロセッサが持ち、オーディオスレッドでブロックの頭に更新する
    （ボイスも同じスレッドで読むので、ロックはいらない）。

  ==============================================================================
*/

#pragma once

#include "StepTable.h"
#include "WavePalette.h"

struct VoiceEngine {
  StepTable::Table table;
  Wave::Palette palette;
  // v2 の NES_Square の DC カット（ボイスごと）。エフェクトの「回路」ができたらそちらへ移す
  bool dcBlock = false;
  double bpm = StepTable::StepLength::FALLBACK_BPM;  // テンポ同期の行に使う（最後に取れた値）
};
