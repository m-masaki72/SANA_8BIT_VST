/*
  ==============================================================================

    VoiceEngine.h
    ボイスが読む音色のデータ。プロセッサが持ち、オーディオスレッドでブロックの頭に更新する
    （ボイスも同じスレッドで読むので、ロックはいらない）。

  ==============================================================================
*/

#pragma once

#include "StepTable.h"

struct VoiceEngine {
  StepTable::Table table;
  StepTable::WavePalette palette;
  double bpm = StepTable::StepLength::FALLBACK_BPM;  // テンポ同期の行に使う（最後に取れた値）
};
