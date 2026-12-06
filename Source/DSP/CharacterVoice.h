/*
  ==============================================================================
    CharacterVoice.h
    キャラクター（§3.2）が話すときのピコピコ声。Standalone のときだけ鳴らす（DAW の出力には入れない）。
    メッセージスレッドは say() で頼むだけ（atomic を 1 つ書く）。音はオーディオスレッドの render() が作る:
    1 音節ごとに短い矩形波（デューティ 25%）を、五音音階からランダムな高さで鳴らす。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <cstdint>

class CharacterVoice {
 public:
  static constexpr int MAX_SYLLABLES = 24;
  static constexpr float LEVEL = 0.08f;  // 約 -22 dBFS。音楽の邪魔をしない大きさ
  static constexpr double SYLLABLE_MS = 55.0;
  static constexpr double GAP_MS = 30.0;
  static constexpr double FADE_MS = 2.0;  // クリック防止

  // セリフの音節の数（日本語などは 1 文字 1 音節、ASCII は 3 文字で 1 音節。空白は数えない）
  static int syllablesFor(const juce::String& text) {
    int wide = 0;
    int ascii = 0;
    for (const auto c : text) {
      if (juce::CharacterFunctions::isWhitespace(c)) {
        continue;
      }
      if (c < 128) {
        ++ascii;
      } else {
        ++wide;
      }
    }
    const int count = wide + (ascii + 2) / 3;
    return count == 0 ? 0 : juce::jlimit(2, MAX_SYLLABLES, count);
  }

  // メッセージスレッドから: 新しく話す（話している途中なら置き換える）。syllables 0 で止める
  void say(int syllables, std::uint32_t seed) noexcept {
    const auto count = (std::uint64_t)juce::jlimit(0, MAX_SYLLABLES, syllables);
    const auto sequence = (_request.load(std::memory_order_relaxed) >> 40) + 1;
    _request.store((sequence << 40) | ((std::uint64_t)seed << 8) | count, std::memory_order_release);
  }
  void stop() noexcept { say(0, 0); }

  // オーディオスレッドから
  void prepare(double sampleRate) noexcept {
    _sampleRate = sampleRate;
    _remaining = 0;
  }
  bool active() const noexcept { return _remaining > 0; }

  // buffer の各チャンネルに足す
  void render(juce::AudioBuffer<float>& buffer, int numSamples) noexcept {
    const auto request = _request.load(std::memory_order_acquire);
    if ((request >> 40) != _sequence) {
      _sequence = request >> 40;
      _random = (std::uint32_t)(request >> 8) | 1u;
      _remaining = (int)(request & 0xff);
      _position = 0;
      _phase = 0.0;
      pickPitch();
    }
    if (_remaining <= 0 || _sampleRate <= 0.0) {
      return;
    }
    const int syllable = (int)(_sampleRate * SYLLABLE_MS / 1000.0);
    const int length = syllable + (int)(_sampleRate * GAP_MS / 1000.0);
    const int fade = juce::jmax(1, (int)(_sampleRate * FADE_MS / 1000.0));
    for (int i = 0; i < numSamples && _remaining > 0; ++i) {
      float value = 0.0f;
      if (_position < syllable) {
        const int edge = juce::jmin(_position, syllable - 1 - _position);
        const float gain = juce::jmin(1.0f, (float)edge / (float)fade);
        value = (_phase < 0.25 ? LEVEL : -LEVEL) * gain;
        _phase += _frequency / _sampleRate;
        _phase -= std::floor(_phase);
      }
      for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        buffer.addSample(ch, i, value);
      }
      if (++_position >= length) {
        _position = 0;
        --_remaining;
        pickPitch();
      }
    }
  }

 private:
  void pickPitch() noexcept {
    // 五音音階（C6 から 2 オクターブ）
    static constexpr int NOTES[] = {84, 86, 88, 91, 93, 96, 98, 100};
    _random = _random * 1664525u + 1013904223u;
    const auto note = NOTES[(_random >> 16) % (std::uint32_t)std::size(NOTES)];
    _frequency = 440.0 * std::pow(2.0, (note - 69) / 12.0);
  }

  // [63:40] 頼んだ回数、[39:8] 乱数の種、[7:0] 音節の数
  std::atomic<std::uint64_t> _request{0};
  // ここから下はオーディオスレッドだけが触る
  std::uint64_t _sequence = 0;
  std::uint32_t _random = 1;
  double _sampleRate = 0.0;
  double _frequency = 1000.0;
  double _phase = 0.0;
  int _remaining = 0;
  int _position = 0;
};
