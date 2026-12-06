/*
  ==============================================================================

    VoiceEngine.h
    ボイスが読む音色のデータ。プロセッサが持ち、オーディオスレッドでブロックの頭に更新する
    （ボイスも同じスレッドで読むので、ロックはいらない）。

  ==============================================================================
*/

#pragma once

#include <array>

#include "StepTable.h"
#include "WavePalette.h"

// レイヤー 1 枚ぶん。1 ノートで有効なレイヤーをすべて鳴らす
struct LayerEngine {
  StepTable::Table table;
  Wave::Palette palette;
  // v2 の NES_Square の DC カット（ボイスごと）。エフェクトの「回路」ができたらそちらへ移す
  bool dcBlock = false;

  bool enabled = true;
  float level = 1.0f;         // 音量（倍率）
  float detuneFactor = 1.0f;  // デチューン（周波数の倍率）
  // パン。中央で L・R とも 1（v2 と同じ大きさ）、片側へ振ると反対側だけ下がる
  float gainL = 1.0f;
  float gainR = 1.0f;

  void setPan(float pan) {  // -1（左）〜 1（右）
    gainL = pan > 0.0f ? 1.0f - pan : 1.0f;
    gainR = pan < 0.0f ? 1.0f + pan : 1.0f;
  }
};

constexpr int ENGINE_LAYERS = 2;

struct VoiceEngine {
  VoiceEngine() { layers[1].enabled = false; }

  std::array<LayerEngine, ENGINE_LAYERS> layers;
  double bpm = StepTable::StepLength::FALLBACK_BPM;  // テンポ同期の行に使う（最後に取れた値）
};
