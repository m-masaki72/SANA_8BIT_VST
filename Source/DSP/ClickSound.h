/*
  ==============================================================================
    ClickSound.h
    画面のキーを押したとき・離したときの小さな「カチッ」（G21）。CharacterVoice と同じく Standalone のときだけ鳴らす
    （DAW の出力には入れない）。メッセージスレッドは press() / release() で頼むだけ（atomic を 1 つ書く）。
    音はオーディオスレッドの render() が作る: 短いノイズのはじき＋すぐ消える正弦波。押すと低め、離すと高く小さく。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <cstdint>

class ClickSound {
 public:
  static constexpr float LEVEL = 0.06f;           // 押したとき（約 -24 dBFS）
  static constexpr float RELEASE_LEVEL = 0.03f;   // 離したとき
  static constexpr double PRESS_HZ = 1400.0;
  static constexpr double RELEASE_HZ = 2600.0;
  static constexpr double TONE_MS = 4.0;   // 正弦波が 1/e になるまで
  static constexpr double NOISE_MS = 0.8;  // ノイズが 1/e になるまで
  static constexpr double LENGTH_MS = 25.0;  // ここで打ち切る（十分小さくなっている）

  // メッセージスレッドから
  void press() noexcept { request(false); }
  void release() noexcept { request(true); }

  // オーディオスレッドから
  void prepare(double sampleRate) noexcept {
    _sampleRate = sampleRate;
    _remaining = 0;
  }
  bool active() const noexcept { return _remaining > 0; }

  // buffer の各チャンネルに足す
  void render(juce::AudioBuffer<float>& buffer, int numSamples) noexcept {
    const auto request = _request.load(std::memory_order_acquire);
    if ((request >> 1) != _sequence) {
      _sequence = request >> 1;
      _releasing = (request & 1u) != 0;
      _position = 0;
      _remaining = (int)(_sampleRate * LENGTH_MS / 1000.0);
      _noise = 0xACE1u;
    }
    if (_remaining <= 0 || _sampleRate <= 0.0) {
      return;
    }
    const double frequency = _releasing ? RELEASE_HZ : PRESS_HZ;
    const float level = _releasing ? RELEASE_LEVEL : LEVEL;
    const double toneDecay = std::exp(-1000.0 / (TONE_MS * _sampleRate));
    const double noiseDecay = std::exp(-1000.0 / (NOISE_MS * _sampleRate));
    const double step = juce::MathConstants<double>::twoPi * frequency / _sampleRate;
    double tone = std::pow(toneDecay, (double)_position);
    double noise = std::pow(noiseDecay, (double)_position);
    for (int i = 0; i < numSamples && _remaining > 0; ++i) {
      // 16 ビットの LFSR（毎回同じはじき）
      const std::uint32_t bit = ((_noise >> 0) ^ (_noise >> 2) ^ (_noise >> 3) ^ (_noise >> 5)) & 1u;
      _noise = (_noise >> 1) | (bit << 15);
      const double white = (_noise & 1u) != 0 ? 1.0 : -1.0;
      const double value = 0.65 * std::sin(step * (double)_position) * tone + 0.35 * white * noise;
      const float sample = (float)value * level;
      for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        buffer.addSample(ch, i, sample);
      }
      tone *= toneDecay;
      noise *= noiseDecay;
      ++_position;
      --_remaining;
    }
  }

 private:
  void request(bool releasing) noexcept {
    const auto sequence = (_request.load(std::memory_order_relaxed) >> 1) + 1;
    _request.store((sequence << 1) | (releasing ? 1u : 0u), std::memory_order_release);
  }

  std::atomic<std::uint32_t> _request{0};
  // オーディオスレッドだけが触る
  std::uint32_t _sequence = 0;
  bool _releasing = false;
  int _position = 0;
  int _remaining = 0;
  std::uint32_t _noise = 0xACE1u;
  double _sampleRate = 0.0;
};
