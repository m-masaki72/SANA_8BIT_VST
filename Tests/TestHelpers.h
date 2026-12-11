#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <utility>
#include <vector>

#include "PluginProcessor.h"

namespace sana_test {

// ホストに出していないパラメータ（v2 のつまみ）も探す
inline RangedAudioParameter* findParam(AudioProcessor& processor, const String& paramID) {
  if (auto* plugin = dynamic_cast<PluginProcessor*>(&processor)) {
    return plugin->findParameter(paramID);
  }
  for (auto* p : processor.getParameters()) {
    if (auto* ranged = dynamic_cast<RangedAudioParameter*>(p)) {
      if (ranged->paramID == paramID) {
        return ranged;
      }
    }
  }
  return nullptr;
}

// 実値でパラメータを設定する（ホスト経由と同じく正規化値で書く）
inline void setParam(AudioProcessor& processor, const String& paramID, float realValue) {
  auto* p = findParam(processor, paramID);
  jassert(p != nullptr);
  if (p != nullptr) {
    p->setValueNotifyingHost(p->convertTo0to1(realValue));
  }
}

inline float getParam(AudioProcessor& processor, const String& paramID) {
  auto* p = findParam(processor, paramID);
  return p != nullptr ? p->convertFrom0to1(p->getValue()) : std::nanf("");
}

inline float defaultOf(AudioProcessor& processor, const String& paramID) {
  auto* p = findParam(processor, paramID);
  return p != nullptr ? p->convertFrom0to1(p->getDefaultValue()) : std::nanf("");
}

inline float peak(const AudioBuffer<float>& buffer, int start, int end) {
  float m = 0.0f;
  start = jlimit(0, buffer.getNumSamples(), start);
  end = jlimit(start, buffer.getNumSamples(), end);
  for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
    for (int i = start; i < end; ++i) {
      m = std::max(m, std::abs(buffer.getSample(ch, i)));
    }
  }
  return m;
}

inline float rms(const AudioBuffer<float>& buffer, int channel, int start, int end) {
  start = jlimit(0, buffer.getNumSamples(), start);
  end = jlimit(start, buffer.getNumSamples(), end);
  if (end <= start) {
    return 0.0f;
  }
  double sum = 0.0;
  for (int i = start; i < end; ++i) {
    const double v = buffer.getSample(channel, i);
    sum += v * v;
  }
  return (float)std::sqrt(sum / (end - start));
}

inline bool allFinite(const AudioBuffer<float>& buffer) {
  for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      if (!std::isfinite(buffer.getSample(ch, i))) {
        return false;
      }
    }
  }
  return true;
}

// ステレオ出力のプロセッサを用意し、MIDI を絶対サンプル位置で与えてブロック単位に描画するヘルパー
struct ProcessorFixture {
  explicit ProcessorFixture(double sampleRate = 48000.0, int blockSize = 512)
      : sr(sampleRate), block(blockSize) {
    processor.setPlayConfigDetails(0, 2, sr, block);
    processor.prepareToPlay(sr, block);
  }

  ~ProcessorFixture() { processor.releaseResources(); }

  struct Event {
    int samplePosition;
    MidiMessage message;
  };

  AudioBuffer<float> render(int numSamples, const std::vector<Event>& events = {}) {
    AudioBuffer<float> out(2, numSamples);
    out.clear();
    AudioBuffer<float> buffer(2, block);
    MidiBuffer midi;
    for (int pos = 0; pos < numSamples; pos += block) {
      const int n = std::min(block, numSamples - pos);
      buffer.setSize(2, n, false, false, true);
      buffer.clear();
      midi.clear();
      for (const auto& e : events) {
        if (e.samplePosition >= pos && e.samplePosition < pos + n) {
          midi.addEvent(e.message, e.samplePosition - pos);
        }
      }
      processor.processBlock(buffer, midi);
      for (int ch = 0; ch < 2; ++ch) {
        out.copyFrom(ch, pos, buffer, ch, 0, n);
      }
    }
    return out;
  }

  static Event noteOn(int pos, int note, float velocity = 1.0f) {
    return {pos, MidiMessage::noteOn(1, note, velocity)};
  }
  static Event noteOff(int pos, int note) { return {pos, MidiMessage::noteOff(1, note)}; }

  int seconds(double s) const { return (int)std::round(s * sr); }

  double sr;
  int block;
  PluginProcessor processor;
};

}  // namespace sana_test
