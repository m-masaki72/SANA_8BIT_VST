#include <JuceHeader.h>

#include "../Source/DSP/Circuit.h"
#include "TestHelpers.h"

using sana_test::ProcessorFixture;

namespace {
constexpr double SR = 48000.0;
constexpr int LEN = 9600;

AudioBuffer<float> sine(float hz, float amp, int len = LEN) {
  AudioBuffer<float> b(2, len);
  for (int i = 0; i < len; ++i) {
    const float v = amp * std::sin(MathConstants<float>::twoPi * hz * (float)i / (float)SR);
    b.setSample(0, i, v);
    b.setSample(1, i, v);
  }
  return b;
}

AudioBuffer<float> run(const Circuit::Settings& s, AudioBuffer<float> in) {
  Circuit::Processor p;
  p.prepare(SR);
  // ブロックに分けて流す（ブロックの継ぎ目で状態が途切れないこと）
  for (int start = 0; start < in.getNumSamples(); start += 480) {
    const int n = std::min(480, in.getNumSamples() - start);
    AudioBuffer<float> block(in.getArrayOfWritePointers(), 2, start, n);
    p.process(block, n, s);
  }
  return in;
}

float maxDiff(const AudioBuffer<float>& a, const AudioBuffer<float>& b, int channel) {
  float m = 0.0f;
  for (int i = 0; i < a.getNumSamples(); ++i) {
    m = std::max(m, std::abs(a.getSample(channel, i) - b.getSample(channel, i)));
  }
  return m;
}

Circuit::Settings plain() { return Circuit::defaultsFor(Circuit::Model::None); }
}  // namespace

class CircuitTests : public UnitTest {
 public:
  CircuitTests() : UnitTest("Circuit", "DSP") {}

  void runTest() override {
    beginTest("Default settings leave the signal untouched");
    {
      const auto in = sine(440.0f, 0.5f);
      expect(Circuit::isTransparent(plain()));
      expectEquals(maxDiff(in, run(plain(), in), 0), 0.0f);
      auto off = Circuit::defaultsFor(Circuit::Model::GameBoy);
      off.mix = 0.0f;
      expect(Circuit::isTransparent(off));
      expectEquals(maxDiff(in, run(off, in), 0), 0.0f);
    }

    beginTest("Every model does something, stays finite and bounded");
    {
      const auto in = sine(220.0f, 0.8f);
      for (int m = 1; m < Circuit::MODEL_COUNT; ++m) {
        const auto s = Circuit::defaultsFor((Circuit::Model)m);
        expect(!Circuit::isTransparent(s));
        const auto out = run(s, in);
        expect(sana_test::allFinite(out));
        expect(maxDiff(in, out, 0) > 1e-3f, "model " + String(m) + " should change the sound");
        expect(sana_test::peak(out, 0, LEN) < 1.5f);
        // 左右に同じ音を入れたら同じ音が出る
        float lr = 0.0f;
        for (int i = 0; i < LEN; ++i) {
          lr = std::max(lr, std::abs(out.getSample(0, i) - out.getSample(1, i)));
        }
        expectEquals(lr, 0.0f);
      }
    }

    beginTest("Bits quantize to 2^(bits-1) levels");
    {
      auto s = plain();
      s.bits = 4;
      const auto out = run(s, sine(440.0f, 0.9f));
      for (int i = 0; i < LEN; i += 7) {
        const float v = out.getSample(0, i) * 8.0f;
        expectWithinAbsoluteError(v, std::round(v), 1e-4f);
      }
    }

    beginTest("Rate holds each sample for sampleRate / rate samples");
    {
      auto s = plain();
      s.rateHz = 12000.0f;  // 4 サンプルずつ同じ値
      const auto in = sine(440.0f, 0.9f);
      const auto out = run(s, in);
      for (int i = 0; i + 4 <= LEN; i += 4) {
        for (int k = 1; k < 4; ++k) {
          expectEquals(out.getSample(0, i + k), out.getSample(0, i));
        }
      }
      expectEquals(out.getSample(0, 4), in.getSample(0, 4));
    }

    beginTest("Low cut and high cut remove the right frequencies");
    {
      auto lo = plain();
      lo.lowCutHz = 1000.0f;
      const auto bass = run(lo, sine(100.0f, 0.5f));
      expect(sana_test::rms(bass, 0, 4800, LEN) < 0.5f * 0.7071f * 0.05f);
      const auto treble = run(lo, sine(8000.0f, 0.5f));
      expectWithinAbsoluteError(sana_test::rms(treble, 0, 4800, LEN), 0.5f * 0.7071f, 0.02f);

      auto hi = plain();
      hi.hiCutHz = 1000.0f;
      expect(sana_test::rms(run(hi, sine(10000.0f, 0.5f)), 0, 4800, LEN) < 0.5f * 0.7071f * 0.05f);
      expectWithinAbsoluteError(sana_test::rms(run(hi, sine(100.0f, 0.5f)), 0, 4800, LEN), 0.5f * 0.7071f, 0.02f);
    }

    beginTest("Mix blends dry and wet");
    {
      const auto in = sine(440.0f, 0.9f);
      auto wet = plain();
      wet.bits = 3;
      const auto full = run(wet, in);
      wet.mix = 0.5f;
      const auto half = run(wet, in);
      for (int i = 0; i < LEN; i += 5) {
        const float expected = 0.5f * (in.getSample(0, i) + full.getSample(0, i));
        expectWithinAbsoluteError(half.getSample(0, i), expected, 1e-6f);
      }
    }

    beginTest("NES removes DC; PSG snaps levels to 2 dB steps");
    {
      AudioBuffer<float> dc(2, LEN);
      dc.clear();
      for (int ch = 0; ch < 2; ++ch) {
        FloatVectorOperations::fill(dc.getWritePointer(ch), 0.5f, LEN);
      }
      const auto nes = run(Circuit::defaultsFor(Circuit::Model::NES), dc);
      expect(std::abs(nes.getSample(0, LEN - 1)) < 1e-3f);

      auto psg = plain();
      psg.model = Circuit::Model::PSG;
      psg.drive = 1.0f;
      const auto out = run(psg, sine(440.0f, 0.9f));
      for (int i = 1; i < LEN; i += 11) {
        const float m = std::abs(out.getSample(0, i));
        if (m > 1e-3f) {
          const float db = 20.0f * std::log10(m);
          expectWithinAbsoluteError(db / 2.0f, std::round(db / 2.0f), 1e-3f);
        }
      }
    }

    beginTest("Circuit parameters reach the processor output");
    {
      ProcessorFixture ref;
      const std::vector<ProcessorFixture::Event> note{ProcessorFixture::noteOn(0, 57), ProcessorFixture::noteOff(8000, 57)};
      const auto a = ref.render(LEN, note);
      ProcessorFixture crushed;
      sana_test::setParam(crushed.processor, "CIRCUIT_BITS", 2.0f);
      const auto b = crushed.render(LEN, note);
      expect(sana_test::allFinite(b));
      expect(maxDiff(a, b, 0) > 1e-2f);
      ProcessorFixture model;
      sana_test::setParam(model.processor, "CIRCUIT_TYPE", (float)Circuit::Model::NES);
      expect(maxDiff(a, model.render(LEN, note), 0) > 1e-3f);
    }
  }
};

static CircuitTests circuitTests;
