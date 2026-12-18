#include <JuceHeader.h>

#include "TestHelpers.h"

using namespace sana_test;
using Fixture = ProcessorFixture;

class ProcessorTests : public UnitTest {
 public:
  ProcessorTests() : UnitTest("Processor rendering", "Processor") {}

  void runTest() override {
    beginTest("Silence without MIDI");
    {
      Fixture f;
      const auto out = f.render(f.seconds(0.2));
      expectEquals(peak(out, 0, out.getNumSamples()), 0.0f);
    }

    beginTest("Note on produces sound, note off returns to silence");
    {
      Fixture f;
      setParam(f.processor, "AMPENV_RELEASE", 0.05f);
      const int off = f.seconds(0.3);
      const auto out = f.render(f.seconds(0.8), {Fixture::noteOn(100, 69), Fixture::noteOff(off, 69)});
      expectEquals(peak(out, 0, 100), 0.0f);
      expectGreaterThan(rms(out, 0, f.seconds(0.05), off), 0.01f);
      expectLessThan(peak(out, f.seconds(0.5), out.getNumSamples()), 1e-4f);
      expect(allFinite(out));
    }

    beginTest("Output never exceeds the soft clipper range");
    {
      Fixture f;
      setParam(f.processor, "VOLUME", 8.0f);
      std::vector<Fixture::Event> events;
      for (int n = 0; n < 8; ++n) {
        events.push_back(Fixture::noteOn(0, 48 + n * 3));
      }
      const auto out = f.render(f.seconds(0.3), events);
      expectLessThan(peak(out, 0, out.getNumSamples()), 1.0f + 1e-6f);
      expect(allFinite(out));
    }

    beginTest("Note-on timing is sample accurate across the 2x oversampling");
    {
      Fixture f;
      setParam(f.processor, "OSC_WAVE_TYPE", (float)OSC_WAVE_TYPES.indexOf("Pure_Square50%"));
      const int pos = 300;
      const auto out = f.render(1024, {Fixture::noteOn(pos, 60)});
      expectEquals(peak(out, 0, pos - 4), 0.0f);
      expectGreaterThan(peak(out, pos, pos + 64), 0.01f);
    }

    beginTest("Echo repeats the note after the echo duration");
    {
      Fixture f;
      setParam(f.processor, "AMPENV_RELEASE", 0.0f);
      setParam(f.processor, "ECHO_ENABLE", 1.0f);
      setParam(f.processor, "ECHO_DURATION", 0.2f);
      setParam(f.processor, "ECHO_REPEAT", 2.0f);
      setParam(f.processor, "ECHO_VOLUMEOFFSET", 100.0f);
      const int off = f.seconds(0.1);
      const auto out = f.render(f.seconds(0.9), {Fixture::noteOn(0, 69), Fixture::noteOff(off, 69)});
      // 1回目のエコーは 0.2s、2回目は 0.4s 付近から鳴る。間（0.12〜0.18s）は無音
      expectLessThan(peak(out, f.seconds(0.12), f.seconds(0.18)), 1e-3f);
      expectGreaterThan(rms(out, 0, f.seconds(0.22), f.seconds(0.28)), 0.005f);
      expectGreaterThan(rms(out, 0, f.seconds(0.42), f.seconds(0.48)), 0.002f);
      expectLessThan(peak(out, f.seconds(0.75), out.getNumSamples()), 1e-3f);
      expect(allFinite(out));
    }

    beginTest("Ping-pong echo alternates left and right");
    {
      Fixture f;
      setParam(f.processor, "AMPENV_RELEASE", 0.0f);
      setParam(f.processor, "ECHO_ENABLE", 1.0f);
      setParam(f.processor, "ECHO_PINGPONG", 1.0f);
      setParam(f.processor, "ECHO_DURATION", 0.2f);
      setParam(f.processor, "ECHO_REPEAT", 2.0f);
      setParam(f.processor, "ECHO_VOLUMEOFFSET", 100.0f);
      const auto out = f.render(f.seconds(0.7), {Fixture::noteOn(0, 69), Fixture::noteOff(f.seconds(0.1), 69)});
      // 元の音は左右とも鳴る
      expectGreaterThan(rms(out, 0, f.seconds(0.02), f.seconds(0.08)), 0.005f);
      expectGreaterThan(rms(out, 1, f.seconds(0.02), f.seconds(0.08)), 0.005f);
      // 1 回目（0.2s）は左だけ、2 回目（0.4s）は右だけ
      expectGreaterThan(rms(out, 0, f.seconds(0.22), f.seconds(0.28)), 0.005f);
      expectLessThan(rms(out, 1, f.seconds(0.22), f.seconds(0.28)), 1e-4f);
      expectLessThan(rms(out, 0, f.seconds(0.42), f.seconds(0.48)), 1e-4f);
      expectGreaterThan(rms(out, 1, f.seconds(0.42), f.seconds(0.48)), 0.002f);
      expect(allFinite(out));
    }

    beginTest("Echo keeps sounding after a new note takes the only voice");
    {
      Fixture f;
      setParam(f.processor, "VOICING_TYPE", 1.0f);  // MONO（ボイス 1 つ）
      setParam(f.processor, "AMPENV_RELEASE", 0.0f);
      setParam(f.processor, "ECHO_ENABLE", 1.0f);
      setParam(f.processor, "ECHO_DURATION", 0.3f);
      setParam(f.processor, "ECHO_REPEAT", 1.0f);
      setParam(f.processor, "ECHO_VOLUMEOFFSET", 100.0f);
      const auto out = f.render(f.seconds(0.7), {Fixture::noteOn(0, 69), Fixture::noteOff(f.seconds(0.1), 69),
                                                 Fixture::noteOn(f.seconds(0.2), 81),
                                                 Fixture::noteOff(f.seconds(0.25), 81)});
      // 0.3〜0.4s は最初のノートの写し（2 つ目のノートは 0.25s で鳴り終わっている）
      expectGreaterThan(rms(out, 0, f.seconds(0.31), f.seconds(0.39)), 0.005f);
      // 0.5〜0.55s は 2 つ目のノートの写し
      expectGreaterThan(rms(out, 0, f.seconds(0.51), f.seconds(0.54)), 0.005f);
    }

    beginTest("Turning echo off drops pending echoes");
    {
      Fixture f;
      setParam(f.processor, "AMPENV_RELEASE", 0.0f);
      setParam(f.processor, "ECHO_ENABLE", 1.0f);
      setParam(f.processor, "ECHO_DURATION", 0.2f);
      setParam(f.processor, "ECHO_REPEAT", 1.0f);
      setParam(f.processor, "ECHO_VOLUMEOFFSET", 100.0f);
      f.render(f.seconds(0.15), {Fixture::noteOn(0, 69), Fixture::noteOff(f.seconds(0.1), 69)});
      setParam(f.processor, "ECHO_ENABLE", 0.0f);
      f.render(f.seconds(0.02));
      setParam(f.processor, "ECHO_ENABLE", 1.0f);
      const auto out = f.render(f.seconds(0.3));
      expectLessThan(peak(out, 0, out.getNumSamples()), 1e-4f);
    }

    beginTest("Without echo the tail is silent");
    {
      Fixture f;
      setParam(f.processor, "AMPENV_RELEASE", 0.0f);
      const int off = f.seconds(0.1);
      const auto out = f.render(f.seconds(0.5), {Fixture::noteOn(0, 69), Fixture::noteOff(off, 69)});
      expectLessThan(peak(out, f.seconds(0.15), out.getNumSamples()), 1e-4f);
    }

    beginTest("Decaying tails never output subnormal floats (pluginval regression)");
    {
      Fixture f;
      setParam(f.processor, "HICUT_ENABLE", 1.0f);
      setParam(f.processor, "LOWCUT_ENABLE", 1.0f);
      const auto out = f.render(f.seconds(2.0), {Fixture::noteOn(0, 69), Fixture::noteOff(f.seconds(0.1), 69)});
      int subnormals = 0;
      for (int ch = 0; ch < out.getNumChannels(); ++ch)
        for (int i = 0; i < out.getNumSamples(); ++i)
          if (std::fpclassify(out.getSample(ch, i)) == FP_SUBNORMAL) ++subnormals;
      expectEquals(subnormals, 0);
    }

    beginTest("Wave pattern does not overwrite OSC_WAVE_TYPE");
    {
      Fixture f;
      const int sine = OSC_WAVE_TYPES.indexOf("Pure_Sine");
      setParam(f.processor, "OSC_WAVE_TYPE", (float)sine);
      setParam(f.processor, "PATTERN_ENABLE", 1.0f);
      setParam(f.processor, "PATTERN_STEP_TIME", 0.01f);
      setParam(f.processor, "WavePatternType1", (float)OSC_WAVE_TYPES.indexOf("NES_LongNoise"));
      for (int i = 0; i < WAVEPATTERN_LENGTH; ++i) {
        setParam(f.processor, "WavePattern" + String(i), (float)(i % 2));
      }
      const auto out = f.render(f.seconds(0.3), {Fixture::noteOn(0, 60)});
      expectEquals(f.processor.chipOscParameters.OscWaveType->getIndex(), sine);
      expectGreaterThan(rms(out, 0, 0, out.getNumSamples()), 0.001f);
      expect(allFinite(out));
    }

    beginTest("Voicing switch keeps preallocated voices (8 poly / 1 mono)");
    {
      Fixture f;
      expectEquals(f.processor.getNumActiveVoices(), (int)VOICE_MAX);
      setParam(f.processor, "VOICING_TYPE", 1.0f);
      f.render(512);
      expectEquals(f.processor.getNumActiveVoices(), 1);
      setParam(f.processor, "VOICING_TYPE", 2.0f);
      f.render(512);
      expectEquals(f.processor.getNumActiveVoices(), 1);
      setParam(f.processor, "VOICING_TYPE", 0.0f);
      f.render(512);
      expectEquals(f.processor.getNumActiveVoices(), (int)VOICE_MAX);
    }

    beginTest("Switching voicing while notes ring does not glitch or hang notes");
    {
      Fixture f;
      setParam(f.processor, "AMPENV_RELEASE", 0.01f);
      f.render(f.seconds(0.1), {Fixture::noteOn(0, 60), Fixture::noteOn(0, 64), Fixture::noteOn(0, 67)});
      setParam(f.processor, "VOICING_TYPE", 1.0f);
      auto out = f.render(f.seconds(0.3));
      expect(allFinite(out));
      expectLessThan(peak(out, f.seconds(0.1), out.getNumSamples()), 1e-4f);
      // MONO で新しく鳴らして止める
      out = f.render(f.seconds(0.4), {Fixture::noteOn(0, 72), Fixture::noteOff(f.seconds(0.1), 72)});
      expectGreaterThan(rms(out, 0, 0, f.seconds(0.1)), 0.01f);
      expectLessThan(peak(out, f.seconds(0.25), out.getNumSamples()), 1e-4f);
    }

    beginTest("Mono mode plays only one note at a time");
    {
      Fixture poly;
      Fixture mono;
      setParam(mono.processor, "VOICING_TYPE", 1.0f);
      const std::vector<Fixture::Event> chord{Fixture::noteOn(0, 60), Fixture::noteOn(0, 64), Fixture::noteOn(0, 67)};
      const auto a = poly.render(poly.seconds(0.2), chord);
      const auto b = mono.render(mono.seconds(0.2), chord);
      expectGreaterThan(rms(a, 0, 4800, 9600), rms(b, 0, 4800, 9600) * 1.3f);
    }

    beginTest("Portamento glides and stays finite");
    {
      Fixture f;
      setParam(f.processor, "VOICING_TYPE", 2.0f);
      setParam(f.processor, "STEP_TIME", 0.1f);
      const auto out =
          f.render(f.seconds(0.5), {Fixture::noteOn(0, 48), Fixture::noteOn(f.seconds(0.2), 72), Fixture::noteOff(f.seconds(0.4), 48)});
      expect(allFinite(out));
      expectGreaterThan(rms(out, 0, f.seconds(0.2), f.seconds(0.3)), 0.01f);
    }

    beginTest("Every waveform renders finite, bounded audio");
    {
      for (int w = 0; w < OSC_WAVE_TYPES.size(); ++w) {
        Fixture f;
        setParam(f.processor, "OSC_WAVE_TYPE", (float)w);
        const auto out = f.render(f.seconds(0.1), {Fixture::noteOn(0, 57)});
        expect(allFinite(out), OSC_WAVE_TYPES[w]);
        expectGreaterThan(rms(out, 0, 0, out.getNumSamples()), 1e-4f, OSC_WAVE_TYPES[w] + " is silent");
        expectLessThan(peak(out, 0, out.getNumSamples()), 1.0f + 1e-6f);
      }
    }

    beginTest("Pitch bend, vibrato, sweep and color modulations stay finite");
    {
      Fixture f;
      setParam(f.processor, "VIBRATO_ENABLE", 1.0f);
      setParam(f.processor, "SWEEP_SWITCH", 1.0f);
      setParam(f.processor, "OSC_COLOR_TYPE", 4.0f);
      setParam(f.processor, "PITCH_BEND_RANGE", 24.0f);
      const auto out = f.render(f.seconds(0.5), {Fixture::noteOn(0, 60),
                                                 {f.seconds(0.1), MidiMessage::pitchWheel(1, 16383)},
                                                 {f.seconds(0.2), MidiMessage::pitchWheel(1, 0)},
                                                 Fixture::noteOff(f.seconds(0.4), 60)});
      expect(allFinite(out));
      expectGreaterThan(rms(out, 0, 0, f.seconds(0.4)), 0.001f);
    }

    beginTest("Hi-cut and low-cut filters change the output");
    {
      Fixture dry;
      Fixture wet;
      setParam(wet.processor, "HICUT_ENABLE", 1.0f);
      setParam(wet.processor, "FILTER_HICUT-FREQ", 200.0f);
      const auto a = dry.render(dry.seconds(0.2), {Fixture::noteOn(0, 81)});
      const auto b = wet.render(wet.seconds(0.2), {Fixture::noteOn(0, 81)});
      expectLessThan(rms(b, 0, 2400, 9600), rms(a, 0, 2400, 9600) * 0.7f);
      expect(allFinite(b));
    }

    beginTest("Different sample rates and block sizes work");
    {
      for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const int block : {1, 64, 1024}) {
          Fixture f(sr, block);
          const auto out = f.render(f.seconds(0.05), {Fixture::noteOn(0, 69)});
          expect(allFinite(out));
          expectGreaterThan(rms(out, 0, 0, out.getNumSamples()), 0.001f,
                            "sr " + String(sr) + " block " + String(block));
        }
      }
    }

    beginTest("Re-preparing keeps the processor usable");
    {
      Fixture f;
      f.render(f.seconds(0.05), {Fixture::noteOn(0, 60)});
      f.processor.releaseResources();
      f.processor.prepareToPlay(44100.0, 256);
      f.processor.prepareToPlay(48000.0, 512);
      const auto out = f.render(f.seconds(0.1), {Fixture::noteOn(0, 64)});
      expect(allFinite(out));
      expectGreaterThan(rms(out, 0, 0, out.getNumSamples()), 0.001f);
    }

    beginTest("The release knob fades the note out after the key is let go");
    {
      // 素の音（音量の行なし = 押している間ずっと鳴る）を、余韻 0 と 600 ms で比べる
      const auto tail = [this](float releaseMs) {
        Fixture f;
        f.processor.getPatch().setLayerTable(0, StepTable::Table{});
        *f.processor.layerParameters()[0]->Release = releaseMs;
        const int off = f.seconds(0.5);
        const auto out = f.render(f.seconds(1.4), {Fixture::noteOn(0, 60), Fixture::noteOff(off, 60)});
        expect(allFinite(out));
        return std::array<float, 3>{rms(out, 0, off - f.seconds(0.1), off), rms(out, 0, off + f.seconds(0.1), off + f.seconds(0.2)),
                                    peak(out, f.seconds(1.25), out.getNumSamples())};
      };
      const auto none = tail(0.0f);
      const auto slow = tail(600.0f);
      expectGreaterThan(none[0], 0.005f);
      expectLessThan(none[1], none[0] * 0.1f, "0 ms stops right away");
      expectGreaterThan(slow[1], slow[0] * 0.3f, "600 ms is still sounding 0.1 s later");
      expectLessThan(slow[1], slow[0], "and getting quieter");
      expectLessThan(slow[2], 1e-3f, "and silent after the fade");
    }

    beginTest("Stereo output: centred content is identical on L and R, echo included");
    {
      Fixture f;
      setParam(f.processor, "ECHO_ENABLE", 1.0f);
      const auto out = f.render(f.seconds(0.4), {Fixture::noteOn(0, 69), Fixture::noteOff(f.seconds(0.05), 69)});
      expectGreaterThan(rms(out, 0, 0, out.getNumSamples()), 0.001f);
      float maxDiff = 0.0f;
      for (int i = 0; i < out.getNumSamples(); ++i) {
        maxDiff = std::max(maxDiff, std::abs(out.getSample(0, i) - out.getSample(1, i)));
      }
      expectEquals(maxDiff, 0.0f);
    }

    beginTest("Mono output layout gets the L/R mix and matches the stereo render");
    {
      Fixture stereo;
      const auto ref = stereo.render(stereo.seconds(0.1), {Fixture::noteOn(0, 69)});

      PluginProcessor mono;
      mono.setPlayConfigDetails(0, 1, 48000.0, 512);
      mono.prepareToPlay(48000.0, 512);
      AudioBuffer<float> buffer(1, 512);
      MidiBuffer midi;
      float maxDiff = 0.0f;
      for (int pos = 0; pos + 512 <= ref.getNumSamples(); pos += 512) {
        buffer.clear();
        midi.clear();
        if (pos == 0) {
          midi.addEvent(MidiMessage::noteOn(1, 69, 1.0f), 0);
        }
        mono.processBlock(buffer, midi);
        for (int i = 0; i < 512; ++i) {
          maxDiff = std::max(maxDiff, std::abs(buffer.getSample(0, i) - ref.getSample(0, pos + i)));
        }
      }
      mono.releaseResources();
      expectLessThan(maxDiff, 1e-6f);
    }

    beginTest("CC#7 / CC#11 follow the GM2 curve per MIDI channel");
    {
      expectEquals(ChannelVolume::gainOf(127, 127), 1.0f);
      expectEquals(ChannelVolume::gainOf(0, 127), 0.0f);
      expectWithinAbsoluteError(ChannelVolume::gainOf(64, 127), 0.2540f, 1e-3f);
      expectWithinAbsoluteError(ChannelVolume::gainOf(64, 64), 0.0645f, 1e-3f);

      ChannelVolume t;
      expectEquals(t.gain(1), 1.0f);
      expect(t.handle(1, ChannelVolume::VOLUME, 64));
      expect(t.handle(1, ChannelVolume::EXPRESSION, 0));
      expect(!t.handle(1, 1, 100), "other controllers are not ours");
      expect(!t.handle(17, ChannelVolume::VOLUME, 0));
      expectEquals(t.gain(1), 0.0f);
      expectEquals(t.gain(2), 1.0f, "other channels keep full volume");
      t.handle(1, ChannelVolume::RESET_ALL_CONTROLLERS, 0);
      expectWithinAbsoluteError(t.gain(1), ChannelVolume::gainOf(64, 127), 1e-6f, "reset keeps Volume, restores Expression");
      t.reset();
      expectEquals(t.gain(1), 1.0f);
    }

    beginTest("CC#7 / CC#11 change the loudness of notes, without clicks");
    {
      const auto cc = [](int pos, int channel, int number, int value) {
        return Fixture::Event{pos, MidiMessage::controllerEvent(channel, number, value)};
      };
      const auto noteOnCh = [](int pos, int channel, int note) {
        return Fixture::Event{pos, MidiMessage::noteOn(channel, note, 1.0f)};
      };
      const auto loudness = [this](std::vector<Fixture::Event> events) {
        Fixture f;
        events.push_back(Fixture::noteOn(f.seconds(0.01), 57));
        const auto out = f.render(f.seconds(0.3), events);
        expect(allFinite(out));
        return rms(out, 0, f.seconds(0.1), f.seconds(0.3));
      };
      const float full = loudness({});
      expectGreaterThan(full, 0.01f);
      expectWithinAbsoluteError(loudness({cc(0, 1, 7, 127), cc(0, 1, 11, 127)}), full, full * 1e-4f,
                                "127 is the same as no CC");
      expectLessThan(loudness({cc(0, 1, 7, 0)}), full * 1e-3f, "CC#7 = 0 is silent");
      expectLessThan(loudness({cc(0, 1, 11, 0)}), full * 1e-3f, "CC#11 = 0 is silent");
      const float half = loudness({cc(0, 1, 7, 64)});
      expectWithinAbsoluteError(half / full, ChannelVolume::gainOf(64, 127), 0.05f, "CC#7 = 64 follows the curve");
      expectWithinAbsoluteError(loudness({cc(0, 2, 7, 0)}), full, full * 1e-4f, "a CC on channel 2 leaves channel 1");

      // 鳴っている途中の CC: 小さくなり、段差でプチッと鳴らない
      Fixture f;
      const int at = f.seconds(0.15);
      const auto out = f.render(f.seconds(0.3), {noteOnCh(0, 1, 57), cc(at, 1, 7, 0)});
      expectLessThan(rms(out, 0, at + f.seconds(0.08), f.seconds(0.3)), full * 1e-3f);
      float maxStep = 0.0f, maxStepBefore = 0.0f;
      for (int i = 1; i < out.getNumSamples(); ++i) {
        const float d = std::abs(out.getSample(0, i) - out.getSample(0, i - 1));
        auto& m = i < at - 16 ? maxStepBefore : maxStep;
        m = std::max(m, d);
      }
      expectLessThan(maxStep, maxStepBefore * 1.01f + 1e-6f, "no jump larger than the waveform's own edges");
    }

    beginTest("A stolen voice starts the next note without a click");
    {
      for (const auto* voicing : {"MONO", "POLY"}) {
        Fixture f;
        setParam(f.processor, "OSC_WAVE_TYPE", (float)OSC_WAVE_TYPES.indexOf("Pure_Sine"));
        setParam(f.processor, "VOICING_TYPE", (float)VOICING_SWITCH.indexOf(voicing));
        // MONO は 2 音目で、POLY は 9 音目でボイスを奪う（どれも押したまま）
        std::vector<Fixture::Event> events;
        const int notes = String(voicing) == "MONO" ? 1 : VOICE_MAX;
        for (int n = 0; n < notes; ++n) {
          events.push_back(Fixture::noteOn(0, 45 + n * 2));
        }
        const int at = f.seconds(0.2) + 37;  // 波形の途中
        events.push_back(Fixture::noteOn(at, 76));
        const auto out = f.render(f.seconds(0.3), events);
        float steady = 0.0f, around = 0.0f;
        for (int i = 1; i < out.getNumSamples(); ++i) {
          const float d = std::abs(out.getSample(0, i) - out.getSample(0, i - 1));
          // 定常の段差は奪う前と後（高い音ほど大きい）の両方で測る
          if ((i > f.seconds(0.1) && i < at - 64) || i >= at + 256) {
            steady = std::max(steady, d);
          } else if (i >= at - 4 && i < at + 64) {
            around = std::max(around, d);
          }
        }
        expectGreaterThan(steady, 0.0f);
        expectLessThan(around, steady * 3.0f, String(voicing) + ": no jump where the voice is stolen");
      }
    }
  }
};

static ProcessorTests processorTests;
