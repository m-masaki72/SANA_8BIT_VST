#include <JuceHeader.h>

#include "../Source/DSP/Chorus.h"
#include "TestHelpers.h"

using sana_test::ProcessorFixture;

namespace {
constexpr double SR = 48000.0;

AudioBuffer<float> sine(float hz, int len) {
  AudioBuffer<float> b(2, len);
  for (int i = 0; i < len; ++i) {
    const float v = 0.5f * std::sin(MathConstants<float>::twoPi * hz * (float)i / (float)SR);
    b.setSample(0, i, v);
    b.setSample(1, i, v);
  }
  return b;
}

AudioBuffer<float> run(const Chorus::Settings& s, AudioBuffer<float> in) {
  Chorus c;
  c.prepare(SR);
  for (int start = 0; start < in.getNumSamples(); start += 512) {
    const int n = std::min(512, in.getNumSamples() - start);
    AudioBuffer<float> block(in.getArrayOfWritePointers(), 2, start, n);
    c.process(block, n, s);
  }
  return in;
}

float channelDiff(const AudioBuffer<float>& b) {
  float m = 0.0f;
  for (int i = 0; i < b.getNumSamples(); ++i) {
    m = std::max(m, std::abs(b.getSample(0, i) - b.getSample(1, i)));
  }
  return m;
}

// 濡れた音だけを取り出す（量 100% では 出力 = 0.5 dry + 0.5 wet）
int wetCrossings(const AudioBuffer<float>& out, const AudioBuffer<float>& in, int channel, int start, int end) {
  int count = 0;
  float prev = 0.0f;
  for (int i = start; i < end; ++i) {
    const float wet = 2.0f * out.getSample(channel, i) - in.getSample(channel, i);
    if (i > start && (prev < 0.0f) != (wet < 0.0f)) {
      ++count;
    }
    prev = wet;
  }
  return count;
}
}  // namespace

class ChorusTests : public UnitTest {
 public:
  ChorusTests() : UnitTest("Chorus", "DSP") {}

  void runTest() override {
    beginTest("Mix 0 leaves the signal untouched");
    {
      const auto in = sine(440.0f, 4800);
      Chorus::Settings s;
      s.mix = 0.0f;
      const auto out = run(s, in);
      float m = 0.0f;
      for (int i = 0; i < 4800; ++i) {
        m = std::max(m, std::abs(out.getSample(0, i) - in.getSample(0, i)));
      }
      expectEquals(m, 0.0f);
    }

    beginTest("Width spreads the chorus; width 0 keeps it centred");
    {
      Chorus::Settings s;
      s.mix = 1.0f;
      s.depth = 0.5f;
      s.rateHz = 2.0f;
      s.width = 0.0f;
      expectEquals(channelDiff(run(s, sine(440.0f, 9600))), 0.0f);
      s.width = 1.0f;
      const auto wide = run(s, sine(440.0f, 9600));
      expect(channelDiff(wide) > 1e-2f);
      expect(sana_test::allFinite(wide));
      expect(sana_test::peak(wide, 0, 9600) < 1.01f);
    }

    beginTest("Detune shifts left up and right down (doubler)");
    {
      const int len = 48000;
      const auto in = sine(1000.0f, len);
      Chorus::Settings s;
      s.mix = 1.0f;
      s.depth = 0.0f;
      s.width = 1.0f;
      s.detuneCents = 20.0f;
      const auto out = run(s, in);
      const float ratio = std::exp2(20.0f / 1200.0f);
      const int ref = 1000;  // 後半 0.5 秒の 1000 Hz（前半は遅延線が埋まるまでの無音を含む）
      expectWithinAbsoluteError((float)wetCrossings(out, in, 0, len / 2, len), (float)ref * ratio, 4.0f);
      expectWithinAbsoluteError((float)wetCrossings(out, in, 1, len / 2, len), (float)ref / ratio, 4.0f);
    }

    beginTest("Chorus parameters reach the processor output");
    {
      const std::vector<ProcessorFixture::Event> note{ProcessorFixture::noteOn(0, 57), ProcessorFixture::noteOff(8000, 57)};
      ProcessorFixture ref;
      const auto a = ref.render(9600, note);
      expectEquals(channelDiff(a), 0.0f);
      ProcessorFixture wide;
      sana_test::setParam(wide.processor, "CHORUS_MIX", 50.0f);
      const auto b = wide.render(9600, note);
      expect(sana_test::allFinite(b));
      expect(channelDiff(b) > 1e-3f);
    }
  }
};

static ChorusTests chorusTests;
