/*
  ==============================================================================

    VoiceEngine.h
    ボイスが読む音色のデータ。プロセッサが持ち、オーディオスレッドでブロックの頭に更新する
    （ボイスも同じスレッドで読むので、ロックはいらない）。

  ==============================================================================
*/

#pragma once

#include <array>

#include "StateVariableFilter.h"
#include "StepTable.h"
#include "WavePalette.h"

// レイヤー 1 枚ぶん。1 ノートで有効なレイヤーをすべて鳴らす
struct LayerEngine {
  StepTable::Table table;
  Wave::Palette palette;
  // v2 の NES_Square の DC カット（ボイスごと。v2 の音を保つため、エフェクトの「回路」とは別に持つ）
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

  // 音源のつまみ（割合は 0〜1）
  StateVariableFilter::Type filterType = StateVariableFilter::Type::LowPass;
  float resonance = 0.0f;
  float velocitySense = 1.0f;   // 1 で v2 と同じ（音量 = ベロシティ × 0.8）、0 で常に最大
  float cutoffKeytrack = 0.0f;  // 1 で音程と同じだけ Cutoff が動く（C4 が基準）
  float arpeggioDepth = 1.0f;
  float pitchDepth = 1.0f;
  float cutoffDepth = 1.0f;     // 0 で Cutoff 行の効きがなくなり全開になる
  float releaseSeconds = 0.0f;  // 余韻（離した後のフェード。0 なら止める前の短いフェードだけ）
};

constexpr int ENGINE_LAYERS = 2;

struct VoiceEngine {
  VoiceEngine() { layers[1].enabled = false; }

  std::array<LayerEngine, ENGINE_LAYERS> layers;
  double bpm = StepTable::StepLength::FALLBACK_BPM;  // テンポ同期の行に使う（最後に取れた値）
  double stepSpeed = 1.0;  // 全行の再生速度の倍率（両レイヤー共通）
};
