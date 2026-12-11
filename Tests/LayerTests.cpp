#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/SimpleSound.h"
#include "DSP/SimpleVoice.h"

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

// 音源のつまみ（ボイスに VoiceEngine を直接与える）
class LayerKnobTests : public UnitTest {
 public:
  LayerKnobTests() : UnitTest("Layer knobs", "DSP") {}

  static constexpr double SR = 48000.0;
  static constexpr int MS = 48;

  struct Rig {
    PluginProcessor params;  // パラメータの持ち主として使う
    VoiceEngine engine;
    Synthesiser synth;
    SimpleVoice* voice = nullptr;

    Rig() {
      engine.layers[0].palette.slots.fill(Wave::Slot::builtin(Wave::Shape::Square50));
      voice = new SimpleVoice(&engine, {&params.vibratoParameters, &params.vibrato2Parameters},
                              &params.voicingParameters, &params.optionsParameters);
      synth.addVoice(voice);
      BigInteger all;
      all.setRange(0, 128, true);
      synth.addSound(new SimpleSound(all, all));
      synth.setCurrentPlaybackSampleRate(SR);
    }

    StepTable::Row& row(StepTable::RowKind kind) { return engine.layers[0].table.row(kind); }

    AudioBuffer<float> render(int samples, int note = 69, float velocity = 1.0f) {
      AudioBuffer<float> out(1, samples);
      out.clear();
      MidiBuffer midi;
      midi.addEvent(MidiMessage::noteOn(1, note, velocity), 0);
      synth.renderNextBlock(out, midi, 0, samples);
      return out;
    }
  };

  static int crossings(const AudioBuffer<float>& b) { return zeroCrossings(b, 0, 0, b.getNumSamples()); }
  static float level(const AudioBuffer<float>& b) { return sana_test::rms(b, 0, 10 * MS, b.getNumSamples()); }

  void runTest() override {
    using StepTable::RowKind;

    beginTest("Velocity sense: 100% follows velocity, 0% is always full");
    {
      Rig hard, soft;
      const float a = level(hard.render(100 * MS));
      const float b = level(soft.render(100 * MS, 69, 0.5f));
      expectWithinAbsoluteError(b / a, 64.0f / 127.0f, 0.001f);  // MIDI の 7 ビットに丸まる

      Rig flatHard, flatSoft;
      flatHard.engine.layers[0].velocitySense = 0.0f;
      flatSoft.engine.layers[0].velocitySense = 0.0f;
      const auto x = flatHard.render(100 * MS);
      const auto y = flatSoft.render(100 * MS, 69, 0.2f);
      expectEquals(maxDiff(x, 0, y, 0), 0.0f);
      expectWithinAbsoluteError(level(x), a, 1e-6f);
    }

    beginTest("Arpeggio and Pitch depth scale their rows");
    {
      Rig plain;
      const int ref = crossings(plain.render(SR_SAMPLES));

      Rig off;
      off.row(RowKind::Arpeggio).steps = {12};
      off.row(RowKind::Pitch).steps = {700};
      off.engine.layers[0].arpeggioDepth = 0.0f;
      off.engine.layers[0].pitchDepth = 0.0f;
      expectEquals(crossings(off.render(SR_SAMPLES)), ref);

      Rig half;
      half.row(RowKind::Arpeggio).steps = {12};
      half.engine.layers[0].arpeggioDepth = 0.5f;
      expectWithinAbsoluteError((float)crossings(half.render(SR_SAMPLES)) / (float)ref, std::sqrt(2.0f), 0.01f);
    }

    beginTest("Cutoff depth 0 opens the filter; keytrack opens it for high notes");
    {
      Rig open;
      const float openLevel = level(open.render(100 * MS));

      Rig closed;
      closed.row(RowKind::Cutoff).steps = {20};
      const float closedLevel = level(closed.render(100 * MS));
      expect(closedLevel < openLevel * 0.3f);

      Rig noDepth;
      noDepth.row(RowKind::Cutoff).steps = {20};
      noDepth.engine.layers[0].cutoffDepth = 0.0f;
      expect(level(noDepth.render(100 * MS)) > openLevel * 0.9f);

      Rig still, tracked;
      for (auto* r : {&still, &tracked}) {
        r->row(RowKind::Cutoff).steps = {50};  // 約 630 Hz
      }
      tracked.engine.layers[0].cutoffKeytrack = 1.0f;
      const float a = level(still.render(100 * MS, 96));
      const float b = level(tracked.render(100 * MS, 96));
      expect(b > a * 1.5f, String(b) + " vs " + String(a));
    }

    beginTest("Filter type and resonance");
    {
      Rig open;
      const float openLevel = level(open.render(100 * MS));

      Rig high;
      high.row(RowKind::Cutoff).steps = {90};  // 約 10 kHz
      high.engine.layers[0].filterType = StateVariableFilter::Type::HighPass;
      expect(level(high.render(100 * MS)) < openLevel * 0.3f);

      Rig flat, peaky;
      for (auto* r : {&flat, &peaky}) {
        r->row(RowKind::Cutoff).steps = {35};  // 約 220 Hz（A4 の下）
      }
      peaky.engine.layers[0].resonance = 0.95f;
      const auto f = flat.render(100 * MS);
      const auto p = peaky.render(100 * MS);
      expect(sana_test::allFinite(p));
      expect(level(p) > level(f) * 1.2f, String(level(p)) + " vs " + String(level(f)));
    }

    beginTest("Step speed scales every row");
    {
      auto lengthOf = [](double speed) {
        Rig rig;
        auto& vol = rig.row(StepTable::RowKind::Volume);
        vol.steps = {15, 15, 0};
        vol.length.ms = 50.0f;
        rig.engine.stepSpeed = speed;
        const auto out = rig.render(200 * MS);
        int last = 0;
        for (int i = 0; i < out.getNumSamples(); ++i) {
          if (std::abs(out.getSample(0, i)) > 1e-6f) {
            last = i;
          }
        }
        return last;
      };
      expectWithinAbsoluteError(lengthOf(1.0), 100 * MS, 2 * MS);
      expectWithinAbsoluteError(lengthOf(2.0), 50 * MS, 2 * MS);
      expectWithinAbsoluteError(lengthOf(0.5), 200 * MS, 2 * MS + 1);
    }
  }

 private:
  static constexpr int SR_SAMPLES = 48000;
};

// レイヤー 2 のビブラートはレイヤー 2 だけを揺らす
class LayerVibratoTests : public UnitTest {
 public:
  LayerVibratoTests() : UnitTest("Layer vibrato", "Processor") {}

  void runTest() override {
    beginTest("Layer 2 vibrato moves layer 2 only");
    {
      ProcessorFixture ref;
      useSquare(ref);
      const auto a = ref.render(LEN, heldNote());

      ProcessorFixture l1;
      useSquare(l1);
      sana_test::setParam(l1.processor, "L2_VIBRATO_ENABLE", 1.0f);
      sana_test::setParam(l1.processor, "L2_VIBRATO_DEPTH", 2.0f);
      expectEquals(maxDiff(a, 0, l1.render(LEN, heldNote()), 0), 0.0f);

      ProcessorFixture l2;
      useSquare(l2);
      sana_test::setParam(l2.processor, "LAYER_ENABLE", 0.0f);
      sana_test::setParam(l2.processor, "L2_LAYER_ENABLE", 1.0f);
      const auto steady = l2.render(LEN, heldNote());
      sana_test::setParam(l2.processor, "L2_VIBRATO_ENABLE", 1.0f);
      sana_test::setParam(l2.processor, "L2_VIBRATO_DEPTH", 2.0f);
      const auto wobbly = l2.render(LEN, heldNote());
      expect(maxDiff(steady, 0, wobbly, 0) > 0.01f);
    }
  }
};

static LayerTests layerTests;
static LayerKnobTests layerKnobTests;
static LayerVibratoTests layerVibratoTests;
