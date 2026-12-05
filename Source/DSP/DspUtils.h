#pragma once

#include <math.h>
#include <JuceHeader.h>

#include <cstdint>
#include <cstring>

// 2^x の高速版（毎サンプルのピッチ計算用）。std::pow(2, x) との相対誤差は 2e-7 程度。
// x = n + f (n は整数, |f| <= 0.5) に分け、2^f = e^(f ln2) を6次のテイラー展開で、
// 2^n は指数部のビットを直接組み立てて求める。|x| >= 126 は丸める。
inline float fastExp2(float x) {
  x = juce::jlimit(-126.0f, 126.0f, x);
  const int n = (int)(x + 128.5f) - 128;  // round(x)（負数でも正しく丸める）
  const float t = (x - (float)n) * 0.69314718f;  // f * ln2, |t| <= 0.347
  const float p =
      1.0f + t * (1.0f + t * (0.5f + t * (1.0f / 6.0f + t * (1.0f / 24.0f + t * (1.0f / 120.0f + t * (1.0f / 720.0f))))));
  const std::uint32_t bits = (std::uint32_t)(n + 127) << 23;
  float scale;
  std::memcpy(&scale, &bits, sizeof(scale));
  return p * scale;
}

/*
--------------------------------------------------------------------------------
CMyFilter
http://vstcpp.wpblog.jp/?page_id=523
--------------------------------------------------------------------------------
*/
class CMyFilter {
 private:
  float a0, a1, a2, b0, b1, b2;
  float out1, out2;
  float in1, in2;

  static const int32_t MAX_SIZE = 960;

 public:
  inline CMyFilter();

  inline float Process(float in);

  inline void LowPass(float freq, float q, float samplerate = 44100.0f);
  inline void HighPass(float freq, float q, float samplerate = 44100.0f);
  inline void BandPass(float freq, float bw, float samplerate = 44100.0f);
  inline void Notch(float freq, float bw, float samplerate = 44100.0f);
  inline void LowShelf(float freq, float q, float gain,
                       float samplerate = 44100.0f);
  inline void HighShelf(float freq, float q, float gain,
                        float samplerate = 44100.0f);
  inline void Peaking(float freq, float bw, float gain,
                      float samplerate = 44100.0f);
  inline void AllPass(float freq, float q, float samplerate = 44100.0f);

 private:
  // RBJ Cookbook 形式 (b: 分子, a: 分母) の係数を Process() の形式に正規化して設定する。
  // Process() は out = a0*in + a1*in1 + a2*in2 + b1*out1 + b2*out2（a: 分子, b: 符号反転済み分母）
  inline void setRbj(float nb0, float nb1, float nb2, float da0, float da1, float da2) {
    a0 = nb0 / da0;
    a1 = nb1 / da0;
    a2 = nb2 / da0;
    b0 = 1.0f;
    b1 = -da1 / da0;
    b2 = -da2 / da0;
  }
};

CMyFilter::CMyFilter() {
  a0 = 1.0f;
  a1 = 0.0f;
  a2 = 0.0f;
  b0 = 1.0f;
  b1 = 0.0f;
  b2 = 0.0f;

  in1 = 0.0f;
  in2 = 0.0f;

  out1 = 0.0f;
  out2 = 0.0f;
};

float CMyFilter::Process(float in) {
  float out = a0 * in + a1 * in1 + a2 * in2 + b1 * out1 + b2 * out2;

  in2 = in1;
  in1 = in;

  out2 = out1;
  out1 = out;

  return out;
}

void CMyFilter::LowPass(float fc, float q, float fs) {
  float pi = 3.14159265f;
  float p1, p2;
  float wc;
  float fc_a;

  fc_a = tan(pi * fc / fs) / (2 * pi);
  wc = 2 * pi * fc_a;

  p1 = 1 + wc / q + wc * wc;
  p2 = 1 - wc / q + wc * wc;
  a0 = (wc * wc) / p1;
  a1 = 2 * (wc * wc) / p1;
  a2 = a0;
  b0 = 1;
  b1 = -2 * (wc * wc - 1) / p1;
  b2 = -p2 / p1;
}

void CMyFilter::HighPass(float freq, float q, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float alpha = sin(omega) / (2.0f * q);

  const float da0 = 1.0f + alpha;
  const float da1 = -2.0f * cos(omega);
  const float da2 = 1.0f - alpha;
  const float nb0 = (1.0f + cos(omega)) / 2.0f;
  const float nb1 = -(1.0f + cos(omega));
  const float nb2 = (1.0f + cos(omega)) / 2.0f;
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

void CMyFilter::BandPass(float freq, float bw, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float alpha = sin(omega) * sinh(log(2.0f) / 2.0f * bw * omega / sin(omega));

  const float da0 = 1.0f + alpha;
  const float da1 = -2.0f * cos(omega);
  const float da2 = 1.0f - alpha;
  const float nb0 = alpha;
  const float nb1 = 0.0f;
  const float nb2 = -alpha;
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

void CMyFilter::Notch(float freq, float bw, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float alpha = sin(omega) * sinh(log(2.0f) / 2.0f * bw * omega / sin(omega));

  const float da0 = 1.0f + alpha;
  const float da1 = -2.0f * cos(omega);
  const float da2 = 1.0f - alpha;
  const float nb0 = 1.0f;
  const float nb1 = -2.0f * cos(omega);
  const float nb2 = 1.0f;
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

void CMyFilter::LowShelf(float freq, float q, float gain, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float A = pow(10.0f, (gain / 40.0f));
  float beta = sqrt(A) / q;

  const float da0 = (A + 1.0f) + (A - 1.0f) * cos(omega) + beta * sin(omega);
  const float da1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cos(omega));
  const float da2 = (A + 1.0f) + (A - 1.0f) * cos(omega) - beta * sin(omega);
  const float nb0 = A * ((A + 1.0f) - (A - 1.0f) * cos(omega) + beta * sin(omega));
  const float nb1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cos(omega));
  const float nb2 = A * ((A + 1.0f) - (A - 1.0f) * cos(omega) - beta * sin(omega));
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

void CMyFilter::HighShelf(float freq, float q, float gain, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float A = pow(10.0f, (gain / 40.0f));
  float beta = sqrt(A) / q;

  const float da0 = (A + 1.0f) - (A - 1.0f) * cos(omega) + beta * sin(omega);
  const float da1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cos(omega));
  const float da2 = (A + 1.0f) - (A - 1.0f) * cos(omega) - beta * sin(omega);
  const float nb0 = A * ((A + 1.0f) + (A - 1.0f) * cos(omega) + beta * sin(omega));
  const float nb1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cos(omega));
  const float nb2 = A * ((A + 1.0f) + (A - 1.0f) * cos(omega) - beta * sin(omega));
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

void CMyFilter::Peaking(float freq, float bw, float gain, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float alpha = sin(omega) * sinh(log(2.0f) / 2.0f * bw * omega / sin(omega));
  float A = pow(10.0f, (gain / 40.0f));

  const float da0 = 1.0f + alpha / A;
  const float da1 = -2.0f * cos(omega);
  const float da2 = 1.0f - alpha / A;
  const float nb0 = 1.0f + alpha * A;
  const float nb1 = -2.0f * cos(omega);
  const float nb2 = 1.0f - alpha * A;
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

void CMyFilter::AllPass(float freq, float q, float samplerate) {
  float omega = 2.0f * 3.14159265f * freq / samplerate;
  float alpha = sin(omega) / (2.0f * q);

  const float da0 = 1.0f + alpha;
  const float da1 = -2.0f * cos(omega);
  const float da2 = 1.0f - alpha;
  const float nb0 = 1.0f - alpha;
  const float nb1 = -2.0f * cos(omega);
  const float nb2 = 1.0f + alpha;
  setRbj(nb0, nb1, nb2, da0, da1, da2);
}

// アップサンプリングされたバッファに4次Butterworth LPF(2段の双二次)を掛けてから間引く
class antiAliasFilter {
 public:
  static constexpr int MAX_CHANNELS = 8;

  antiAliasFilter() {}

  void prepare(std::int32_t sampleRate, std::int32_t upSamplingFactor) {
    _upSamplingFactor = std::max(1, upSamplingFactor);
    const float upRate = float(sampleRate) * (float)_upSamplingFactor;
    // カットオフは元のサンプルレートのナイキスト未満に抑える
    const float cutoff = std::min(20000.0f, 0.45f * (float)sampleRate);
    for (auto& ch : _stages) {
      ch[0] = CMyFilter();
      ch[1] = CMyFilter();
      ch[0].LowPass(cutoff, 0.5412f, upRate);
      ch[1].LowPass(cutoff, 1.3066f, upRate);
    }
  }

  void process(AudioBuffer<float> &buffer, const AudioBuffer<float> &upSampleBuffer) {
    const auto size = buffer.getNumSamples();
    const auto numChannels = std::min({buffer.getNumChannels(), upSampleBuffer.getNumChannels(), MAX_CHANNELS});
    jassert(upSampleBuffer.getNumSamples() >= size * _upSamplingFactor);

    for (auto ch = 0; ch < numChannels; ++ch) {
      const auto* in = upSampleBuffer.getReadPointer(ch);
      auto* out = buffer.getWritePointer(ch);
      auto& s = _stages[(size_t)ch];
      for (auto j = 0; j < size; ++j) {
        float y = 0.0f;
        for (auto k = 0; k < _upSamplingFactor; ++k) {
          const float v = s[1].Process(s[0].Process(in[j * _upSamplingFactor + k]));
          if (k == 0) {
            y = v;
          }
        }
        out[j] = y;
      }
    }
  }

 private:
  std::array<std::array<CMyFilter, 2>, MAX_CHANNELS> _stages;
  std::int32_t _upSamplingFactor = 1;
};