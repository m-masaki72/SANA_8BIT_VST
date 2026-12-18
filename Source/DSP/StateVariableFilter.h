/*
  ==============================================================================

    StateVariableFilter.h
    V3 のボイスごとのフィルタ（Cutoff 行）。TPT 型の State Variable Filter
    （Zavalishin / Cytomic の形）。係数を毎サンプル変えても安定する。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <cmath>

class StateVariableFilter {
 public:
  enum class Type { LowPass, HighPass, BandPass };

  static constexpr float CUTOFF_HZ_MIN = 20.0f;
  static constexpr float CUTOFF_HZ_MAX = 20000.0f;
  static constexpr float RESONANCE_MAX = 0.98f;  // 1 で発振するので手前で止める

  // Cutoff 行の 0〜100 を周波数へ（指数: 0 → 20 Hz、100 → 20 kHz）
  static float cutoffToHz(float cutoff) {
    const float t = juce::jlimit(0.0f, 100.0f, cutoff) / 100.0f;
    return CUTOFF_HZ_MIN * std::pow(CUTOFF_HZ_MAX / CUTOFF_HZ_MIN, t);
  }

  void setType(Type type) { _type = type; }

  // resonance は 0〜1（0 でゆるやか、1 に近いほど鋭い）
  void setCoefficients(float cutoffHz, float resonance, float sampleRate) {
    // ナイキストに近づけすぎると tan が発散するので 0.49 倍で止める
    const float hz = juce::jlimit(CUTOFF_HZ_MIN, sampleRate * 0.49f, cutoffHz);
    const float g = std::tan(juce::MathConstants<float>::pi * hz / sampleRate);
    _k = 2.0f - 2.0f * juce::jlimit(0.0f, RESONANCE_MAX, resonance);
    _a1 = 1.0f / (1.0f + g * (g + _k));
    _a2 = g * _a1;
    _a3 = g * _a2;
  }

  void reset() { _ic1 = _ic2 = 0.0f; }

  float process(float v0) {
    const float v3 = v0 - _ic2;
    const float v1 = _a1 * _ic1 + _a2 * v3;
    const float v2 = _ic2 + _a2 * _ic1 + _a3 * v3;
    _ic1 = 2.0f * v1 - _ic1;
    _ic2 = 2.0f * v2 - _ic2;
    switch (_type) {
      case Type::HighPass:
        return v0 - _k * v1 - v2;
      case Type::BandPass:
        return v1;
      case Type::LowPass:
        break;
    }
    return v2;
  }

 private:
  Type _type = Type::LowPass;
  float _k = 2.0f, _a1 = 1.0f, _a2 = 0.0f, _a3 = 0.0f;
  float _ic1 = 0.0f, _ic2 = 0.0f;
};

// ステップの切り替わりで値が飛ばないよう、短い時間でなめらかにつなぐ（1 次の指数）
class ValueSmoother {
 public:
  void prepare(float sampleRate, float seconds) {
    const float n = juce::jmax(1.0f, sampleRate * seconds);
    _coeff = 1.0f - std::exp(-1.0f / n);
  }
  void reset(float value) { _value = value; }
  float next(float target) {
    _value += (target - _value) * _coeff;
    return _value;
  }
  float current() const { return _value; }

 private:
  float _coeff = 1.0f, _value = 0.0f;
};
