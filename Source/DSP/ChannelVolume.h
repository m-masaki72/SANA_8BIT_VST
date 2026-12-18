#pragma once

#include <JuceHeader.h>

#include <array>

// MIDI チャンネルごとの CC#7（Volume）と CC#11（Expression）。オーディオスレッドだけが読み書きする
// 音量は GM2 の推奨どおり 40·log10(値/127) dB ずつ（= (値/127)² を掛ける）。CC を送らなければ 1（今までどおり）
class ChannelVolume {
 public:
  static constexpr int CHANNELS = 16;
  static constexpr int VOLUME = 7;
  static constexpr int EXPRESSION = 11;
  static constexpr int RESET_ALL_CONTROLLERS = 121;

  ChannelVolume() { reset(); }

  // 全チャンネルを 127 に戻す（prepareToPlay で）
  void reset() noexcept {
    _volume.fill(127);
    _expression.fill(127);
    _gain.fill(1.0f);
  }

  // 音量に関わる CC なら覚えて true（channel は 1〜16）
  bool handle(int channel, int controller, int value) noexcept {
    if (channel < 1 || channel > CHANNELS) {
      return false;
    }
    const auto i = (size_t)(channel - 1);
    const int v = juce::jlimit(0, 127, value);
    if (controller == VOLUME) {
      _volume[i] = v;
    } else if (controller == EXPRESSION) {
      _expression[i] = v;
    } else if (controller == RESET_ALL_CONTROLLERS) {
      _expression[i] = 127;  // GM: Volume は戻さない
    } else {
      return false;
    }
    _gain[i] = gainOf(_volume[i], _expression[i]);
    return true;
  }

  // チャンネルの音量の倍率（範囲外のチャンネルは 1）
  float gain(int channel) const noexcept {
    return (channel < 1 || channel > CHANNELS) ? 1.0f : _gain[(size_t)(channel - 1)];
  }

  static float gainOf(int volume, int expression) noexcept {
    const float v = (float)volume / 127.0f;
    const float e = (float)expression / 127.0f;
    return v * v * e * e;
  }

 private:
  std::array<int, CHANNELS> _volume{}, _expression{};
  std::array<float, CHANNELS> _gain{};
};

// CC#7 / CC#11 を ChannelVolume に書いてから、いつもどおりボイスへ渡すシンセ
class ChannelVolumeSynth : public Synthesiser {
 public:
  explicit ChannelVolumeSynth(ChannelVolume& table) : _table(table) {}

  void handleController(int midiChannel, int controllerNumber, int controllerValue) override {
    _table.handle(midiChannel, controllerNumber, controllerValue);
    Synthesiser::handleController(midiChannel, controllerNumber, controllerValue);
  }

 private:
  ChannelVolume& _table;
};
