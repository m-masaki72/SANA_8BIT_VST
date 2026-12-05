#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/MIDIEcho.h"

namespace {
// SimpleVoice と同じ順序（読む → 書く → 進める）で1サンプル処理し、エコー合計を返す
float processSample(EchoBuffer& eb, float in, float amp, int repeats) {
  float sum = 0.0f;
  for (int i = 0; i < repeats; ++i) {
    sum += eb.getSample(i);
  }
  eb.addSample(in, amp);
  eb.cycle();
  return sum;
}
}  // namespace

class EchoBufferTests : public UnitTest {
 public:
  EchoBufferTests() : UnitTest("EchoBuffer", "DSP") {}

  void runTest() override {
    beginTest("Echo i arrives (i+1) periods later scaled by amp^(i+1)");
    {
      EchoBuffer eb(1000, 0.01f, 3);  // 10 サンプル間隔、3 回
      std::vector<float> out;
      for (int t = 0; t < 50; ++t) {
        out.push_back(processSample(eb, t == 0 ? 1.0f : 0.0f, 0.5f, 3));
      }
      expectEquals(out[0], 0.0f);
      expectWithinAbsoluteError(out[10], 0.5f, 1e-6f);
      expectWithinAbsoluteError(out[20], 0.25f, 1e-6f);
      expectWithinAbsoluteError(out[30], 0.125f, 1e-6f);
      expectEquals(out[40], 0.0f);
      float others = 0.0f;
      for (int t = 0; t < 50; ++t) {
        if (t % 10 != 0) {
          others += std::abs(out[(size_t)t]);
        }
      }
      expectEquals(others, 0.0f);
    }

    beginTest("Repeat count limits the number of echoes");
    {
      EchoBuffer eb(1000, 0.01f, 3);
      std::vector<float> out;
      for (int t = 0; t < 40; ++t) {
        out.push_back(processSample(eb, t == 0 ? 1.0f : 0.0f, 1.0f, 1));
      }
      expectWithinAbsoluteError(out[10], 1.0f, 1e-6f);
      expectEquals(out[20], 0.0f);
    }

    beginTest("Out-of-range reads return silence");
    {
      EchoBuffer eb(1000, 0.01f, 2);
      expectEquals(eb.getSample(-1), 0.0f);
      expectEquals(eb.getSample(2), 0.0f);
      expectEquals(eb.getSample(100), 0.0f);
    }

    beginTest("Zero length buffer is safe");
    {
      EchoBuffer eb(1000, 0.0f, 3);
      for (int t = 0; t < 10; ++t) {
        expectEquals(processSample(eb, 1.0f, 1.0f, 3), 0.0f);
      }
    }

    beginTest("EchoTail ends after the echo time and restarts on reset()");
    {
      EchoTail tail;
      tail.setTime(0.25f);
      int n = 0;
      while (!tail.isEnded() && n < 10000) {
        tail.cycle(1000.0f);
        ++n;
      }
      expect(std::abs(n - 250) <= 1, "echo tail took " + String(n) + " samples");
      tail.reset();
      expect(!tail.isEnded());
    }

    beginTest("clear() discards pending echoes");
    {
      EchoBuffer eb(1000, 0.01f, 2);
      processSample(eb, 1.0f, 1.0f, 2);
      eb.clear();
      float sum = 0.0f;
      for (int t = 0; t < 40; ++t) {
        sum += std::abs(processSample(eb, 0.0f, 1.0f, 2));
      }
      expectEquals(sum, 0.0f);
    }

    beginTest("updateParam changes period and count");
    {
      EchoBuffer eb(1000, 0.01f, 1);
      eb.updateParam(0.02f, 2);
      expectEquals(eb.getBufferSize(), 20);
      expectEquals(eb.getEchoCount(), 2);
      std::vector<float> out;
      for (int t = 0; t < 45; ++t) {
        out.push_back(processSample(eb, t == 0 ? 1.0f : 0.0f, 1.0f, 2));
      }
      expectWithinAbsoluteError(out[20], 1.0f, 1e-6f);
      expectWithinAbsoluteError(out[40], 1.0f, 1e-6f);
    }

    beginTest("Preallocated buffer never grows after setSampleRate");
    {
      EchoBuffer eb(0, 0.1f, 1, 3.0f, 5);
      eb.setSampleRate(96000);
      const int capacity = eb.getCapacity();
      expectEquals(capacity, 96000 * 3);
      eb.updateParam(3.0f, 5);
      eb.updateParam(0.01f, 1);
      eb.updateParam(2.5f, 4);
      expectEquals(eb.getCapacity(), capacity);
      expectEquals(eb.getBufferSize(), 240000);
    }

    beginTest("Preallocated buffer clamps values above the maximum");
    {
      EchoBuffer eb(1000, 0.1f, 1, 3.0f, 5);
      eb.updateParam(10.0f, 99);
      expectEquals(eb.getBufferSize(), 3000);
      expectEquals(eb.getEchoCount(), 5);
      expectEquals(eb.getCapacity(), 3000);
    }
  }
};

static EchoBufferTests echoBufferTests;
