/*
  ==============================================================================

    ReverbFx.h
    エフェクト「リバーブ」。軽い残響（JUCE の juce::Reverb を土台にする）。
    エコーの後、クリッパーの前にかける。量 0（既定）では処理しない。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class ReverbFx {
 public:
  struct Settings {
    float size = 0.5f;     // 0〜1（部屋の大きさ）
    float damping = 0.5f;  // 0〜1（高域の減衰）
    float mix = 0.0f;      // 0〜1（0 で処理しない）
  };

  // maxBlockSize は濡れた音の作業用バッファの大きさ（これを超えるブロックは分けて処理する）
  void prepare(double sampleRate, int maxBlockSize);
  void reset();
  // buffer の先頭 2ch（ステレオ）にかける
  void process(juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s);

  // 量から乾いた音・濡れた音の倍率を決める（乾いた音は 1 → 0.5、濡れた音は 0 → 1）
  static float dryGain(float mix) { return 1.0f - 0.5f * mix; }
  static float wetGain(float mix) { return mix; }

 private:
  void processChunk(float* left, float* right, int numSamples);

  juce::Reverb _reverb;
  juce::AudioBuffer<float> _wet;
  juce::SmoothedValue<float> _mix;
  bool _wasActive = false;
};
