#include <JuceHeader.h>

#include "TestHelpers.h"

using sana_test::ProcessorFixture;

namespace {
constexpr int LEN = 9600;

std::vector<ProcessorFixture::Event> heldNote() {
  return {ProcessorFixture::noteOn(0, 57), ProcessorFixture::noteOff(8000, 57)};
}

int zeroCrossings(const AudioBuffer<float>& b, int channel, int start, int end) {
  int count = 0;
  for (int i = start + 1; i < end; ++i) {
    if ((b.getSample(channel, i - 1) < 0.0f) != (b.getSample(channel, i) < 0.0f)) {
      ++count;
    }
  }
  return count;
}

float maxDiff(const AudioBuffer<float>& a, int chA, const AudioBuffer<float>& b, int chB) {
  float m = 0.0f;
  for (int i = 0; i < a.getNumSamples(); ++i) {
    m = std::max(m, std::abs(a.getSample(chA, i) - b.getSample(chB, i)));
  }
  return m;
}

// DC カットの無い純粋な矩形（どちらのレイヤーも既定のパレットは Square50）
void useSquare(ProcessorFixture& f) { sana_test::setParam(f.processor, "OSC_WAVE_TYPE", (float)WAVE_SQUARE); }
}  // namespace

class LayerTests : public UnitTest {
 public:
  LayerTests() : UnitTest("Layers", "Processor") {}

  void runTest() override {
    beginTest("Layer 2 alone sounds the same as layer 1 alone with the same patch");
    {
      ProcessorFixture one;
      useSquare(one);
      const auto ref = one.render(LEN, heldNote());

      ProcessorFixture two;
      useSquare(two);
      two.processor.usePatch();
      auto& patch = two.processor.getPatch();
      const auto data = patch.snapshot();
      patch.setLayerTable(1, data.layers[0].table);
      patch.setLayerPalette(1, data.layers[0].palette);
      sana_test::setParam(two.processor, "LAYER_ENABLE", 0.0f);
      sana_test::setParam(two.processor, "L2_LAYER_ENABLE", 1.0f);
      const auto out = two.render(LEN, heldNote());

      expect(sana_test::rms(ref, 0, 0, 4800) > 0.01f);
      expectEquals(maxDiff(ref, 0, out, 0), 0.0f);
      expectEquals(maxDiff(ref, 1, out, 1), 0.0f);
    }

    beginTest("Pan moves a layer to one side without changing the other side");
    {
      ProcessorFixture centre;
      useSquare(centre);
      const auto ref = centre.render(LEN, heldNote());

      ProcessorFixture left;
      useSquare(left);
      sana_test::setParam(left.processor, "LAYER_PAN", -100.0f);
      const auto out = left.render(LEN, heldNote());
      expectEquals(maxDiff(ref, 0, out, 0), 0.0f);
      expect(sana_test::peak(out, 0, LEN) > 0.01f);
      float rightPeak = 0.0f;
      for (int i = 0; i < LEN; ++i) {
        rightPeak = std::max(rightPeak, std::abs(out.getSample(1, i)));
      }
      expect(rightPeak < 1e-6f, "right channel should be silent");
    }

    beginTest("Layer level scales the layer");
    {
      ProcessorFixture full;
      useSquare(full);
      const auto a = sana_test::rms(full.render(LEN, heldNote()), 0, 0, 4800);
      ProcessorFixture half;
      useSquare(half);
      sana_test::setParam(half.processor, "LAYER_LEVEL", 50.0f);
      const auto b = sana_test::rms(half.render(LEN, heldNote()), 0, 0, 4800);
      expectWithinAbsoluteError(b / a, 0.5f, 0.01f);
    }

    beginTest("Detune shifts the pitch of a layer");
    {
      ProcessorFixture base;
      useSquare(base);
      const auto ref = zeroCrossings(base.render(LEN, heldNote()), 0, 480, 7200);

      ProcessorFixture up;
      useSquare(up);
      sana_test::setParam(up.processor, "LAYER_DETUNE_SEMI", 12.0f);
      const auto octave = zeroCrossings(up.render(LEN, heldNote()), 0, 480, 7200);
      expectWithinAbsoluteError((float)octave / (float)ref, 2.0f, 0.06f);

      ProcessorFixture cents;
      useSquare(cents);
      sana_test::setParam(cents.processor, "LAYER_DETUNE_SEMI", 7.0f);
      sana_test::setParam(cents.processor, "LAYER_DETUNE_CENT", 0.0f);
      const auto fifth = zeroCrossings(cents.render(LEN, heldNote()), 0, 480, 7200);
      expectWithinAbsoluteError((float)fifth / (float)ref, std::exp2(7.0f / 12.0f), 0.06f);
    }

    beginTest("Two layers add up; no enabled layer is silent");
    {
      ProcessorFixture one;
      useSquare(one);
      const auto a = sana_test::rms(one.render(LEN, heldNote()), 0, 0, 4800);

      // つまみから鳴らす時のレイヤー 2 はパッチの既定（空の表 = 音量最大、Square50）
      ProcessorFixture both;
      useSquare(both);
      sana_test::setParam(both.processor, "L2_LAYER_ENABLE", 1.0f);
      const auto b = sana_test::rms(both.render(LEN, heldNote()), 0, 0, 4800);
      expect(b > a * 1.5f, "two layers should be louder than one");

      ProcessorFixture none;
      sana_test::setParam(none.processor, "LAYER_ENABLE", 0.0f);
      expect(sana_test::peak(none.render(LEN, heldNote()), 0, LEN) < 1e-6f);
      // 鳴らせないノートでボイスが埋まらない（次のノートも無音で、例外も出ない）
      expect(sana_test::peak(none.render(LEN, heldNote()), 0, LEN) < 1e-6f);
    }
  }
};

static LayerTests layerTests;
