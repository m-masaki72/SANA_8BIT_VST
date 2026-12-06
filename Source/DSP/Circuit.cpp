#include "Circuit.h"

#include <cmath>

namespace Circuit {

namespace {
// 2 次のバターワース（Q = 1/√2）になる SVF のレゾナンス（k = 2 - 2r = √2）
const float BUTTERWORTH_RESONANCE = 1.0f - std::sqrt(2.0f) * 0.5f;
// PSG の音量の刻み（dB）。これより小さい音は 0 にする
constexpr float PSG_STEP_DB = 2.0f;
constexpr float PSG_FLOOR = 1e-4f;

float c64Resonance(float drive) { return 0.3f + 0.6f * drive; }
}  // namespace

bool Settings::operator==(const Settings& o) const {
  return model == o.model && juce::exactlyEqual(lowCutHz, o.lowCutHz) && juce::exactlyEqual(hiCutHz, o.hiCutHz) &&
         juce::exactlyEqual(drive, o.drive) && bits == o.bits && juce::exactlyEqual(rateHz, o.rateHz) &&
         juce::exactlyEqual(mix, o.mix);
}

Settings defaultsFor(Model model) {
  Settings s;
  s.model = model;
  switch (model) {
    case Model::NES:  // 2 段の低域カット（約 90 Hz と 440 Hz）、高域カット、非線形ミキサーの軽い圧縮
      s.lowCutHz = 90.0f;
      s.hiCutHz = 14000.0f;
      s.drive = 0.3f;
      break;
    case Model::GameBoy:  // 出力コンデンサの低域カット、4 ビット DAC
      s.lowCutHz = 30.0f;
      s.hiCutHz = 16000.0f;
      s.drive = 0.2f;
      s.bits = 4;
      break;
    case Model::PSG:  // 約 2 dB 刻みの対数の音量、出力の高域カット
      s.lowCutHz = 20.0f;
      s.hiCutHz = 10000.0f;
      s.drive = 1.0f;
      break;
    case Model::C64:  // レゾナンス付きローパスの歪み
      s.lowCutHz = 20.0f;
      s.hiCutHz = 6000.0f;
      s.drive = 0.4f;
      break;
    case Model::None:
      break;
  }
  return s;
}

bool isTransparent(const Settings& s) {
  if (s.mix <= 0.0f) {
    return true;
  }
  return s.model == Model::None && s.lowCutHz <= LOWCUT_OFF_HZ && s.hiCutHz >= HICUT_OFF_HZ && s.drive <= 0.0f &&
         s.bits >= BITS_OFF && s.rateHz >= RATE_OFF_HZ;
}

void Processor::prepare(double sampleRate) {
  _sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
  _nesCoeff = (float)std::exp(-juce::MathConstants<double>::twoPi * NES_SECOND_LOWCUT_HZ / _sampleRate);
  for (auto& c : _channels) {
    c.lowCut.setType(StateVariableFilter::Type::HighPass);
    c.hiCut.setType(StateVariableFilter::Type::LowPass);
  }
  _filtersValid = false;
  reset();
}

void Processor::reset() {
  for (auto& c : _channels) {
    c.lowCut.reset();
    c.hiCut.reset();
    c.nesCapacitor = 0.0f;
    c.held = 0.0f;
  }
  _ratePhase = 1.0f;
}

void Processor::updateFilters(const Settings& s) {
  if (_filtersValid && juce::exactlyEqual(s.lowCutHz, _applied.lowCutHz) &&
      juce::exactlyEqual(s.hiCutHz, _applied.hiCutHz) && s.model == _applied.model &&
      juce::exactlyEqual(s.drive, _applied.drive)) {
    return;
  }
  const auto sr = (float)_sampleRate;
  const float hiRes = s.model == Model::C64 ? c64Resonance(s.drive) : BUTTERWORTH_RESONANCE;
  for (auto& c : _channels) {
    c.lowCut.setCoefficients(s.lowCutHz, BUTTERWORTH_RESONANCE, sr);
    c.hiCut.setCoefficients(s.hiCutHz, hiRes, sr);
  }
  _applied = s;
  _filtersValid = true;
}

float Processor::shape(float x, const Settings& s) const {
  const float d = s.drive;
  if (d <= 0.0f) {
    return x;
  }
  const float g = 1.0f + 4.0f * d;
  switch (s.model) {
    case Model::NES: {  // 非線形ミキサー: 大きい音ほど縮む
      const float a = 3.0f * d;
      return x / (1.0f + a * std::abs(x));
    }
    case Model::GameBoy:  // DAC の非対称: 正の側だけ丸まる（偶数次の倍音）
      return x > 0.0f ? std::tanh(g * x) / g : x;
    case Model::PSG: {  // 対数の音量の刻み
      const float m = std::abs(x);
      float q = 0.0f;
      if (m >= PSG_FLOOR) {
        const float db = 20.0f * std::log10(m);
        q = std::pow(10.0f, std::round(db / PSG_STEP_DB) * PSG_STEP_DB / 20.0f);
      }
      return x + d * (std::copysign(q, x) - x);
    }
    case Model::C64:
    case Model::None:
      break;
  }
  return std::tanh(g * x) / g;
}

void Processor::process(juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s) {
  if (isTransparent(s) || buffer.getNumChannels() < 2) {
    _wasActive = false;
    return;
  }
  if (!_wasActive) {
    reset();
    _wasActive = true;
  }
  updateFilters(s);

  const auto sr = (float)_sampleRate;
  const bool reduceRate = s.rateHz < RATE_OFF_HZ && s.rateHz < sr;
  const float rateStep = reduceRate ? s.rateHz / sr : 1.0f;
  const bool crush = s.bits < BITS_OFF;
  const float levels = crush ? (float)(1 << (juce::jmax(1, s.bits) - 1)) : 1.0f;
  const bool lowCut = s.lowCutHz > LOWCUT_OFF_HZ;
  const bool hiCut = s.hiCutHz < HICUT_OFF_HZ;
  const bool nes = s.model == Model::NES;
  const bool c64 = s.model == Model::C64;
  const float mix = juce::jmin(1.0f, s.mix);
  const bool fullWet = mix >= 1.0f;

  std::array<float*, 2> data{buffer.getWritePointer(0), buffer.getWritePointer(1)};
  for (int i = 0; i < numSamples; ++i) {
    bool take = true;
    if (reduceRate) {
      // 取り込んでから進める（先頭のサンプルを取り込み、以後 sampleRate / rate ごとに取り込む）
      take = _ratePhase >= 1.0f;
      if (take) {
        _ratePhase -= std::floor(_ratePhase);
      }
      _ratePhase += rateStep;
    }
    for (size_t ch = 0; ch < 2; ++ch) {
      auto& c = _channels[ch];
      const float dry = data[ch][i];
      float y = shape(dry, s);
      if (crush) {
        y = std::round(y * levels) / levels;
      }
      if (reduceRate) {
        if (take) {
          c.held = y;
        }
        y = c.held;
      }
      if (lowCut) {
        y = c.lowCut.process(y);
      }
      if (nes) {  // 1 次の低域カット（コンデンサ 1 段）
        const float out = y - c.nesCapacitor;
        c.nesCapacitor = y - out * _nesCoeff;
        y = out;
      }
      if (hiCut) {
        y = c.hiCut.process(y);
        if (c64) {  // レゾナンスの山を丸める
          y = std::tanh(y);
        }
      }
      data[ch][i] = fullWet ? y : dry + mix * (y - dry);
    }
  }
}

}  // namespace Circuit
