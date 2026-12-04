#pragma once

#include <JuceHeader.h>
#include "SynthParameters.h"

class Waveforms {
 public:
  Waveforms();
  void init();
  void setSampleRate(double sampleRate);
  float nesTriangle(float angle);
  float nesSquare(float angle);
  float nesSquare25(float angle);
  float nesSquare125(float angle);
  float sine(float angle);
  float roughSine(float angle);
  float saw(float angle);
  float roughSaw(float angle);
  float square(float angle);
  float square25(float angle);
  float square125(float angle);
  float triangle(float angle);
  float longNoise(const float angleDelta);
  float shortNoise(const float angleDelta);
  float noise(const float angleDelta);
  float lobitNoise(const float angleDelta);
  float waveformMemory(float angle,
                       WaveformMemoryParameters* _waveformMemoryParamsPtr);

 private:
  static float quantize(float sample, int qNum);
  static void checkAngleRange(float& angle);
  // 0 <= angle <= highUntil で +1、それ以外 -1 のパルス波（デューティ比 = highUntil / 2π）
  static float pulse(float angle, float highUntil);
  bool advanceNoiseClock(float angleDelta);
  float high_pass(float in);

  std::uint16_t _longNoizeReg = 0x0002;
  std::uint16_t _shortNoizeReg = 0x0002;

  float _noiseVal = 0.0f;
  float _noisePhase = 0.0f;
  double _capacitor = 0.0;
  double _hpfCoeff = 0.996;
  Random _rand;
};
