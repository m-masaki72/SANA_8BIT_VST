/*
  ==============================================================================

    LegacyConversion.h
    v2 のつまみ（ADSR・Sweep・Color・Wave Pattern・波形）をステップ表と波形パレットへ変換する。
    古い状態の読込（§2.6）と v2 のファクトリープリセットで使う（v2 のつまみはホストに出さない）。

    - ADSR → Volume 行（0〜15、直線の補間。サステインがリリース点）
    - Sweep → Pitch 行（累積、1 ステップのループ。v2 と同じく 1 オクターブ / Sweep-Time）
    - Color → Arpeggio 行（相対。ARP_* はループ、ORC_HIT* は 1 回）
    - Wave Pattern → Wave 行 + パレット A〜D。使っていなければパレット A だけ（Wave 行は空）
    - 波形 → 形の名前の内蔵波形か自作の枠（Rough_Sine・Rough_Saw・Waveform Memory）

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>

#include "StepTable.h"
#include "SynthParameters.h"
#include "WavePalette.h"

namespace LegacyConversion {

// 変換に使うつまみの値（パラメータから読んだ写し。比べて変化を見つけるのにも使う）
struct Knobs {
  float attack = 0.0f, decay = 0.0f, sustain = 1.0f, release = 0.0f;  // 秒 / 0〜1
  int colorType = COLOR_NONE;
  float colorDuration = 0.1f;  // 秒
  int sweep = SWEEP_OFF;
  float sweepTime = 1.0f;  // 1 オクターブ動く秒数
  int oscWave = 0;         // WaveIndex
  bool patternEnabled = false;
  bool patternLoop = false;
  float patternStepTime = 0.1f;  // 秒
  std::array<int, WAVEPATTERN_LENGTH> pattern{};
  std::array<int, WAVEPATTERN_TYPES> patternWaves{};
  Wave::CustomSamples memory{};  // v2 の波形メモリ（w0〜w31）

  bool operator==(const Knobs& other) const;
  bool operator!=(const Knobs& other) const { return !(*this == other); }
};

Knobs read(const ChipOscillatorParameters& osc, const SweepParameters& sweep,
           const WavePatternParameters& pattern, const WaveformMemoryParameters& memory);

// v2 の波形（WaveIndex）をパレットの枠へ。NES_Square* は矩形にし、nesSquare を true にする
// （DC カットを付けるため）。Rough_Sine・Rough_Saw・Waveform Memory は自作の枠にする
Wave::Slot slotFromLegacyWave(int waveIndex, const Wave::CustomSamples& memory, bool& nesSquare);

// 行のステップ列を上限ぶん確保する。以後の convert はメモリを確保しない（オーディオスレッドで呼べる）
void reserve(StepTable::Table& table);

// table と palette を上書きする。Cutoff 行は空にする（v2 にはない）。
// 鳴らす波形に NES_Square* があれば dcBlock を true にする
void convert(const Knobs& knobs, StepTable::Table& table, Wave::Palette& palette, bool& dcBlock);

}  // namespace LegacyConversion
