/*
  ==============================================================================

    Circuit.h
    エフェクト「回路」。機種の出力回路の癖（DAC の非線形・粗さ・出力のフィルタ）を、
    全ボイスを混ぜた後のステレオにかける。似せるのは音の癖で、チップの再現ではない（「〜風」）。

    処理の順: 機種ごとの非線形（歪み）→ ビット数 → サンプルレート → 低域カット → 高域カット → 量で混ぜる

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>

#include "StateVariableFilter.h"

namespace Circuit {

enum class Model { None = 0, NES, GameBoy, PSG, C64 };
constexpr int MODEL_COUNT = 5;

constexpr float LOWCUT_OFF_HZ = 0.0f;      // これ以下は低域カットなし
constexpr float HICUT_OFF_HZ = 20000.0f;   // これ以上は高域カットなし
constexpr int BITS_OFF = 16;               // これ以上はビットを落とさない
constexpr float RATE_OFF_HZ = 48000.0f;    // これ以上はサンプルレートを落とさない
constexpr float NES_SECOND_LOWCUT_HZ = 440.0f;  // NES の 2 段目の低域カット（機種の癖として固定）

struct Settings {
  Model model = Model::None;
  float lowCutHz = LOWCUT_OFF_HZ;
  float hiCutHz = HICUT_OFF_HZ;
  float drive = 0.0f;  // 0〜1。DAC の非線形の強さ
  int bits = BITS_OFF;
  float rateHz = RATE_OFF_HZ;
  float mix = 1.0f;  // 0〜1

  bool operator==(const Settings& o) const;
};

// 機種を選んだときの各つまみの値（GUI と AI が使う。そこから調整できる）
Settings defaultsFor(Model model);

// 何もしない設定か（既定値ではエフェクトを通さず、音は今と同じ）
bool isTransparent(const Settings& s);

class Processor {
 public:
  void prepare(double sampleRate);
  void reset();
  // buffer の先頭 2ch（ステレオ）にかける
  void process(juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s);

 private:
  struct Channel {
    StateVariableFilter lowCut;
    StateVariableFilter hiCut;
    float nesCapacitor = 0.0f;  // NES の 2 段目の低域カット（1 次）
    float held = 0.0f;          // サンプルレートを落とすときの保持値
  };

  void updateFilters(const Settings& s);
  float shape(float x, const Settings& s) const;

  double _sampleRate = 44100.0;
  std::array<Channel, 2> _channels;
  float _ratePhase = 1.0f;  // 1 以上で次のサンプルを取り込む
  float _nesCoeff = 0.0f;
  bool _wasActive = false;
  Settings _applied;
  bool _filtersValid = false;
};

}  // namespace Circuit
