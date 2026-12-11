/*
  ==============================================================================

    Chorus.h
    エフェクト「コーラス」。揺れる遅延の写しを重ねて厚みを出す。
    揺れの深さを 0 にしてデチューンと左右の広がりを上げると、2 本重ねたようなダブラーになる
    （デチューンは遅延をのこぎり波で動かすピッチシフト。2 つの読み出しをハン窓でつなぐ）。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <vector>

class Chorus {
 public:
  struct Settings {
    float rateHz = 0.8f;   // 揺れの速さ
    float depth = 0.3f;    // 0〜1（遅延の揺れ幅。最大 DEPTH_MAX_MS）
    float detuneCents = 0.0f;  // 0 以上。左を上げ、右を下げる
    float width = 0.7f;    // 0〜1（左右の広がり）
    float mix = 0.0f;      // 0〜1（0 で処理しない）
  };

  static constexpr float BASE_DELAY_MS = 7.0f;
  static constexpr float DEPTH_MAX_MS = 8.0f;
  static constexpr float WINDOW_MS = 30.0f;  // デチューンの窓の長さ

  void prepare(double sampleRate);
  void reset();
  // buffer の先頭 2ch（ステレオ）にかける
  void process(juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s);

 private:
  struct Line {
    std::vector<float> data;
    float shiftPhase = 0.0f;  // デチューンの窓の位置（0〜1）
  };

  float read(const Line& line, float delaySamples) const;

  double _sampleRate = 44100.0;
  std::array<Line, 2> _lines;
  int _mask = 0;
  int _write = 0;
  float _lfoPhase = 0.0f;  // 0〜1
  bool _wasActive = false;
};
