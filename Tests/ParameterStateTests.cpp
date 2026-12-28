#include <JuceHeader.h>

#include <thread>

#include "DSP/FactoryPresets.h"
#include "TestHelpers.h"

using namespace sana_test;

namespace {
std::unique_ptr<XmlElement> stateXml(PluginProcessor& p) {
  MemoryBlock mb;
  p.getStateInformation(mb);
  return AudioProcessor::getXmlFromBinary(mb.getData(), (int)mb.getSize());
}

void loadXml(PluginProcessor& p, const XmlElement& xml) {
  MemoryBlock mb;
  AudioProcessor::copyXmlToBinary(xml, mb);
  p.setStateInformation(mb.getData(), (int)mb.getSize());
}
}  // namespace

class ParameterStateTests : public UnitTest {
 public:
  ParameterStateTests() : UnitTest("Parameters and state", "Parameters") {}

  void runTest() override {
    beginTest("Every parameter has a unique ID");
    {
      PluginProcessor p;
      StringArray ids;
      bool allRanged = true;
      for (auto* param : p.getParameters()) {
        if (auto* r = dynamic_cast<RangedAudioParameter*>(param)) {
          ids.add(r->paramID);
        } else {
          allRanged = false;
        }
      }
      expect(allRanged);
      const int count = ids.size();
      ids.removeDuplicates(false);
      expectEquals(ids.size(), count);
      // 全 131 個から、ホストに出さない v2 のつまみ 64 個（オシレーター 7・Sweep 2・波形メモリ 32・
      // Wave Pattern 16 + 4 + 3）を引いた数
      expectEquals(count, 67);
    }

    beginTest("Parameter IDs used by saved projects still exist");
    {
      PluginProcessor p;
      for (const auto* id : {"OSC_WAVE_TYPE", "VOLUME", "AMPENV_ATTACK", "AMPENV_DECAY", "AMPENV_SUSTAIN",
                             "AMPENV_RELEASE", "OSC_COLOR_TYPE", "COLOR_DURATION", "SWEEP_SWITCH", "SWEEP_TIME",
                             "VIBRATO_ENABLE", "VIBRATO_ATTACK-DELEY-SWITCH", "VIBRATO_DEPTH", "VIBRATO_SPEED",
                             "VIBRATO_ATTACKTIME", "VOICING_TYPE", "STEP_TIME", "PITCH_BEND_RANGE",
                             "PITCH_STANDARD", "ECHO_ENABLE", "ECHO_DURATION", "ECHO_REPEAT",
                             "ECHO_VOLUMEOFFSET", "HICUT_ENABLE", "LOWCUT_ENABLE", "FILTER_HICUT-FREQ",
                             "FILTER_LOWCUT-FREQ", "PROGRAM_INDEX", "w0", "w31", "WavePattern0", "WavePattern15",
                             "WavePatternType0", "WavePatternType3", "PATTERN_ENABLE", "PATTERN_LOOP_ENABLE",
                             "PATTERN_STEP_TIME"}) {
        expect(findParam(p, id) != nullptr, String("missing parameter ") + id);
      }
    }

    beginTest("Defaults match the documented initial program");
    {
      PluginProcessor p;
      expectEquals(getParam(p, "VOLUME"), -20.0f);
      expectEquals(getParam(p, "AMPENV_SUSTAIN"), 1.0f);
      expectEquals(getParam(p, "PITCH_BEND_RANGE"), 2.0f);
      expectEquals(getParam(p, "PITCH_STANDARD"), 440.0f);
      expectEquals(getParam(p, "ECHO_REPEAT"), 1.0f);
      expectWithinAbsoluteError(getParam(p, "ECHO_DURATION"), 0.1f, 1e-4f);
      expectEquals(getParam(p, "PATTERN_LOOP_ENABLE"), 1.0f);
      expectEquals(getParam(p, "OSC_WAVE_TYPE"), 0.0f);
      expectEquals(p.voicingParameters.VoicingSwitch->getIndex(), 0);
    }

    beginTest("Pitch bend range is 0..24 with default 2");
    {
      PluginProcessor p;
      auto* r = findParam(p, "PITCH_BEND_RANGE");
      expect(r != nullptr);
      expectEquals(r->getNormalisableRange().start, 0.0f);
      expectEquals(r->getNormalisableRange().end, 24.0f);
      expectEquals(defaultOf(p, "PITCH_BEND_RANGE"), 2.0f);
    }

    beginTest("Echo parameter ranges match the preallocated maximum");
    {
      PluginProcessor p;
      expectEquals(findParam(p, "ECHO_DURATION")->getNormalisableRange().end, ECHO_DURATION_MAX);
      expectEquals(findParam(p, "ECHO_REPEAT")->getNormalisableRange().end, (float)ECHO_REPEAT_MAX);
    }

    beginTest("ProgramIndex is not automatable");
    {
      PluginProcessor p;
      auto* r = findParam(p, "PROGRAM_INDEX");
      expect(r != nullptr);
      expect(!r->isAutomatable());
      int automatable = 0;
      for (auto* param : p.getParameters()) {
        automatable += param->isAutomatable() ? 1 : 0;
      }
      expectEquals(automatable, p.getParameters().size() - 1);
    }

    beginTest("Retired v2 knobs are hidden from the host but still saved and loaded");
    {
      PluginProcessor p;
      StringArray hostIds;
      for (auto* param : p.getParameters()) {
        hostIds.add(dynamic_cast<RangedAudioParameter*>(param)->paramID);
      }
      for (auto* id : {"OSC_WAVE_TYPE", "AMPENV_ATTACK", "AMPENV_SUSTAIN", "SWEEP_SWITCH", "OSC_COLOR_TYPE",
                       "w0", "WavePatternType0", "PATTERN_ENABLE"}) {
        expect(!hostIds.contains(id), id);
        expect(p.findParameter(id) != nullptr, id);
      }
      for (auto* id : {"VOLUME", "PROGRAM_INDEX", "VIBRATO_ENABLE", "LAYER_LEVEL", "L2_LAYER_LEVEL"}) {
        expect(hostIds.contains(id), id);
      }

      // 隠したつまみも状態に入り、読み込める（古い状態の変換に使う）
      setParam(p, "AMPENV_SUSTAIN", 0.25f);
      auto xml = stateXml(p);
      PluginProcessor q;
      loadXml(q, *xml);
      expectWithinAbsoluteError(getParam(q, "AMPENV_SUSTAIN"), 0.25f, 1e-4f);
    }

    beginTest("State XML carries the version attribute");
    {
      PluginProcessor p;
      auto xml = stateXml(p);
      expect(xml != nullptr);
      expect(xml->hasTagName("SimpleSynthParameters"));
      expectEquals(xml->getIntAttribute(STATE_VERSION_ATTRIBUTE), STATE_VERSION);
      expect(xml->hasAttribute("OSC_WAVE_TYPE_NAME"));
    }

    beginTest("Full state round-trip restores every parameter");
    {
      PluginProcessor a;
      Random rng(42);
      for (auto* param : a.getParameters()) {
        if (param->isAutomatable()) {
          param->setValue(rng.nextFloat());
        }
      }
      auto xml = stateXml(a);

      PluginProcessor b;
      loadXml(b, *xml);
      auto& pa = a.getParameters();
      auto& pb = b.getParameters();
      expectEquals(pa.size(), pb.size());
      int mismatches = 0;
      String firstMismatch;
      for (int i = 0; i < pa.size(); ++i) {
        auto* ra = dynamic_cast<RangedAudioParameter*>(pa[i]);
        auto* rb = dynamic_cast<RangedAudioParameter*>(pb[i]);
        const float va = ra->convertFrom0to1(ra->getValue());
        const float vb = rb->convertFrom0to1(rb->getValue());
        const auto& range = ra->getNormalisableRange();
        const float tol = std::max(1e-4f, (range.end - range.start) * 1e-5f);
        if (std::abs(va - vb) > tol) {
          if (mismatches++ == 0) {
            firstMismatch = ra->paramID + ": " + String(va) + " vs " + String(vb);
          }
        }
      }
      expectEquals(mismatches, 0, firstMismatch);
    }

    beginTest("Missing attributes fall back to the parameter defaults");
    {
      PluginProcessor p;
      setParam(p, "VOLUME", 3.0f);
      setParam(p, "PITCH_BEND_RANGE", 12.0f);
      setParam(p, "PATTERN_LOOP_ENABLE", 0.0f);
      setParam(p, "PATTERN_STEP_TIME", 0.5f);
      XmlElement xml("SimpleSynthParameters");
      xml.setAttribute(STATE_VERSION_ATTRIBUTE, STATE_VERSION);
      loadXml(p, xml);
      expectEquals(getParam(p, "VOLUME"), -20.0f);
      expectEquals(getParam(p, "PITCH_BEND_RANGE"), 2.0f);
      expectEquals(getParam(p, "PATTERN_LOOP_ENABLE"), 1.0f);
      expectWithinAbsoluteError(getParam(p, "PATTERN_STEP_TIME"), 0.1f, 1e-4f);
    }

    beginTest("Unknown root tag is ignored");
    {
      PluginProcessor p;
      setParam(p, "VOLUME", 3.0f);
      XmlElement xml("SomethingElse");
      xml.setAttribute("VOLUME", -30.0);
      loadXml(p, xml);
      expectWithinAbsoluteError(getParam(p, "VOLUME"), 3.0f, 1e-4f);
    }

    beginTest("Garbage state data does not crash");
    {
      PluginProcessor p;
      const char junk[] = "not a valid state";
      p.setStateInformation(junk, (int)sizeof(junk));
      p.setStateInformation(nullptr, 0);
      expectEquals(getParam(p, "VOLUME"), -20.0f);
    }

    beginTest("v1 states map wave indices by name");
    {
      PluginProcessor p;
      XmlElement xml("SimpleSynthParameters");  // version も OSC_COLOR_TYPE も無い = v1
      xml.setAttribute("OSC_WAVE_TYPE", 10);      // v1 の "NES_LongNoise"
      xml.setAttribute("WavePatternType0", 12);   // v1 の "Pure_Lo-bitNoise" → Rough_Noise
      xml.setAttribute("WavePatternType1", 13);   // v1 の "Waveform Memory"
      loadXml(p, xml);
      expectEquals(p.chipOscParameters.OscWaveType->getCurrentChoiceName(), String("NES_LongNoise"));
      expectEquals(p.wavePatternParameters.WaveTypes[0]->getCurrentChoiceName(), String("Rough_Noise"));
      expectEquals(p.wavePatternParameters.WaveTypes[1]->getCurrentChoiceName(), String("Waveform Memory"));
    }

    beginTest("version attribute disables the v1 mapping");
    {
      PluginProcessor p;
      XmlElement xml("SimpleSynthParameters");
      xml.setAttribute(STATE_VERSION_ATTRIBUTE, STATE_VERSION);
      xml.setAttribute("OSC_WAVE_TYPE", 10);
      loadXml(p, xml);
      expectEquals(p.chipOscParameters.OscWaveType->getCurrentChoiceName(), OSC_WAVE_TYPES[10]);
    }

    beginTest("v2 states (OSC_COLOR_TYPE present, no version) keep indices");
    {
      PluginProcessor p;
      XmlElement xml("SimpleSynthParameters");
      xml.setAttribute("OSC_COLOR_TYPE", 0);
      xml.setAttribute("OSC_WAVE_TYPE", 4);
      loadXml(p, xml);
      expectEquals(p.chipOscParameters.OscWaveType->getCurrentChoiceName(), String("NES_LongNoise"));
    }

    beginTest("Saved wave names win over indices");
    {
      PluginProcessor p;
      XmlElement xml("SimpleSynthParameters");
      xml.setAttribute(STATE_VERSION_ATTRIBUTE, STATE_VERSION);
      xml.setAttribute("OSC_WAVE_TYPE", 0);
      xml.setAttribute("OSC_WAVE_TYPE_NAME", "Pure_Sine");
      loadXml(p, xml);
      expectEquals(p.chipOscParameters.OscWaveType->getCurrentChoiceName(), String("Pure_Sine"));
    }

    beginTest("Out-of-range values are clamped on load");
    {
      PluginProcessor p;
      XmlElement xml("SimpleSynthParameters");
      xml.setAttribute(STATE_VERSION_ATTRIBUTE, STATE_VERSION);
      xml.setAttribute("VOLUME", 999.0);
      xml.setAttribute("ECHO_REPEAT", 99);
      xml.setAttribute("PITCH_BEND_RANGE", -5);
      xml.setAttribute("OSC_WAVE_TYPE", 1000);
      xml.setAttribute("w0", 99);
      loadXml(p, xml);
      // 正規化値の往復で ulp 単位の誤差が出る環境（macOS arm64 の FMA 等）があるため許容誤差で比べる
      expectWithinAbsoluteError(getParam(p, "VOLUME"), 8.0f, 1.0e-4f);
      expectEquals(getParam(p, "ECHO_REPEAT"), (float)ECHO_REPEAT_MAX);
      expectEquals(getParam(p, "PITCH_BEND_RANGE"), 0.0f);
      expect(p.chipOscParameters.OscWaveType->getIndex() < OSC_WAVE_TYPES.size());
      expectEquals(getParam(p, "w0"), 15.0f);
    }

    beginTest("Booleans round-trip as booleans");
    {
      PluginProcessor a;
      setParam(a, "VIBRATO_ENABLE", 1.0f);
      setParam(a, "VIBRATO_ATTACK-DELEY-SWITCH", 0.0f);
      setParam(a, "ECHO_ENABLE", 1.0f);
      setParam(a, "PATTERN_ENABLE", 1.0f);
      setParam(a, "PATTERN_LOOP_ENABLE", 0.0f);
      auto xml = stateXml(a);
      PluginProcessor b;
      loadXml(b, *xml);
      expect(b.vibratoParameters.VibratoEnable->get());
      expect(!b.vibratoParameters.VibratoAttackDeleySwitch->get());
      expect(b.midiEchoParameters.IsEchoEnable->get());
      expect(b.wavePatternParameters.PatternEnabled->get());
      expect(!b.wavePatternParameters.LoopEnabled->get());
    }

    beginTest("Tail length = longest enabled layer release + volume row + echo + reverb");
    {
      PluginProcessor p;
      setParam(p, "REVERB_MIX", 0.0f);
      setParam(p, "ECHO_ENABLE", 0.0f);
      setParam(p, "LAYER_RELEASE", 1500.0f);
      setParam(p, "L2_LAYER_RELEASE", 3000.0f);
      setParam(p, "L2_LAYER_ENABLE", 0.0f);
      setParam(p, "AMPENV_RELEASE", 4.0f);  // v2 の隠したつまみは数えない
      expectWithinAbsoluteError(p.getTailLengthSeconds(), 1.5 + 1.0, 1e-3);
      setParam(p, "L2_LAYER_ENABLE", 1.0f);
      expectWithinAbsoluteError(p.getTailLengthSeconds(), 3.0 + 1.0, 1e-3, "the longer release of an enabled layer");
      setParam(p, "ECHO_DURATION", 0.5f);
      setParam(p, "ECHO_REPEAT", 3.0f);
      setParam(p, "ECHO_ENABLE", 1.0f);
      expectWithinAbsoluteError(p.getTailLengthSeconds(), 4.0 + 1.5, 1e-3);
      setParam(p, "REVERB_SIZE", 100.0f);
      setParam(p, "REVERB_MIX", 30.0f);
      expectWithinAbsoluteError(p.getTailLengthSeconds(), 5.5 + 5.0, 1e-3, "a big reverb adds its decay");
    }

    beginTest("Selecting a preset updates the program index; getCurrentProgram has no side effects");
    {
      PluginProcessor p;
      for (int i = 0; i < p.getNumPrograms(); ++i) {
        p.setCurrentProgram(i);
        expectEquals(p.getCurrentProgram(), i);
        auto before = stateXml(p);
        p.getCurrentProgram();
        auto after = stateXml(p);
        expect(before->isEquivalentTo(after.get(), false), "getCurrentProgram changed state");
      }
    }

    beginTest("Selecting the initial program resets parameters");
    {
      PluginProcessor p;
      p.setCurrentProgram(3);
      setParam(p, "ECHO_ENABLE", 1.0f);
      setParam(p, "PATTERN_ENABLE", 1.0f);
      setParam(p, "w5", 9.0f);
      p.setCurrentProgram(0);
      expectEquals(getParam(p, "ECHO_ENABLE"), 0.0f);
      expectEquals(getParam(p, "PATTERN_ENABLE"), 0.0f);
      // 波形メモリはユーザーが描いた波形なのでプリセット切替では保持する（v2.00 と同じ挙動）
      expectEquals(getParam(p, "w5"), 9.0f);
      expectEquals(getParam(p, "VOLUME"), -20.0f);
    }

    beginTest("Factory preset data uses known parameter IDs and valid values");
    {
      PluginProcessor p;
      expectEquals(FactoryPresets::count(), NUM_OF_PRESETS);
      expectEquals(p.getNumPrograms(), NUM_OF_PRESETS);
      expectEquals(p.getProgramName(0), String("Initial Program"));
      for (int i = 0; i < FactoryPresets::count(); ++i) {
        expect(p.getProgramName(i).isNotEmpty(), "preset " + String(i) + " has no name");
        // メニューのフォルダ: Initial Program だけが直下、ほかは決まったフォルダのどれか
        const auto folder = FactoryPresets::getCategory(i);
        expect(i == 0 ? folder.isEmpty() : FactoryPresets::categories().contains(folder),
               p.getProgramName(i) + ": category '" + folder + "'");
        if (const auto v3 = FactoryPresets::getPreset(i); v3.isObject()) {
          // V3 のプリセットは共通形式で、棄却される項目がない
          expect(i >= 12, "v2 presets keep the params form");
          const auto result = p.decodePreset(v3, PresetFormat::Options{true, PresetFormat::SCOPE_ALL, false});
          expect(result.ok);
          expect(result.rejected.isEmpty(), p.getProgramName(i) + ": " + result.rejected.joinIntoString(", "));
          expectEquals(result.name, p.getProgramName(i));
          continue;
        }
        expect(i < 12, "preset " + String(i) + " is neither form");
        auto* params = FactoryPresets::getParams(i).getDynamicObject();
        expect(params != nullptr, "preset " + String(i) + " has no params");
        if (params == nullptr) {
          continue;
        }
        for (const auto& [id, value] : params->getProperties()) {
          auto* param = p.findParameter(id.toString());
          expect(param != nullptr, "unknown ID " + id.toString());
          expect(param != nullptr && setParameterFromVar(*param, value), "bad value for " + id.toString());
        }
      }
      auto* wave = p.findParameter("OSC_WAVE_TYPE");
      expect(!setParameterFromVar(*wave, "NoSuchWave"));
      expect(!setParameterFromVar(*wave, 3));
      expect(!setParameterFromVar(*p.findParameter("ECHO_ENABLE"), 1.0));
      expect(setParameterFromVar(*p.findParameter("VOLUME"), 100.0));
      expectWithinAbsoluteError(getParam(p, "VOLUME"), 8.0f, 1e-4f);
    }

    beginTest("V3 factory presets load layers, effects and step rows, and the next preset resets them");
    {
      PluginProcessor p;
      int gbBass = -1;
      for (int i = 0; i < p.getNumPrograms(); ++i) {
        if (p.getProgramName(i) == "GB Bass") {
          gbBass = i;
        }
      }
      expect(gbBass >= 12);
      p.setCurrentProgram(gbBass);
      expectEquals(p.getCurrentProgram(), gbBass);
      expectEquals(p.getPresetName(), String("GB Bass"));
      const auto json = p.presetJson("x");
      expectEquals(json["effects"]["circuit"]["model"].toString(), String("GameBoy"));
      expect((bool)json["layers"]["L2"]["enable"]);
      expectEquals((int)json["layers"]["L2"]["detuneSemi"], -12);
      // 読み込みは Undo 履歴に積まない
      expect(!p.getPatch().undoManager().canUndo());

      // 演奏の設定（発音モード・基準ピッチ）は変えない
      setParam(p, "VOICING_TYPE", 1.0f);
      setParam(p, "PITCH_STANDARD", 442.0f);
      p.setCurrentProgram(gbBass + 1);
      expectEquals(getParam(p, "VOICING_TYPE"), 1.0f);
      expectEquals(getParam(p, "PITCH_STANDARD"), 442.0f);

      p.setCurrentProgram(0);
      const auto reset = p.presetJson("x");
      expectEquals(reset["effects"]["circuit"]["model"].toString(), String("None"));
      expect(!(bool)reset["layers"]["L2"]["enable"]);
    }

    beginTest("A host may load state and programs from another thread: the sound and the saved state change at once");
    {
      int gbBass = -1;
      for (int i = 0; i < FactoryPresets::count(); ++i) {
        if (FactoryPresets::getName(i) == "GB Bass") {
          gbBass = i;
        }
      }
      PluginProcessor source;
      source.setCurrentProgram(gbBass);
      MemoryBlock saved;
      source.getStateInformation(saved);

      auto patchOf = [](const MemoryBlock& state) {
        const auto xml = AudioProcessor::getXmlFromBinary(state.getData(), (int)state.getSize());
        return ValueTree::fromXml(*xml->getChildByName("PATCH"));
      };

      PluginProcessor p;
      std::thread([&] { p.setStateInformation(saved.getData(), (int)saved.getSize()); }).join();
      // ツリー（GUI・Undo）はまだ触らない。音と、すぐ後の保存はもう新しい中身
      expect(!p.getPatch().tree().isEquivalentTo(source.getPatch().tree()));
      MemoryBlock again;
      p.getStateInformation(again);
      expect(patchOf(again).isEquivalentTo(patchOf(saved)));
      expectEquals(p.getPresetName(), String("GB Bass"));
      // メッセージスレッドでツリーを揃える。macOS は最初のイベント処理が遅いので、決まった時間ではなく揃うまで待つ
      auto dispatchUntilTreeIs = [&](const ValueTree& expected) {
        const auto start = Time::getMillisecondCounter();
        while (!p.getPatch().tree().isEquivalentTo(expected) && Time::getMillisecondCounter() - start < 5000) {
          MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        logMessage("tree committed after " + String(Time::getMillisecondCounter() - start) + " ms");
        return p.getPatch().tree().isEquivalentTo(expected);
      };
      expect(dispatchUntilTreeIs(source.getPatch().tree()));
      expect(!p.isModified());
      expect(!p.getPatch().undoManager().canUndo());

      PluginProcessor fresh;
      std::thread([&] { p.setCurrentProgram(0); }).join();
      expect(Patch::toValueTree(p.getPatch().published()).isEquivalentTo(fresh.getPatch().tree()));
      expectEquals(p.getPresetName(), FactoryPresets::getName(0));
      expect(dispatchUntilTreeIs(fresh.getPatch().tree()));
      expect(!p.isModified());
    }
  }
};

static ParameterStateTests parameterStateTests;
