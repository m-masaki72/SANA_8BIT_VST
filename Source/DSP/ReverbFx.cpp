#include "ReverbFx.h"

namespace {
// juce::Reverb は内部で濡れた音を 3 倍する。濡れた音だけを倍率 1 で取り出し、乾いた音との混ぜはこちらで行う
// （juce::Reverb のゲインのなめらか化は setSampleRate でしか初期化できず、それはメモリを確保するため）
constexpr float JUCE_WET_SCALE = 3.0f;
constexpr double MIX_SMOOTH_SECONDS = 0.02;
}  // namespace

void ReverbFx::prepare(double sampleRate, int maxBlockSize) {
  const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
  juce::Reverb::Parameters p;
  p.wetLevel = 1.0f / JUCE_WET_SCALE;
  p.dryLevel = 0.0f;
  p.width = 1.0f;
  p.freezeMode = 0.0f;
  _reverb.setParameters(p);
  _reverb.setSampleRate(sr);
  _wet.setSize(2, juce::jmax(1, maxBlockSize));
  _mix.reset(sr, MIX_SMOOTH_SECONDS);
  reset();
}

void ReverbFx::reset() {
  _reverb.reset();
  _mix.setCurrentAndTargetValue(0.0f);
  _wasActive = false;
}

void ReverbFx::process(juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s) {
  const float mix = juce::jlimit(0.0f, 1.0f, s.mix);
  const bool active = mix > 0.0f && buffer.getNumChannels() >= 2 && numSamples > 0;
  if (!active) {
    if (_wasActive) {
      // 量 0 に戻したら残響は捨てる（次に上げたとき古い残響が鳴らないように）
      reset();
    }
    return;
  }

  auto p = _reverb.getParameters();
  p.roomSize = juce::jlimit(0.0f, 1.0f, s.size);
  p.damping = juce::jlimit(0.0f, 1.0f, s.damping);
  _reverb.setParameters(p);
  if (!_wasActive) {
    // 素通しから入るときは量をすぐ今の値にする（残響は空なので跳ねない）
    _mix.setCurrentAndTargetValue(mix);
    _wasActive = true;
  } else {
    _mix.setTargetValue(mix);
  }

  auto* left = buffer.getWritePointer(0);
  auto* right = buffer.getWritePointer(1);
  const int chunk = _wet.getNumSamples();
  for (int start = 0; start < numSamples; start += chunk) {
    processChunk(left + start, right + start, juce::jmin(chunk, numSamples - start));
  }
}

void ReverbFx::processChunk(float* left, float* right, int numSamples) {
  auto* wl = _wet.getWritePointer(0);
  auto* wr = _wet.getWritePointer(1);
  std::copy(left, left + numSamples, wl);
  std::copy(right, right + numSamples, wr);
  _reverb.processStereo(wl, wr, numSamples);
  for (int i = 0; i < numSamples; ++i) {
    const float m = _mix.getNextValue();
    const float dry = dryGain(m);
    const float wet = wetGain(m);
    left[i] = dry * left[i] + wet * wl[i];
    right[i] = dry * right[i] + wet * wr[i];
  }
}
