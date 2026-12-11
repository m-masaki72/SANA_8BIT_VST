#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/LegacyConversion.h"
#include "DSP/SimpleSound.h"
#include "DSP/SimpleVoice.h"

using namespace StepTable;
using LegacyConversion::Knobs;

namespace {
// 1 サンプル = 1 ms で行を再生し、各サンプルの値を返す（noteOffAt 以降はリリース）
std::vector<float> play(const Row& row, RowKind kind, int samples, int noteOffAt = -1) {
  Cursor c;
  c.start(row);
  const double steps = 1.0 / (row.length.seconds(120.0) * 1000.0);
  std::vector<float> out;
  for (int i = 0; i < samples; ++i) {
    if (i == noteOffAt) {
      c.release(row);
    }
    out.push_back(c.value(row, kind));
    c.advance(row, steps);
  }
  return out;
}

int firstIndexAtLeast(const std::vector<float>& v, float threshold, int from = 0) {
  for (int i = from; i < (int)v.size(); ++i) {
    if (v[(size_t)i] >= threshold) {
      return i;
    }
  }
  return -1;
}

int firstIndexAtMost(const std::vector<float>& v, float threshold, int from = 0) {
  for (int i = from; i < (int)v.size(); ++i) {
    if (v[(size_t)i] <= threshold) {
      return i;
    }
  }
  return -1;
}

struct Converted {
  Table table;
  Wave::Palette palette;
  bool dcBlock = false;
};

Converted convertKnobs(const Knobs& k) {
  Converted c;
  LegacyConversion::reserve(c.table);
  LegacyConversion::convert(k, c.table, c.palette, c.dcBlock);
  return c;
}

Wave::Slot slotOf(int waveIndex) {
  bool nes = false;
  return LegacyConversion::slotFromLegacyWave(waveIndex, {}, nes);
}
}  // namespace

class LegacyConversionTests : public UnitTest {
 public:
  LegacyConversionTests() : UnitTest("LegacyConversion", "DSP") {}

  void runTest() override {
    beginTest("ADSR becomes a linear Volume row with the sustain as release point");
    {
      Knobs k;
      k.attack = 0.1f;
      k.decay = 0.2f;
      k.sustain = 0.5f;
      k.release = 0.3f;
      const auto c = convertKnobs(k);
      const auto& row = c.table.row(RowKind::Volume);
      expect(row.interpolation == Interpolation::Linear);
      expect(row.releasePoint >= 0);
      expectEquals(row.at(0), 0);
      expectEquals(row.at(row.releasePoint), 8);  // 7.5 を丸める
      expectEquals(row.at(row.lastIndex()), 0);
      expect(!row.hasLoop());

      // v2 の 2 次曲線に、1 段（1/15）と 1 ステップ（全体の 1/120 = 5 ms）以内で合う
      const auto v = play(row, RowKind::Volume, 2000, 1000);
      const int peak = firstIndexAtLeast(v, 15.0f);
      // t(2-t) は t ≈ 0.82 で 14.5/15 を超え、丸めて 15 になる
      expect(peak >= 80 && peak <= 105, "attack " + String(peak));
      expectWithinAbsoluteError(v[50], 15.0f * 0.75f, 1.0f);                // t(2-t) の t = 0.5
      expectWithinAbsoluteError(v[200], 15.0f * (0.5f * 0.25f + 0.5f), 1.0f);  // 減衰の中ほど
      expectWithinAbsoluteError(v[600], 8.0f, 1e-4f);
      expectWithinAbsoluteError(v[1150], 15.0f * 0.5f * 0.25f, 1.0f);      // リリースの中ほど
      const int end = firstIndexAtMost(v, 0.0f, 1000);
      expect(end > 1200 && end <= 1305, "release " + String(end));
    }

    beginTest("Default ADSR (all zero, sustain 1) rises in 1 ms and holds full volume");
    {
      const auto c = convertKnobs(Knobs{});
      const auto& row = c.table.row(RowKind::Volume);
      const auto v = play(row, RowKind::Volume, 50, 20);
      expectEquals(v[0], 0.0f);
      expectEquals(v[2], 15.0f);
      expectEquals(v[19], 15.0f);
      expectEquals(v[30], 0.0f);
    }

    beginTest("Longest ADSR fits in a row");
    {
      Knobs k;
      k.attack = k.decay = k.release = 10.0f;
      k.sustain = 0.37f;
      const auto c = convertKnobs(k);
      const auto& row = c.table.row(RowKind::Volume);
      expect((int)row.steps.size() <= STEP_MAX);
      expectEquals(row.at(row.releasePoint), 6);
      expectWithinAbsoluteError(row.length.seconds(120.0), 0.25, 1e-6);
    }

    beginTest("Sweep becomes an accumulating Pitch row at v2 speed");
    {
      for (const float t : {0.01f, 0.37f, 1.0f, 10.0f}) {
        Knobs k;
        k.sweep = SWEEP_POSITIVE;
        k.sweepTime = t;
        auto c = convertKnobs(k);
        const auto& row = c.table.row(RowKind::Pitch);
        expect(row.mode == (int)PitchMode::Accumulate);
        expect(row.hasLoop());
        // t 秒で 1200 セント（1 オクターブ）
        const double perSecond = row.at(0) / row.length.seconds(120.0);
        expectWithinAbsoluteError(perSecond, 1200.0 / t, 1200.0 / t * 1e-4);
      }
      Knobs k;
      k.sweep = SWEEP_NEGATIVE;
      k.sweepTime = 0.01f;
      const auto c = convertKnobs(k);
      const auto v = play(c.table.row(RowKind::Pitch), RowKind::Pitch, 300);
      expectWithinAbsoluteError(v[50], -6000.0f, 1.0f);
      expectEquals(v[200], -12000.0f);  // v2 と同じく ±10 オクターブで止まる

      expect(convertKnobs(Knobs{}).table.row(RowKind::Pitch).isEmpty());
    }

    beginTest("Color becomes an Arpeggio row");
    {
      Knobs k;
      k.colorType = COLOR_ARP_MAJOR;
      k.colorDuration = 0.05f;
      auto c = convertKnobs(k);
      auto& row = c.table.row(RowKind::Arpeggio);
      expect(row.steps == std::vector<int>{4, 7, 0});
      expect(row.hasLoop());
      auto v = play(row, RowKind::Arpeggio, 400);
      expectEquals(v[10], 4.0f);
      expectEquals(v[60], 7.0f);
      expectEquals(v[110], 0.0f);
      expectEquals(v[160], 4.0f);

      k.colorType = COLOR_ORC_HIT2;
      c = convertKnobs(k);
      v = play(c.table.row(RowKind::Arpeggio), RowKind::Arpeggio, 400);
      expectEquals(v[10], 24.0f);
      expectEquals(v[60], 12.0f);
      expectEquals(v[399], 0.0f);  // 1 回だけ

      k.colorType = COLOR_ORC_HIT3;
      c = convertKnobs(k);
      expect(c.table.row(RowKind::Arpeggio).steps == std::vector<int>{-2, -1, 0});

      expect(convertKnobs(Knobs{}).table.row(RowKind::Arpeggio).isEmpty());
    }

    beginTest("Wave Pattern becomes the palette and a Wave row");
    {
      Knobs k;
      k.oscWave = WAVE_SAW;
      auto c = convertKnobs(k);
      expect(c.table.row(RowKind::Wave).isEmpty());
      expect(c.palette.slots[0] == Wave::Slot::builtin(Wave::Shape::Saw));
      expect(c.palette.slots[3] == Wave::Slot::builtin(Wave::Shape::Saw));
      expect(!c.dcBlock);

      k.patternEnabled = true;
      k.patternLoop = true;
      k.patternStepTime = 0.02f;
      k.patternWaves = {WAVE_SINE, WAVE_SAW, WAVE_TRIANGLE, WAVE_NOISE};
      for (size_t i = 0; i < k.pattern.size(); ++i) {
        k.pattern[i] = (int)(i % 4);
      }
      c = convertKnobs(k);
      const auto& row = c.table.row(RowKind::Wave);
      expectEquals((int)row.steps.size(), WAVEPATTERN_LENGTH);
      // v2: 値 v で WaveTypes[3 - v] を鳴らす
      for (size_t i = 0; i < k.pattern.size(); ++i) {
        const int slot = row.at((int)i);
        expect(c.palette.slots[(size_t)slot] == slotOf(k.patternWaves[(size_t)(3 - k.pattern[i])]));
      }
      expect(row.hasLoop());
      k.patternLoop = false;
      expect(!convertKnobs(k).table.row(RowKind::Wave).hasLoop());
    }

    beginTest("v2 waves map to shape names and custom slots");
    {
      using Wave::Shape;
      using Wave::Slot;
      Wave::CustomSamples memory{};
      for (size_t i = 0; i < memory.size(); ++i) {
        memory[i] = (int)(i % 16);
      }
      const std::pair<int, Shape> builtins[] = {
          {WAVE_NES_SQUARE, Shape::Square50},      {WAVE_NES_SQUARE25, Shape::Square25},
          {WAVE_NES_SQUARE125, Shape::Square12},   {WAVE_NES_TRIANGLE, Shape::StepTriangle},
          {WAVE_NES_LONG_NOISE, Shape::NoiseLong}, {WAVE_NES_SHORT_NOISE, Shape::NoiseShort},
          {WAVE_SQUARE, Shape::Square50},          {WAVE_SQUARE25, Shape::Square25},
          {WAVE_SQUARE125, Shape::Square12},       {WAVE_TRIANGLE, Shape::Triangle},
          {WAVE_SINE, Shape::Sine},                {WAVE_SAW, Shape::Saw},
          {WAVE_NOISE, Shape::NoiseWhite},         {WAVE_ROUGH_NOISE, Shape::NoiseRough}};
      for (const auto& [index, shape] : builtins) {
        bool nes = false;
        expect(LegacyConversion::slotFromLegacyWave(index, memory, nes) == Slot::builtin(shape),
               OSC_WAVE_TYPES[index]);
        expect(nes == (index <= WAVE_NES_SQUARE125), OSC_WAVE_TYPES[index]);
      }
      bool nes = false;
      expect(LegacyConversion::slotFromLegacyWave(WAVE_ROUGH_SINE, memory, nes) ==
             Slot::customOf(Wave::roughSineTemplate()));
      expect(LegacyConversion::slotFromLegacyWave(WAVE_ROUGH_SAW, memory, nes) ==
             Slot::customOf(Wave::roughSawTemplate()));
      expect(LegacyConversion::slotFromLegacyWave(WAVE_MEMORY, memory, nes) == Slot::customOf(memory));
    }

    beginTest("NES squares turn on the DC cut only when they sound");
    {
      Knobs k;
      k.oscWave = WAVE_NES_SQUARE25;
      expect(convertKnobs(k).dcBlock);
      k.oscWave = WAVE_SQUARE25;
      expect(!convertKnobs(k).dcBlock);

      // パターンで使わない枠に NES があっても付けない（値 v は枠 3 - v）
      k.patternEnabled = true;
      k.patternWaves = {WAVE_SQUARE, WAVE_SQUARE, WAVE_SQUARE, WAVE_NES_SQUARE};
      k.pattern.fill(3);  // 枠 0 だけ
      expect(!convertKnobs(k).dcBlock);
      k.pattern[5] = 0;  // 枠 3 も鳴らす
      expect(convertKnobs(k).dcBlock);
    }

    beginTest("convert() reuses the reserved steps (no allocation)");
    {
      Table table;
      Wave::Palette palette;
      bool dcBlock = false;
      LegacyConversion::reserve(table);
      std::array<const int*, ROW_COUNT> before{};
      for (int i = 0; i < ROW_COUNT; ++i) {
        before[(size_t)i] = table.rows[(size_t)i].steps.data();
      }
      Knobs k;
      k.attack = k.decay = k.release = 10.0f;
      k.colorType = COLOR_ARP_MAJOR7TH;
      k.sweep = SWEEP_POSITIVE;
      k.patternEnabled = true;
      for (int n = 0; n < 3; ++n) {
        LegacyConversion::convert(k, table, palette, dcBlock);
        k.attack = 0.001f * (float)n;
      }
      for (int i = 0; i < ROW_COUNT; ++i) {
        expect(table.rows[(size_t)i].steps.data() == before[(size_t)i]);
      }
    }

    beginTest("Knobs read from parameters and compare");
    {
      PluginProcessor processor;
      auto readKnobs = [&processor] {
        return LegacyConversion::read(processor.chipOscParameters, processor.sweepParameters,
                                      processor.wavePatternParameters, processor.waveformMemoryParameters);
      };
      const auto a = readKnobs();
      expect(a == readKnobs());
      sana_test::setParam(processor, "AMPENV_RELEASE", 0.5f);
      const auto b = readKnobs();
      expect(a != b);
      expectWithinAbsoluteError(b.release, 0.5f, 1e-3f);
      sana_test::setParam(processor, "w3", 12.0f);
      expectEquals(readKnobs().memory[3], 12);
    }
  }
};

// ステップ表で鳴らすボイス（表を直接与え、つまみでは作れない行も試す）
class StepVoiceTests : public UnitTest {
 public:
  StepVoiceTests() : UnitTest("StepVoice", "DSP") {}

  static constexpr double SR = 48000.0;

  struct Rig {
    PluginProcessor params;  // パラメータの持ち主として使う
    VoiceEngine engine;
    Synthesiser synth;
    SimpleVoice* voice = nullptr;

    Rig() {
      engine.layers[0].palette.slots.fill(Wave::Slot::builtin(Wave::Shape::Square50));
      voice = new SimpleVoice(&engine, {&params.vibratoParameters, &params.vibrato2Parameters}, &params.voicingParameters,
                              &params.optionsParameters);
      synth.addVoice(voice);
      BigInteger all;
      all.setRange(0, 128, true);
      synth.addSound(new SimpleSound(all, all));
      synth.setCurrentPlaybackSampleRate(SR);
    }

    // 各サンプルの絶対値の包絡（矩形波なので |x| がそのまま音量）
    AudioBuffer<float> render(int samples, int noteOffAt) {
      AudioBuffer<float> out(1, samples);
      out.clear();
      MidiBuffer midi;
      midi.addEvent(MidiMessage::noteOn(1, 69, 1.0f), 0);
      if (noteOffAt >= 0) {
        midi.addEvent(MidiMessage::noteOff(1, 69), noteOffAt);
      }
      synth.renderNextBlock(out, midi, 0, samples);
      return out;
    }
  };

  void runTest() override {
    const int ms = (int)(SR / 1000.0);

    beginTest("Note-off stops a Volume row that loops with no release point");
    {
      Rig rig;
      auto& vol = rig.engine.layers[0].table.row(RowKind::Volume);
      vol.steps = {15, 10};
      vol.loopStart = 0;
      vol.loopEnd = 1;
      const auto out = rig.render(200 * ms, 50 * ms);
      expect(sana_test::peak(out, 40 * ms, 50 * ms) > 0.3f);
      expectEquals(sana_test::peak(out, 60 * ms, 200 * ms), 0.0f);
      expect(!rig.voice->isVoiceActive());
    }

    beginTest("Note-off before the release point jumps there without a step");
    {
      Rig rig;
      auto& vol = rig.engine.layers[0].table.row(RowKind::Volume);
      vol.steps = {15, 15, 15, 15, 2, 2, 0};
      vol.releasePoint = 4;
      vol.length.ms = 100.0f;
      const int off = 50 * ms;
      const auto out = rig.render(400 * ms, off);
      const float full = sana_test::peak(out, off - 5 * ms, off);
      expect(full > 0.5f);
      // 直後はまだ大きく、5 ms でリリース点の音量（2/15）になる
      expect(sana_test::peak(out, off, off + ms) > full * 0.5f);
      expectWithinAbsoluteError(sana_test::peak(out, off + 6 * ms, off + 20 * ms), full * 2.0f / 15.0f, full * 0.02f);
      // 隣のサンプルとの差は、矩形波の段差のほかには小さい（音量の段差がない）
      float maxStep = 0.0f;
      for (int i = off; i < off + 6 * ms; ++i) {
        const float a = std::abs(out.getSample(0, i));
        const float b = std::abs(out.getSample(0, i + 1));
        maxStep = std::max(maxStep, std::abs(a - b));
      }
      expect(maxStep < full * 0.05f, "step " + String(maxStep));
      // 最後のステップ（0）で止まる
      expect(!rig.voice->isVoiceActive());
    }

    beginTest("Cutoff row filters the voice");
    {
      Rig open;
      const float openRms = sana_test::rms(open.render(100 * ms, -1), 0, 10 * ms, 100 * ms);
      Rig closed;
      closed.engine.layers[0].table.row(RowKind::Cutoff).steps = {20};
      const auto out = closed.render(100 * ms, -1);
      const float closedRms = sana_test::rms(out, 0, 10 * ms, 100 * ms);
      expect(sana_test::allFinite(out));
      expect(closedRms < openRms * 0.3f, String(closedRms) + " vs " + String(openRms));
    }

    beginTest("Fixed arpeggio plays the same pitch for any key");
    {
      auto crossings = [&](int note) {
        Rig rig;
        auto& arp = rig.engine.layers[0].table.row(RowKind::Arpeggio);
        arp.steps = {9};  // C4 + 9 = A4 (440 Hz)
        arp.mode = (int)ArpeggioMode::Fixed;
        AudioBuffer<float> out(1, 48000);
        out.clear();
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1, note, 1.0f), 0);
        rig.synth.renderNextBlock(out, midi, 0, out.getNumSamples());
        int count = 0;
        for (int i = 1; i < out.getNumSamples(); ++i) {
          if ((out.getSample(0, i - 1) < 0.0f) != (out.getSample(0, i) < 0.0f)) {
            ++count;
          }
        }
        return count;
      };
      expectWithinAbsoluteError(crossings(40), 880, 4);
      expectWithinAbsoluteError(crossings(90), 880, 4);
    }

    beginTest("A row shortened while a note plays is clamped (no out-of-range read)");
    {
      Rig rig;
      auto& wave = rig.engine.layers[0].table.row(RowKind::Wave);
      wave.steps = {0, 1, 2, 3, 0, 1, 2, 3};
      wave.length.ms = 1.0f;
      AudioBuffer<float> out(1, 512);
      out.clear();  // 未初期化のままだと NaN が残ることがある
      MidiBuffer midi;
      midi.addEvent(MidiMessage::noteOn(1, 60, 1.0f), 0);
      rig.synth.renderNextBlock(out, midi, 0, 512);
      wave.steps = {1};
      midi.clear();
      rig.synth.renderNextBlock(out, midi, 0, 512);
      expect(sana_test::allFinite(out));
      expect(rig.voice->isVoiceActive());
    }
  }
};

static LegacyConversionTests legacyConversionTests;
static StepVoiceTests stepVoiceTests;
