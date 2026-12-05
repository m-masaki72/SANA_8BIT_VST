#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <vector>

// NOTE: オーディオスレッドで使うため、バッファ確保は「サイズが増える時」だけに限定する。
// maxSec/maxCount を渡した場合は setSampleRate()（prepareToPlay 時）に上限分を確保し、
// updateParam()（オーディオスレッド）では一切確保しない。範囲外の値は上限に丸める。
class EchoBuffer {
 public:
  EchoBuffer(int freq, float sec, int count, float maxSec = 0.0f, int maxCount = 0)
      : sampleRate(freq), echoCount(count), echoTime(sec), maxEchoTime(maxSec), maxEchoCount(maxCount) {
    reserveMax();
    init();
  }

  void setSampleRate(int freq) {
    if (sampleRate != freq) {
      sampleRate = freq;
      reserveMax();
      init();
    }
  }

  // 1系列あたりの確保済みサンプル数（テスト用）
  int getCapacity() const { return buf.empty() ? 0 : (int)buf[0].size(); }
  int getBufferSize() const { return bufSize; }
  int getEchoCount() const { return echoCount; }

  void init() {
    index = 0;
    bufSize = std::max(0, (int)((float)sampleRate * echoTime));
    echoCount = std::max(0, echoCount);
    if (isPreallocated()) {
      bufSize = std::min(bufSize, capacityFor(maxEchoTime));
      echoCount = std::min(echoCount, maxEchoCount);
    }

    if ((int)buf.size() < echoCount) {
      buf.resize((size_t)echoCount);
    }
    for (int i = 0; i < echoCount; ++i) {
      if ((int)buf[(size_t)i].size() < bufSize) {
        buf[(size_t)i].resize((size_t)bufSize);
      }
    }
    _written = true;  // サイズ変更時は必ずゼロ埋めする
    clear();
  }

  // 何も書き込まれていなければゼロ埋めを省く（endVoice 毎の大きな memset を避ける）
  void clear() {
    index = 0;
    if (!_written) {
      return;
    }
    _written = false;
    for (int i = 0; i < echoCount; ++i) {
      std::fill(buf[(size_t)i].begin(), buf[(size_t)i].begin() + bufSize, 0.0f);
    }
  }

  void addSample(float val, float amp) {
    if (index >= bufSize || echoCount <= 0) {
      return;
    }
    for (int i = echoCount - 1; i > 0; --i) {
      buf[(size_t)i][(size_t)index] = buf[(size_t)(i - 1)][(size_t)index] * amp;
    }
    buf[0][(size_t)index] = val * amp;
    _written = true;
  }

  float getSample(int repeatCount) const {
    if (repeatCount < 0 || repeatCount >= echoCount || index >= bufSize) {
      return 0.0f;
    }
    return buf[(size_t)repeatCount][(size_t)index];
  }

  void updateParam(float sec, int count) {
    if (!juce::exactlyEqual(echoTime, sec) || echoCount != count) {
      echoTime = sec;
      echoCount = count;
      init();
    }
  }

  void cycle() {
    index += 1;
    if (index >= bufSize) {
      index = 0;
    }
  }

 private:
  bool isPreallocated() const { return maxEchoTime > 0.0f && maxEchoCount > 0; }
  int capacityFor(float sec) const { return std::max(0, (int)((float)sampleRate * sec)); }

  void reserveMax() {
    if (!isPreallocated()) {
      return;
    }
    const auto capacity = capacityFor(maxEchoTime);
    if ((int)buf.size() < maxEchoCount) {
      buf.resize((size_t)maxEchoCount);
    }
    for (auto& b : buf) {
      if ((int)b.size() < capacity) {
        b.resize((size_t)capacity);
      }
    }
  }

  std::vector<std::vector<float>> buf;
  int sampleRate = 44100;
  int echoCount = 0;
  float echoTime = 0.0f;
  float maxEchoTime = 0.0f;
  int maxEchoCount = 0;

  int bufSize = 0;
  int index = 0;
  bool _written = true;
};

// エコー有効時、リリース終了（音量 0）からエコーの写しが鳴り終わるまでの時間を数える。
// reset() から cycle() を time 秒分呼ぶと isEnded() になる
class EchoTail {
 public:
  void setTime(float seconds) {
    if (!juce::exactlyEqual(seconds, _time)) {
      _time = seconds;
      updateIncrement();
    }
  }
  void reset() { _timer = 0.0f; }
  void cycle(float sampleRate) {
    if (!juce::exactlyEqual(sampleRate, _sampleRate)) {
      _sampleRate = sampleRate;
      updateIncrement();
    }
    if (_timer < 1.0f) {
      _timer += _inc;
    }
  }
  bool isEnded() const { return _timer >= 1.0f; }

 private:
  // 時間 0 は 1 サンプルで終わる扱い（サンプルレート未設定の間も 0 除算しない）
  void updateIncrement() { _inc = (_sampleRate > 0.0f && _time > 0.0f) ? 1.0f / (_sampleRate * _time) : 1.0f; }

  float _time = 0.0f, _sampleRate = 0.0f, _inc = 0.0f, _timer = 0.0f;
};
