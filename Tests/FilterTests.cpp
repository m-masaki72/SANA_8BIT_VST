#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/DspUtils.h"

namespace {
// 正弦波を通して後半の振幅（ピーク）を測る
float sineGain(CMyFilter& f, float freq, float sr, int samples = 8192) {
  float peakOut = 0.0f;
  for (int i = 0; i < samples; ++i) {
    const float x = std::sin(MathConstants<float>::twoPi * freq * (float)i / sr);
    const float y = f.Process(x);
    if (i > samples / 2) {
      peakOut = std::max(peakOut, std::abs(y));
    }
  }
  return peakOut;
}

float dcGain(CMyFilter& f, int samples = 8192) {
  float y = 0.0f;
  for (int i = 0; i < samples; ++i) {
    y = f.Process(1.0f);
  }
  return y;
}

// antiAliasFilter に upsampled 正弦波を通し、出力（元レート）の後半ピークを返す
float antiAliasGain(float freq, int sr, int factor) {
  antiAliasFilter aa;
  aa.prepare(sr, factor);
  const int n = 8192;
  AudioBuffer<float> up(2, n * factor);
  AudioBuffer<float> out(2, n);
  const float upRate = (float)(sr * factor);
  for (int ch = 0; ch < 2; ++ch) {
    for (int i = 0; i < n * factor; ++i) {
      up.setSample(ch, i, std::sin(MathConstants<float>::twoPi * freq * (float)i / upRate));
    }
  }
  aa.process(out, up);
  return sana_test::peak(out, n / 2, n);
}
}  // namespace

class FilterTests : public UnitTest {
 public:
  FilterTests() : UnitTest("Filters", "DSP") {}

  void runTest() override {
    const float sr = 48000.0f;

    beginTest("fastExp2 matches std::pow(2, x) within float precision");
    {
      double worst = 0.0;
      for (float x = -12.0f; x <= 12.0f; x += 0.001f) {
        const double ref = std::pow(2.0, (double)x);
        worst = std::max(worst, std::abs((double)fastExp2(x) - ref) / ref);
      }
      expectLessThan(worst, 3.0e-7);
      expectEquals(fastExp2(0.0f), 1.0f);
      expect(std::isfinite(fastExp2(1000.0f)) && fastExp2(-1000.0f) > 0.0f);
    }

    beginTest("Low-pass passes DC and attenuates near Nyquist");
    {
      CMyFilter lp;
      lp.LowPass(1000.0f, 0.707f, sr);
      expectWithinAbsoluteError(dcGain(lp), 1.0f, 1e-3f);
      CMyFilter lp2;
      lp2.LowPass(1000.0f, 0.707f, sr);
      expectLessThan(sineGain(lp2, 20000.0f, sr), 0.01f);
    }

    beginTest("Low-pass is about -3 dB at cutoff with Q=0.707");
    {
      CMyFilter lp;
      lp.LowPass(2000.0f, 0.7071f, sr);
      expectWithinAbsoluteError(sineGain(lp, 2000.0f, sr), 0.7071f, 0.03f);
    }

    beginTest("High-pass blocks DC and passes high frequencies");
    {
      CMyFilter hp;
      hp.HighPass(1000.0f, 0.707f, sr);
      expectWithinAbsoluteError(dcGain(hp), 0.0f, 1e-3f);
      CMyFilter hp2;
      hp2.HighPass(100.0f, 0.707f, sr);
      expectWithinAbsoluteError(sineGain(hp2, 10000.0f, sr), 1.0f, 0.02f);
    }

    beginTest("RBJ designs are normalized for Process()");
    {
      CMyFilter ap;
      ap.AllPass(1000.0f, 0.707f, sr);
      expectWithinAbsoluteError(sineGain(ap, 300.0f, sr), 1.0f, 0.02f);
      CMyFilter bp;
      bp.BandPass(1000.0f, 1.0f, sr);
      expectWithinAbsoluteError(sineGain(bp, 1000.0f, sr), 1.0f, 0.03f);
      CMyFilter bp2;
      bp2.BandPass(1000.0f, 1.0f, sr);
      expectWithinAbsoluteError(dcGain(bp2), 0.0f, 1e-3f);
      CMyFilter notch;
      notch.Notch(1000.0f, 1.0f, sr);
      expectLessThan(sineGain(notch, 1000.0f, sr), 0.02f);
      CMyFilter pk;
      pk.Peaking(1000.0f, 1.0f, 6.0f, sr);
      expectWithinAbsoluteError(sineGain(pk, 1000.0f, sr), Decibels::decibelsToGain(6.0f), 0.05f);
      CMyFilter ls;
      ls.LowShelf(500.0f, 0.707f, -12.0f, sr);
      expectWithinAbsoluteError(dcGain(ls), Decibels::decibelsToGain(-12.0f), 0.01f);
      CMyFilter hs;
      hs.HighShelf(500.0f, 0.707f, -12.0f, sr);
      expectWithinAbsoluteError(dcGain(hs), 1.0f, 0.01f);
    }

    beginTest("Filters stay stable and finite");
    {
      CMyFilter lp;
      lp.LowPass(20000.0f, 4.0f, sr);
      Random rng(1234);
      bool finite = true;
      float maxOut = 0.0f;
      for (int i = 0; i < 48000; ++i) {
        const float y = lp.Process(rng.nextFloat() * 2.0f - 1.0f);
        finite = finite && std::isfinite(y);
        maxOut = std::max(maxOut, std::abs(y));
      }
      expect(finite);
      expectLessThan(maxOut, 20.0f);
    }

    beginTest("Anti-alias filter passes the audio band");
    {
      expectWithinAbsoluteError(antiAliasGain(0.0f, 48000, 2), 0.0f, 1e-6f);
      expectWithinAbsoluteError(antiAliasGain(1000.0f, 48000, 2), 1.0f, 0.03f);
      expectWithinAbsoluteError(antiAliasGain(1000.0f, 44100, 2), 1.0f, 0.03f);
    }

    beginTest("Anti-alias filter passes DC with unity gain");
    {
      antiAliasFilter aa;
      aa.prepare(48000, 2);
      AudioBuffer<float> up(1, 8192 * 2);
      AudioBuffer<float> out(1, 8192);
      for (int i = 0; i < up.getNumSamples(); ++i) {
        up.setSample(0, i, 0.5f);
      }
      aa.process(out, up);
      expectWithinAbsoluteError(out.getSample(0, 8191), 0.5f, 1e-3f);
    }

    beginTest("Anti-alias filter removes content above the original Nyquist");
    {
      expectLessThan(antiAliasGain(40000.0f, 48000, 2), 0.1f);
      expectLessThan(antiAliasGain(35000.0f, 44100, 2), 0.1f);
    }

    beginTest("Anti-alias filter cutoff follows low sample rates");
    {
      // 22.05kHz 動作時は 0.45*sr ≒ 9.9kHz がカットオフ。15kHz は十分に落ちるはず
      expectLessThan(antiAliasGain(15000.0f, 22050, 2), 0.3f);
    }

    beginTest("Anti-alias filter with factor 1 is a plain low-pass");
    {
      expectWithinAbsoluteError(antiAliasGain(1000.0f, 48000, 1), 1.0f, 0.03f);
    }
  }
};

static FilterTests filterTests;
