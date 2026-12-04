#include "Waveforms.h"

namespace {
const float HALF_PI = MathConstants<float>::halfPi;
const float ONE_PI = MathConstants<float>::pi;
const float TWO_PI = MathConstants<float>::twoPi;
// ノイズの更新レート = 発音周波数 * PITCH_SHIFT
const float PITCH_SHIFT = 16.0f;
// NES矩形波のDCカットHPFのカットオフ（従来の係数0.996 @ 88.2kHz 相当）
const double NES_HPF_CUTOFF_HZ = 56.3;
}  // namespace

Waveforms::Waveforms() {
  _rand.setSeedRandomly();
  init();
}

void Waveforms::init() {
  _noiseVal = 0.0f;
  _noisePhase = 0.0f;
  _capacitor = 0.0;
}

void Waveforms::setSampleRate(double sampleRate) {
  if (sampleRate > 0.0) {
    _hpfCoeff = std::exp(-MathConstants<double>::twoPi * NES_HPF_CUTOFF_HZ / sampleRate);
  }
}

float Waveforms::sine(float angle) {
  checkAngleRange(angle);

  return sinf(angle);
}

float Waveforms::roughSine(float angle) {
  return quantize(sine(angle), 4);
}

float Waveforms::saw(float angle) {
  checkAngleRange(angle);

  if (angle <= ONE_PI) {
    return (angle / ONE_PI);
  } else {
    return -2.0f + (angle / ONE_PI);
  }
}

float Waveforms::roughSaw(float angle) {
  return quantize(saw(angle), 2);
}

float Waveforms::square(float angle) {
  checkAngleRange(angle);

  if (angle <= ONE_PI) {
    return 1.0f;
  } else {
    return -1.0f;
  }
}

float Waveforms::square25(float angle) {
  checkAngleRange(angle);

  if (angle <= HALF_PI) {
    return 1.0f;
  } else {
    return -1.0f;
  }
}

float Waveforms::square125(float angle) {
  checkAngleRange(angle);

  if (angle <= HALF_PI / 2) {
    return 1.0f;
  } else {
    return -1.0f;
  }
}

float Waveforms::triangle(float angle) {
  checkAngleRange(angle);

  if (angle <= HALF_PI) {
    return (angle / HALF_PI);
  } else if (angle > HALF_PI && angle <= (ONE_PI + HALF_PI)) {
    return 2.0f - (2.0f * angle / ONE_PI);
  } else {
    return -4.0f + (angle / HALF_PI);
  }
}

// ノイズ更新クロック。小数位相で進めるので高音域でもピッチが量子化されない
bool Waveforms::advanceNoiseClock(float angleDelta) {
  _noisePhase += std::abs(angleDelta) * PITCH_SHIFT / TWO_PI;
  if (_noisePhase >= 1.0f) {
    _noisePhase -= std::floor(_noisePhase);
    return true;
  }
  return false;
}

// NESの長周期ノイズの再現
float Waveforms::longNoise(const float angleDelta) {
  if (advanceNoiseClock(angleDelta)) {
    std::uint16_t result =
        ((_longNoizeReg & (0x0002)) >> 1) ^ ((_longNoizeReg & (0x0004)) >> 2);
    result = result << 15;
    _longNoizeReg = (_longNoizeReg >> 1) | result;
    _noiseVal = (_longNoizeReg & 0x0001) * 2.0f - 1.0f;
  }
  return _noiseVal;
}

// NESの短周期ノイズの再現
float Waveforms::shortNoise(const float angleDelta) {
  if (advanceNoiseClock(angleDelta)) {
    std::uint16_t result =
        ((_shortNoizeReg & (0x0002)) >> 1) ^ ((_shortNoizeReg & (0x00B0)) >> 7);
    result = result << 15;
    _shortNoizeReg = (_shortNoizeReg >> 1) | result;
    _noiseVal = (_shortNoizeReg & 0x0001) * 2.0f - 1.0f;
  }
  return _noiseVal;
}

float Waveforms::noise(const float angleDelta) {
  if (advanceNoiseClock(angleDelta)) {
    _noiseVal = _rand.nextFloat() * 2.0f - 1.0f;
  }
  return _noiseVal;
}

// 乱数を時間軸と振幅軸側でクオンタイズしたもの（5段階を等確率で出す）
float Waveforms::lobitNoise(const float angleDelta) {
  if (advanceNoiseClock(angleDelta)) {
    _noiseVal = _rand.nextInt(5) * 0.5f - 1.0f;
  }
  return _noiseVal;
}

float Waveforms::nesSquare(float angle) {
  checkAngleRange(angle);

  if (angle <= ONE_PI) {
    return high_pass(1.0f);
  } else {
    return high_pass(-1.0f);
  }
}

float Waveforms::nesSquare25(float angle) {
  checkAngleRange(angle);

  if (angle <= HALF_PI) {
    return high_pass(1.0f);
  } else {
    return high_pass(-1.0f);
  }
}

float Waveforms::nesSquare125(float angle) {
  checkAngleRange(angle);

  if (angle <= HALF_PI / 2) {
    return high_pass(1.0f);
  } else {
    return high_pass(-1.0f);
  }
}

float Waveforms::nesTriangle(float angle) {
  checkAngleRange(angle);

  if (angle < ONE_PI) {
    std::int32_t value = std::int32_t(angle / ONE_PI * 16) * 2;
    return (-1.0f + value / 15.0f);
  } else {
    std::int32_t value = std::int32_t((angle - ONE_PI) / ONE_PI * 16) * 2;
    return (1.0f - value / 15.0f);
  }
}

float Waveforms::waveformMemory(
    float angle, WaveformMemoryParameters* _waveformMemoryParamsPtr) {
  checkAngleRange(angle);

  // valの範囲を変換 0~15 -> -1.0~1.0
  auto index = jlimit(0, WAVESAMPLE_LENGTH - 1,
                      (std::int32_t)(angle * WAVESAMPLE_LENGTH / TWO_PI));
  std::int32_t val = jlimit(0, 15, _waveformMemoryParamsPtr->WaveSamplesArray[index]->get());
  return val / 8.0f - 1.0f;
}

// 4bitクオンタイズ関数 qNum * 2倍の数でクオンタイズする
float Waveforms::quantize(float sample, int qNum) {
  return round(sample * qNum) / qNum;
}

// 角度（ラジアン）を 0 <= angle < 2π の範囲に正規化する（負の値も扱う）
void Waveforms::checkAngleRange(float& angle) {
  if (angle >= TWO_PI || angle < 0.0f) {
    angle = fmodf(angle, TWO_PI);
    if (angle < 0.0f) {
      angle += TWO_PI;
    }
    if (angle >= TWO_PI) {
      angle = 0.0f;
    }
  }
}

float Waveforms::high_pass(float in) {
  auto out = in - _capacitor;
  _capacitor = in - out * _hpfCoeff;
  return (float)out;
}
