/*
  ==============================================================================
    PlayMonitor.h
    キャラクター（§3.2）が演奏に反応するための数値。オーディオスレッドは押している鍵・弾いた音の数・
    ピークを atomic に書くだけで、判定はメッセージスレッドの CharacterBrain が行う。
    SEQUENCE の一覧（GUI G4）の再生位置: いちばん新しいボイスの、レイヤー・行ごとのステップ位置（-1 = 鳴っていない）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <bitset>
#include <cstdint>

class PlayMonitor {
 public:
  static constexpr int STEP_LAYERS = 2;
  static constexpr int STEP_ROWS = 5;

  PlayMonitor() {
    for (auto& s : _steps) {
      s.store(-1, std::memory_order_relaxed);
    }
  }

  struct Snapshot {
    std::bitset<128> held;  // 押している鍵（ノート番号）
    std::uint32_t noteOns = 0;  // これまでに弾いた音の数（増え方だけを見る）
    float peak = 0.0f;  // 前に take してからの最大振幅（1 を超えると音割れ）
  };

  // オーディオスレッドから呼ぶ（メモリ確保・ロックなし）
  void process(const juce::MidiBuffer& midi, const juce::AudioBuffer<float>& audio, int numSamples) noexcept {
    bool changed = false;
    std::uint32_t ons = 0;
    for (const auto meta : midi) {
      const auto m = meta.getMessage();
      if (m.isNoteOn()) {
        _held.set((size_t)m.getNoteNumber());
        ++ons;
        changed = true;
      } else if (m.isNoteOff()) {
        _held.reset((size_t)m.getNoteNumber());
        changed = true;
      } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
        _held.reset();
        changed = true;
      }
    }
    if (changed) {
      _heldWords[0].store((_held & LOW_MASK).to_ullong(), std::memory_order_relaxed);
      _heldWords[1].store((_held >> 64).to_ullong(), std::memory_order_relaxed);
    }
    if (ons > 0) {
      _noteOns.fetch_add(ons, std::memory_order_relaxed);
    }
    float blockPeak = 0.0f;
    for (int ch = 0; ch < audio.getNumChannels(); ++ch) {
      blockPeak = std::max(blockPeak, audio.getMagnitude(ch, 0, numSamples));
    }
    float current = _peak.load(std::memory_order_relaxed);
    while (blockPeak > current && !_peak.compare_exchange_weak(current, blockPeak, std::memory_order_relaxed)) {
    }
  }

  // オーディオスレッドから: ステップ位置（-1 = 鳴っていない・空の行）
  void setStep(int layer, int row, int step) noexcept {
    if (layer >= 0 && layer < STEP_LAYERS && row >= 0 && row < STEP_ROWS) {
      _steps[(size_t)(layer * STEP_ROWS + row)].store(step, std::memory_order_relaxed);
    }
  }
  int step(int layer, int row) const noexcept {
    if (layer < 0 || layer >= STEP_LAYERS || row < 0 || row >= STEP_ROWS) {
      return -1;
    }
    return _steps[(size_t)(layer * STEP_ROWS + row)].load(std::memory_order_relaxed);
  }

  // メッセージスレッドから呼ぶ。ピークは読むたびに 0 に戻す
  Snapshot take() noexcept {
    Snapshot s;
    s.held = std::bitset<128>(_heldWords[1].load(std::memory_order_relaxed)) << 64 |
             std::bitset<128>(_heldWords[0].load(std::memory_order_relaxed));
    s.noteOns = _noteOns.load(std::memory_order_relaxed);
    s.peak = _peak.exchange(0.0f, std::memory_order_relaxed);
    return s;
  }

 private:
  static inline const std::bitset<128> LOW_MASK{~0ull};

  std::bitset<128> _held;  // オーディオスレッドだけが触る
  std::array<std::atomic<std::uint64_t>, 2> _heldWords{};
  std::atomic<std::uint32_t> _noteOns{0};
  std::atomic<float> _peak{0.0f};
  std::array<std::atomic<int>, (size_t)(STEP_LAYERS * STEP_ROWS)> _steps;
};
