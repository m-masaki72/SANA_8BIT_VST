#include "Chorus.h"

#include <cmath>

void Chorus::prepare(double sampleRate) {
  _sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
  const auto maxMs = BASE_DELAY_MS + DEPTH_MAX_MS + WINDOW_MS + 2.0f;
  const auto needed = (int)std::ceil(_sampleRate * (double)maxMs / 1000.0) + 4;
  int size = 1;
  while (size < needed) {
    size <<= 1;
  }
  for (auto& line : _lines) {
    line.data.assign((size_t)size, 0.0f);
  }
  _mask = size - 1;
  reset();
}

void Chorus::reset() {
  for (auto& line : _lines) {
    std::fill(line.data.begin(), line.data.end(), 0.0f);
    line.shiftPhase = 0.0f;
  }
  _write = 0;
  _lfoPhase = 0.0f;
}

float Chorus::read(const Line& line, float delaySamples) const {
  const float pos = (float)_write - delaySamples;
  const float fl = std::floor(pos);
  const int i0 = (int)fl;
  const float frac = pos - fl;
  const float a = line.data[(size_t)(i0 & _mask)];
  const float b = line.data[(size_t)((i0 + 1) & _mask)];
  return a + frac * (b - a);
}

void Chorus::process(juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s) {
  if (s.mix <= 0.0f || buffer.getNumChannels() < 2 || _lines[0].data.empty()) {
    _wasActive = false;
    return;
  }
  if (!_wasActive) {
    reset();
    _wasActive = true;
  }

  const auto sr = (float)_sampleRate;
  const float msToSamples = sr / 1000.0f;
  const float base = BASE_DELAY_MS * msToSamples;
  const float depth = juce::jlimit(0.0f, 1.0f, s.depth) * DEPTH_MAX_MS * msToSamples;
  const float window = WINDOW_MS * msToSamples;
  const float lfoStep = juce::jmax(0.0f, s.rateHz) / sr;
  const bool shift = s.detuneCents > 0.0f;
  // 窓の動き: 遅延が 1 サンプルあたり (1 - ratio) 増えると、音程が ratio 倍になる
  std::array<float, 2> shiftStep{};
  for (size_t ch = 0; ch < 2; ++ch) {
    const float sign = ch == 0 ? 1.0f : -1.0f;
    const float ratio = std::exp2(sign * s.detuneCents / 1200.0f);
    shiftStep[ch] = (1.0f - ratio) / window;
  }
  const float width = juce::jlimit(0.0f, 1.0f, s.width);
  const float mix = juce::jmin(1.0f, s.mix);
  const float dryGain = 1.0f - 0.5f * mix;
  const float wetGain = 0.5f * mix;

  auto* left = buffer.getWritePointer(0);
  auto* right = buffer.getWritePointer(1);
  for (int i = 0; i < numSamples; ++i) {
    _lines[0].data[(size_t)_write] = left[i];
    _lines[1].data[(size_t)_write] = right[i];

    std::array<float, 2> wet{};
    for (size_t ch = 0; ch < 2; ++ch) {
      auto& line = _lines[ch];
      // 左右で揺れを半周期ずらす
      const float lfo = 0.5f + 0.5f * std::sin(juce::MathConstants<float>::twoPi * (_lfoPhase + 0.5f * (float)ch));
      const float delay = base + depth * lfo;
      if (shift) {
        float sum = 0.0f;
        for (int tap = 0; tap < 2; ++tap) {
          float p = line.shiftPhase + 0.5f * (float)tap;
          p -= std::floor(p);
          const float w = std::sin(juce::MathConstants<float>::pi * p);
          sum += w * w * read(line, delay + p * window);  // ハン窓の和は常に 1
        }
        wet[ch] = sum;
        line.shiftPhase += shiftStep[ch];
        line.shiftPhase -= std::floor(line.shiftPhase);
      } else {
        wet[ch] = read(line, delay);
      }
    }
    // 左右の広がり: 0 で左右同じ（真ん中）、1 でそのまま
    const float mid = 0.5f * (wet[0] + wet[1]);
    const float side = 0.5f * (wet[0] - wet[1]) * width;
    left[i] = dryGain * left[i] + wetGain * (mid + side);
    right[i] = dryGain * right[i] + wetGain * (mid - side);

    _write = (_write + 1) & _mask;
    _lfoPhase += lfoStep;
    _lfoPhase -= std::floor(_lfoPhase);
  }
}
