#include <JuceHeader.h>

#include <set>

#include "TestHelpers.h"
#include "DSP/Waveforms.h"

namespace {
const float TWO_PI = MathConstants<float>::twoPi;
const float PI = MathConstants<float>::pi;

// 1呼び出しで必ずちょうど1回ノイズのクロックが進む角度差（16/2π 倍して 2.0）
const float ONE_CLOCK_DELTA = TWO_PI / 8.0f;

template <typename Fn>
std::vector<float> generate(int count, Fn&& fn) {
  std::vector<float> v((size_t)count);
  for (int i = 0; i < count; ++i) {
    v[(size_t)i] = fn();
  }
  return v;
}

bool hasPeriod(const std::vector<float>& seq, int period, int start, int length) {
  for (int i = start; i < start + length; ++i) {
    if (!exactlyEqual(seq[(size_t)i], seq[(size_t)(i + period)])) {
      return false;
    }
  }
  return true;
}

int countChanges(const std::vector<float>& seq) {
  int changes = 0;
  for (size_t i = 1; i < seq.size(); ++i) {
    if (!exactlyEqual(seq[i], seq[i - 1])) {
      ++changes;
    }
  }
  return changes;
}
}  // namespace

class WaveformsTests : public UnitTest {
 public:
  WaveformsTests() : UnitTest("Waveforms", "DSP") {}

  void runTest() override {
    beginTest("Pure waveforms stay within [-1, 1]");
    {
      Waveforms w;
      bool ok = true;
      for (int i = 0; i <= 4096; ++i) {
        const float a = TWO_PI * (float)i / 4096.0f;
        for (float v : {w.sine(a), w.saw(a), w.square(a), w.square25(a), w.square125(a), w.triangle(a),
                        w.stepTriangle(a)}) {
          ok = ok && std::isfinite(v) && v >= -1.0f && v <= 1.0f;
        }
      }
      expect(ok, "some waveform sample left [-1, 1]");
    }

    beginTest("Key points of the basic shapes");
    {
      Waveforms w;
      expectWithinAbsoluteError(w.sine(PI / 2), 1.0f, 1e-6f);
      expectEquals(w.square(0.5f), 1.0f);
      expectEquals(w.square(4.0f), -1.0f);
      expectEquals(w.square25(1.0f), 1.0f);
      expectEquals(w.square25(2.0f), -1.0f);
      expectEquals(w.square125(0.7f), 1.0f);
      expectEquals(w.square125(0.9f), -1.0f);
      expectWithinAbsoluteError(w.triangle(0.0f), 0.0f, 1e-6f);
      expectWithinAbsoluteError(w.triangle(PI / 2), 1.0f, 1e-5f);
      expectWithinAbsoluteError(w.triangle(PI), 0.0f, 1e-5f);
      expectWithinAbsoluteError(w.triangle(3 * PI / 2), -1.0f, 1e-5f);
      expectWithinAbsoluteError(w.saw(PI / 2), 0.5f, 1e-5f);
      expectWithinAbsoluteError(w.saw(3 * PI / 2), -0.5f, 1e-5f);
    }

    beginTest("Angles outside [0, 2pi) wrap (including negative angles)");
    {
      Waveforms w;
      bool ok = true;
      for (int i = 0; i < 64; ++i) {
        const float a = 0.05f + TWO_PI * (float)i / 64.0f * 0.98f;
        for (int k : {-3, -1, 1, 2, 5}) {
          const float shifted = a + TWO_PI * (float)k;
          ok = ok && std::abs(w.sine(shifted) - w.sine(a)) < 2e-3f;
          ok = ok && std::abs(w.saw(shifted) - w.saw(a)) < 2e-3f;
          ok = ok && std::abs(w.triangle(shifted) - w.triangle(a)) < 2e-3f;
        }
      }
      expect(ok, "wrapped angle produced a different value");
      expectWithinAbsoluteError(w.sine(-PI / 2), -1.0f, 1e-5f);
      expect(std::isfinite(w.saw(-1000.0f)) && std::abs(w.saw(-1000.0f)) <= 1.0f);
    }

    beginTest("Rough custom templates are quantized like v2 Rough_Sine / Rough_Saw");
    {
      // 1/4 刻みの値は 0〜15 で偶数（+1 だけは上限の 15 に丸まる）
      bool sineOk = true, sawOk = true;
      for (auto v : Wave::roughSineTemplate()) {
        sineOk = sineOk && (v == 15 || v % 2 == 0);
      }
      for (auto v : Wave::roughSawTemplate()) {
        sawOk = sawOk && (v == 15 || v % 4 == 0);
      }
      expect(sineOk, "rough sine template is not on a 1/4 grid");
      expect(sawOk, "rough saw template is not on a 1/2 grid");
      expectEquals(Wave::roughSineTemplate()[0], 8);
      expectEquals(Wave::roughSineTemplate()[8], 15);
      expectEquals(Wave::roughSineTemplate()[24], 0);
    }

    beginTest("render() picks the shape of the slot");
    {
      Waveforms w;
      for (float a : {0.3f, 1.2f, 2.5f, 4.0f, 5.5f}) {
        expectEquals(w.render(Wave::Slot::builtin(Wave::Shape::Square25), a, 0.01f), w.square25(a));
        expectEquals(w.render(Wave::Slot::builtin(Wave::Shape::StepTriangle), a, 0.01f), w.stepTriangle(a));
        expectEquals(w.render(Wave::Slot::builtin(Wave::Shape::Saw), a, 0.01f), w.saw(a));
        const auto tmpl = Wave::roughSineTemplate();
        expectEquals(w.render(Wave::Slot::customOf(tmpl), a, 0.01f), Waveforms::custom(a, tmpl));
      }
    }

    beginTest("Step triangle has 16 quantized levels");
    {
      Waveforms w;
      std::set<int> levels;
      bool onGrid = true;
      for (int i = 0; i < 4096; ++i) {
        const float v = w.stepTriangle(TWO_PI * (float)i / 4096.0f);
        const float scaled = (v + 1.0f) * 7.5f;  // 0..15
        onGrid = onGrid && std::abs(scaled - std::round(scaled)) < 1e-4f;
        levels.insert((int)std::round(scaled));
      }
      expect(onGrid, "triangle sample is off the 4-bit grid");
      expectEquals((int)levels.size(), 16);
      expectEquals(*levels.begin(), 0);
      expectEquals(*levels.rbegin(), 15);
    }

    beginTest("Noise clock is proportional to pitch and ignores the sign of delta");
    {
      const int n = 20000;
      const float delta = 0.01f;
      const float clocksPerCall = delta * 16.0f / TWO_PI;
      Waveforms w1, w2, w3;
      const int c1 = countChanges(generate(n, [&] { return w1.noise(delta); }));
      const int c2 = countChanges(generate(n, [&] { return w2.noise(delta * 2.0f); }));
      const int c3 = countChanges(generate(n, [&] { return w3.noise(-delta); }));
      const int expected = (int)(n * clocksPerCall);
      expect(std::abs(c1 - expected) <= 3, "clock count " + String(c1) + " expected ~" + String(expected));
      expect(std::abs(c2 - 2 * expected) <= 6, "double pitch should clock twice as often: " + String(c2));
      expect(std::abs(c3 - c1) <= 3, "negative delta should clock like positive: " + String(c3));
    }

    beginTest("Noise holds its value between clocks");
    {
      Waveforms w;
      const auto seq = generate(1000, [&] { return w.longNoise(TWO_PI / 64.0f); });  // 4 呼び出しで1クロック
      const int changes = countChanges(seq);
      expect(changes <= 1000 / 4 + 1, "noise changed more often than its clock: " + String(changes));
    }

    beginTest("Lo-bit noise uses exactly 5 levels");
    {
      Waveforms w;
      std::set<float> values;
      for (int i = 0; i < 5000; ++i) {
        values.insert(w.lobitNoise(ONE_CLOCK_DELTA));
      }
      expectEquals((int)values.size(), 5);
      const std::set<float> expected{-1.0f, -0.5f, 0.0f, 0.5f, 1.0f};
      expect(values == expected, "unexpected lo-bit noise levels");
    }

    beginTest("Random noise stays within [-1, 1]");
    {
      Waveforms w;
      bool ok = true;
      for (int i = 0; i < 5000; ++i) {
        const float v = w.noise(ONE_CLOCK_DELTA);
        ok = ok && v >= -1.0f && v <= 1.0f;
      }
      expect(ok);
    }

    beginTest("NES long noise LFSR has period 32767");
    {
      Waveforms w;
      const int period = 32767;
      const auto seq = generate(period * 2 + 2000, [&] { return w.longNoise(ONE_CLOCK_DELTA); });
      bool binary = true;
      for (auto v : seq) {
        binary = binary && (exactlyEqual(v, 1.0f) || exactlyEqual(v, -1.0f));
      }
      expect(binary, "long noise must be +-1");
      expect(hasPeriod(seq, period, 1000, period), "sequence does not repeat after 32767 clocks");
      for (int divisor : {7, 31, 151}) {
        expect(!hasPeriod(seq, period / divisor, 1000, period), "unexpected shorter period " + String(period / divisor));
      }
    }

    beginTest("NES short noise LFSR has period 93");
    {
      Waveforms w;
      const auto seq = generate(2000, [&] { return w.shortNoise(ONE_CLOCK_DELTA); });
      expect(hasPeriod(seq, 93, 200, 600), "short noise does not repeat after 93 clocks");
      expect(!hasPeriod(seq, 31, 200, 600), "short noise repeats after 31 clocks");
      expect(!hasPeriod(seq, 3, 200, 600), "short noise repeats after 3 clocks");
      expect(countChanges(seq) > 100, "short noise is stuck");
    }

    beginTest("init() resets noise state so voices start identically");
    {
      Waveforms a, b;
      for (int i = 0; i < 123; ++i) {
        a.longNoise(ONE_CLOCK_DELTA);
      }
      a.init();
      b.init();
      // LFSR のレジスタは連続させる仕様なので、比較するのは保持値とクロック位相だけ
      expectEquals(a.longNoise(0.0f), 0.0f);
      expectEquals(b.longNoise(0.0f), 0.0f);
    }

    beginTest("NES square high-pass is sample-rate independent");
    {
      const double fc = 56.3;
      const double t = 0.005;
      float results[2] = {};
      const double rates[2] = {44100.0, 96000.0};
      for (int r = 0; r < 2; ++r) {
        Waveforms w;
        w.setSampleRate(rates[r]);
        const int n = (int)std::round(rates[r] * t);
        float v = 0.0f;
        for (int i = 0; i <= n; ++i) {
          v = w.dcBlock(w.square(0.1f));  // 常に High 側
        }
        results[r] = v;
      }
      const auto expected = (float)std::exp(-MathConstants<double>::twoPi * fc * t);
      expectWithinAbsoluteError(results[0], expected, 0.01f);
      expectWithinAbsoluteError(results[1], expected, 0.01f);
      expectWithinAbsoluteError(results[0], results[1], 0.01f);
    }

    beginTest("NES square output is bounded and DC free over time");
    {
      Waveforms w;
      w.setSampleRate(48000.0);
      const float delta = TWO_PI * 440.0f / 48000.0f;
      float angle = 0.0f;
      double sum = 0.0;
      float maxAbs = 0.0f;
      const int n = 48000;
      for (int i = 0; i < n; ++i) {
        const float v = w.dcBlock(w.square25(angle));
        angle = std::fmod(angle + delta, TWO_PI);
        if (i >= n / 2) {
          sum += v;
        }
        maxAbs = std::max(maxAbs, std::abs(v));
      }
      expect(maxAbs <= 2.0f, "high-passed square exceeded 2.0: " + String(maxAbs));
      expectWithinAbsoluteError((float)(sum / (n / 2)), 0.0f, 0.02f);
    }
  }
};

class CustomWaveTests : public UnitTest {
 public:
  CustomWaveTests() : UnitTest("Custom wave", "DSP") {}

  void runTest() override {
    Wave::CustomSamples samples{};

    beginTest("Each of the 32 samples maps to its angle range");
    {
      for (int i = 0; i < Wave::CUSTOM_LENGTH; ++i) {
        samples[(size_t)i] = i % 16;
      }
      bool ok = true;
      for (int i = 0; i < Wave::CUSTOM_LENGTH; ++i) {
        const float angle = ((float)i + 0.5f) * TWO_PI / (float)Wave::CUSTOM_LENGTH;
        const float expected = (float)(i % 16) / 8.0f - 1.0f;
        ok = ok && std::abs(Waveforms::custom(angle, samples) - expected) < 1e-6f;
      }
      expect(ok, "sample/angle mapping mismatch");
    }

    beginTest("Output range is [-1, 0.875]");
    {
      samples[0] = 0;
      samples[1] = 15;
      expectEquals(Waveforms::custom(0.01f, samples), -1.0f);
      expectEquals(Waveforms::custom(TWO_PI / 32.0f * 1.5f, samples), 0.875f);
      samples[2] = 99;  // 範囲外の値も 15 として扱う
      expectEquals(Waveforms::custom(TWO_PI / 32.0f * 2.5f, samples), 0.875f);
    }

    beginTest("Edge angles never index out of range");
    {
      samples[Wave::CUSTOM_LENGTH - 1] = 7;
      expectEquals(Waveforms::custom(std::nextafter(TWO_PI, 0.0f), samples), 7.0f / 8.0f - 1.0f);
      expect(std::isfinite(Waveforms::custom(TWO_PI, samples)));
      expect(std::isfinite(Waveforms::custom(-0.0001f, samples)));
      expect(std::isfinite(Waveforms::custom(1e6f, samples)));
    }
  }
};

static WaveformsTests waveformsTests;
static CustomWaveTests customWaveTests;
