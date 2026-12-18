#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/StateVariableFilter.h"

#include <cmath>

namespace {
constexpr float SR = 88200.0f;  // ボイスは 2 倍オーバーサンプリングで処理する

// 正弦波を通し、後半の振幅（RMS × √2）を返す
float sineGain(StateVariableFilter::Type type, float hz, float cutoffHz, float resonance) {
  StateVariableFilter f;
  f.setType(type);
  f.setCoefficients(cutoffHz, resonance, SR);
  const int n = (int)SR / 2;
  double sum = 0.0;
  int count = 0;
  for (int i = 0; i < n; ++i) {
    const float x = std::sin(2.0f * juce::MathConstants<float>::pi * hz * (float)i / SR);
    const float y = f.process(x);
    if (i >= n / 2) {
      sum += (double)y * (double)y;
      ++count;
    }
  }
  return (float)std::sqrt(2.0 * sum / (double)count);
}
}  // namespace

class StateVariableFilterTests : public UnitTest {
 public:
  StateVariableFilterTests() : UnitTest("StateVariableFilter", "DSP") {}

  void runTest() override {
    using Type = StateVariableFilter::Type;

    beginTest("Low-pass passes lows and cuts highs");
    {
      expectWithinAbsoluteError(sineGain(Type::LowPass, 100.0f, 2000.0f, 0.0f), 1.0f, 0.02f);
      expect(sineGain(Type::LowPass, 16000.0f, 1000.0f, 0.0f) < 0.01f);
    }

    beginTest("High-pass cuts lows and passes highs");
    {
      expect(sineGain(Type::HighPass, 50.0f, 2000.0f, 0.0f) < 0.01f);
      expectWithinAbsoluteError(sineGain(Type::HighPass, 16000.0f, 500.0f, 0.0f), 1.0f, 0.02f);
    }

    beginTest("Band-pass peaks at the cutoff");
    {
      const float atCutoff = sineGain(Type::BandPass, 1000.0f, 1000.0f, 0.5f);
      expect(atCutoff > sineGain(Type::BandPass, 100.0f, 1000.0f, 0.5f) * 4.0f);
      expect(atCutoff > sineGain(Type::BandPass, 10000.0f, 1000.0f, 0.5f) * 4.0f);
    }

    beginTest("Resonance raises the level at the cutoff");
    {
      const float flat = sineGain(Type::LowPass, 1000.0f, 1000.0f, 0.0f);
      const float resonant = sineGain(Type::LowPass, 1000.0f, 1000.0f, 0.9f);
      expect(resonant > flat * 3.0f, "flat " + String(flat) + " resonant " + String(resonant));
    }

    beginTest("Changing the cutoff every sample stays stable");
    {
      StateVariableFilter f;
      f.setType(Type::LowPass);
      juce::Random rng(1);
      float peak = 0.0f;
      bool finite = true;
      for (int i = 0; i < 200000; ++i) {
        const float cutoff = (float)(i % 1000) / 10.0f;  // 0〜100 をのこぎり状に往復
        f.setCoefficients(StateVariableFilter::cutoffToHz(cutoff), 1.0f, SR);
        const float y = f.process(rng.nextFloat() * 2.0f - 1.0f);
        finite = finite && std::isfinite(y);
        peak = juce::jmax(peak, std::abs(y));
      }
      expect(finite);
      expect(peak < 100.0f, "peak " + String(peak));
    }

    beginTest("Cutoff 0-100 maps to 20 Hz - 20 kHz and is clamped below Nyquist");
    {
      expectWithinAbsoluteError(StateVariableFilter::cutoffToHz(0.0f), 20.0f, 1e-3f);
      expectWithinAbsoluteError(StateVariableFilter::cutoffToHz(100.0f), 20000.0f, 0.5f);
      expectWithinAbsoluteError(StateVariableFilter::cutoffToHz(50.0f), std::sqrt(20.0f * 20000.0f), 0.5f);
      expectEquals(StateVariableFilter::cutoffToHz(-5.0f), StateVariableFilter::cutoffToHz(0.0f));

      // 低いサンプルレートでも 20 kHz 指定で発散しない
      StateVariableFilter f;
      f.setCoefficients(20000.0f, 0.5f, 22050.0f);
      float y = 0.0f;
      for (int i = 0; i < 1000; ++i) {
        y = f.process(i % 2 == 0 ? 1.0f : -1.0f);
      }
      expect(std::isfinite(y));
    }

    beginTest("ValueSmoother approaches the target without overshoot");
    {
      ValueSmoother s;
      s.prepare(1000.0f, 0.01f);  // 10 サンプルの時定数
      s.reset(0.0f);
      float v = 0.0f;
      for (int i = 0; i < 10; ++i) {
        v = s.next(1.0f);
        expect(v <= 1.0f);
      }
      expectWithinAbsoluteError(v, 1.0f - std::exp(-1.0f), 0.01f);
      for (int i = 0; i < 100; ++i) {
        v = s.next(1.0f);
      }
      expectWithinAbsoluteError(v, 1.0f, 1e-3f);
    }
  }
};

static StateVariableFilterTests stateVariableFilterTests;
