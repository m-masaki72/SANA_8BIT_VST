#include <JuceHeader.h>

#include "../Source/DSP/ReverbFx.h"
#include "TestHelpers.h"

using sana_test::ProcessorFixture;

namespace {
constexpr double SR = 48000.0;
constexpr int BLOCK = 512;

// 先頭に短い音（インパルスの束）、あとは無音
AudioBuffer<float> burst(int len) {
  AudioBuffer<float> b(2, len);
  b.clear();
  for (int i = 0; i < 480; ++i) {
    const float v = 0.5f * std::sin(MathConstants<float>::twoPi * 440.0f * (float)i / (float)SR);
    b.setSample(0, i, v);
    b.setSample(1, i, v);
  }
  return b;
}

AudioBuffer<float> run(ReverbFx& r, const ReverbFx::Settings& s, AudioBuffer<float> in, int block = BLOCK) {
  for (int start = 0; start < in.getNumSamples(); start += block) {
    const int n = std::min(block, in.getNumSamples() - start);
    AudioBuffer<float> part(in.getArrayOfWritePointers(), 2, start, n);
    r.process(part, n, s);
  }
  return in;
}

float rms(const AudioBuffer<float>& b, int start, int end) {
  double sum = 0.0;
  for (int ch = 0; ch < 2; ++ch) {
    for (int i = start; i < end; ++i) {
      sum += (double)b.getSample(ch, i) * (double)b.getSample(ch, i);
    }
  }
  return (float)std::sqrt(sum / (2.0 * (double)(end - start)));
}
}  // namespace

class ReverbTests : public UnitTest {
 public:
  ReverbTests() : UnitTest("Reverb", "DSP") {}

  void runTest() override {
    beginTest("Mix 0 leaves the signal untouched");
    {
      ReverbFx r;
      r.prepare(SR, BLOCK);
      const auto in = burst(9600);
      const auto out = run(r, {}, in);
      for (int i = 0; i < in.getNumSamples(); ++i) {
        expectEquals(out.getSample(0, i), in.getSample(0, i));
        expectEquals(out.getSample(1, i), in.getSample(1, i));
      }
    }

    beginTest("Reverb leaves a decaying tail after the sound stops");
    {
      ReverbFx r;
      r.prepare(SR, BLOCK);
      ReverbFx::Settings s;
      s.mix = 0.5f;
      const auto out = run(r, s, burst(48000));
      expect(sana_test::allFinite(out));
      const float early = rms(out, 2400, 7200);
      const float late = rms(out, 36000, 48000);
      expect(early > 1e-3f, "tail exists");
      expect(late < early, "tail decays");
    }

    beginTest("Larger size rings longer");
    {
      auto tail = [](float size) {
        ReverbFx r;
        r.prepare(SR, BLOCK);
        ReverbFx::Settings s;
        s.mix = 1.0f;
        s.size = size;
        const auto out = run(r, s, burst(48000));
        return rms(out, 24000, 48000);
      };
      expect(tail(0.9f) > tail(0.2f) * 2.0f);
    }

    beginTest("Blocks larger than prepared are processed in pieces");
    {
      ReverbFx a;
      a.prepare(SR, 2048);
      ReverbFx b;
      b.prepare(SR, 100);
      ReverbFx::Settings s;
      s.mix = 0.7f;
      const auto in = burst(8192);
      const auto x = run(a, s, in, 2048);
      const auto y = run(b, s, in, 2048);
      float diff = 0.0f;
      for (int i = 0; i < in.getNumSamples(); ++i) {
        diff = std::max(diff, std::abs(x.getSample(0, i) - y.getSample(0, i)));
      }
      expectLessThan(diff, 1e-6f);
    }

    beginTest("Turning the mix back to 0 drops the old tail");
    {
      ReverbFx r;
      r.prepare(SR, BLOCK);
      ReverbFx::Settings s;
      s.mix = 1.0f;
      run(r, s, burst(4800));
      run(r, {}, burst(BLOCK));
      // 無音を入れ直すと、前の残響は聞こえない
      AudioBuffer<float> silence(2, 4800);
      silence.clear();
      const auto out = run(r, s, silence);
      expectEquals(rms(out, 0, 4800), 0.0f);
    }

    beginTest("Reverb parameters reach the processor output");
    {
      const std::vector<ProcessorFixture::Event> note{ProcessorFixture::noteOn(0, 57), ProcessorFixture::noteOff(4800, 57)};
      ProcessorFixture ref;
      const auto a = ref.render(24000, note);
      ProcessorFixture wet;
      sana_test::setParam(wet.processor, "REVERB_MIX", 50.0f);
      const auto b = wet.render(24000, note);
      expect(sana_test::allFinite(b));
      // 音が止まった後に残響が残る
      expect(rms(b, 14400, 19200) > rms(a, 14400, 19200) + 1e-4f);
    }
  }
};

static ReverbTests reverbTests;
