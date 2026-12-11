#pragma once

#include <JuceHeader.h>

#include "WavePalette.h"

// 波形の生成（ボイスごとに持つ。ノイズの状態と DC カットのコンデンサを持つ）
class Waveforms {
 public:
  Waveforms();
  void init();
  void setSampleRate(double sampleRate);

  // パレットの枠 1 つぶんの値（angle は位相、angleDelta は 1 サンプルの進み。ノイズのクロックに使う）
  float render(const Wave::Slot& slot, float angle, float angleDelta);

  float sine(float angle);
  float saw(float angle);
  float square(float angle);
  float square25(float angle);
  float square125(float angle);
  float triangle(float angle);
  // 4 ビットの階段三角（16 段）
  float stepTriangle(float angle);
  float longNoise(const float angleDelta);
  float shortNoise(const float angleDelta);
  float noise(const float angleDelta);
  float lobitNoise(const float angleDelta);
  // 自作の波形（32 サンプル・値 0〜15 → -1〜0.875）
  static float custom(float angle, const Wave::CustomSamples& samples);

  // NES の矩形波の DC カット（コンデンサ 1 段、約 56 Hz）。
  // v2 の NES_Square の変換に使う（LayerEngine::dcBlock）
  float dcBlock(float in);

 private:
  static void checkAngleRange(float& angle);
  // 0 <= angle <= highUntil で +1、それ以外 -1 のパルス波（デューティ比 = highUntil / 2π）
  static float pulse(float angle, float highUntil);
  bool advanceNoiseClock(float angleDelta);

  std::uint16_t _longNoizeReg = 0x0002;
  std::uint16_t _shortNoizeReg = 0x0002;

  float _noiseVal = 0.0f;
  float _noisePhase = 0.0f;
  double _capacitor = 0.0;
  double _hpfCoeff = 0.996;
  Random _rand;
};
