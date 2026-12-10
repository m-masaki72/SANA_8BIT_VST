// 音色の共通形式（JSON）、自作の音色のフォルダ、プリセットの帯
#include <JuceHeader.h>

#include "DSP/FactoryPresets.h"
#include "DSP/PresetFormat.h"
#include "GUI/PresetBar.h"
#include "PluginProcessor.h"
#include "PresetLibrary.h"
#include "TestHelpers.h"

using namespace sana_test;
using StepTable::RowKind;

namespace {
bool samePatch(const Patch::Data& a, const Patch::Data& b) {
  return Patch::toValueTree(a).isEquivalentTo(Patch::toValueTree(b));
}

var parse(const String& text) { return JSON::parse(text); }

// 既定から変えた音色（パッチ・つまみの両方）
void makeDistinctSound(PluginProcessor& p) {
  Patch::Data data;
  auto& l1 = data.layers[0];
  l1.dcBlock = true;
  l1.palette.slots[0] = Wave::Slot::builtin(Wave::Shape::Square25);
  l1.palette.slots[1] = Wave::Slot::customOf(Wave::roughSawTemplate());
  auto& volume = l1.table.row(RowKind::Volume);
  volume.steps = {15, 12, 9, 6, 3};
  volume.loopStart = 1;
  volume.loopEnd = 2;
  volume.releasePoint = 3;
  volume.interpolation = StepTable::Interpolation::Linear;
  volume.length.ms = 25.0f;
  auto& arp = l1.table.row(RowKind::Arpeggio);
  arp.steps = {0, 12, 7};
  arp.mode = (int)StepTable::ArpeggioMode::Fixed;
  arp.length.tempoSync = true;
  arp.length.division = 32;
  l1.table.row(RowKind::Wave).steps = {0, 1, 1, 0};
  auto& l2 = data.layers[1];
  l2.palette.slots[3] = Wave::Slot::builtin(Wave::Shape::NoiseShort);
  auto& pitch = l2.table.row(RowKind::Pitch);
  pitch.steps = {-50, 10};
  pitch.mode = (int)StepTable::PitchMode::Accumulate;
  p.getPatch().load(data);

  setParam(p, "L2_LAYER_ENABLE", 1.0f);
  setParam(p, "L2_LAYER_PAN", -35.0f);
  setParam(p, "L2_LAYER_FILTER_TYPE", 2.0f);
  setParam(p, "LAYER_RESONANCE", 42.5f);
  setParam(p, "L2_VIBRATO_DEPTH", 3.25f);
  setParam(p, "CIRCUIT_TYPE", 3.0f);
  setParam(p, "CIRCUIT_BITS", 6.0f);
  setParam(p, "CHORUS_MIX", 40.0f);
  setParam(p, "ECHO_ENABLE", 1.0f);
  setParam(p, "REVERB_SIZE", 80.0f);
  setParam(p, "VOICING_TYPE", 2.0f);
  setParam(p, "VOLUME", -12.0f);
}

struct TempDir {
  TempDir() : dir(File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("sana_presets", "")) {}
  ~TempDir() { dir.deleteRecursively(); }
  File dir;
};
}  // namespace

class PresetFormatTests : public UnitTest {
 public:
  PresetFormatTests() : UnitTest("Preset format", "Parameters") {}

  void runTest() override {
    beginTest("The key table covers every host parameter except the program index, once");
    {
      PluginProcessor p;
      StringArray mapped;
      for (const auto& key : PresetFormat::keys()) {
        const bool perLayer = String(key.section) == "osc" || String(key.section) == "mixer";
        for (int layer = 0; layer < (perLayer ? 2 : 1); ++layer) {
          const auto id = PresetFormat::paramIdFor(key, layer);
          expect(p.findParameter(id) != nullptr, "missing " + id);
          expect(!mapped.contains(id), "twice " + id);
          mapped.add(id);
        }
      }
      for (auto* param : p.getParameters()) {
        const auto id = dynamic_cast<RangedAudioParameter*>(param)->paramID;
        expect(id == "PROGRAM_INDEX" || mapped.contains(id), "not in the table " + id);
      }
    }

    beginTest("A preset round-trips through JSON text into another processor");
    {
      PluginProcessor p;
      makeDistinctSound(p);
      const auto text = JSON::toString(p.presetJson("My Sound"));

      PluginProcessor q;
      const auto result = q.applyPreset(parse(text), true, "Load");
      expect(result.ok);
      expect(result.rejected.isEmpty(), result.rejected.joinIntoString("; "));
      expectEquals(result.name, String("My Sound"));
      expectEquals(q.getPresetName(), String("My Sound"));
      expect(samePatch(q.getPatch().snapshot(), p.getPatch().snapshot()));
      for (auto* param : p.getParameters()) {
        const auto id = dynamic_cast<RangedAudioParameter*>(param)->paramID;
        if (id != "PROGRAM_INDEX") {
          expectWithinAbsoluteError(getParam(q, id), getParam(p, id), 1e-3f, id);
        }
      }
    }

    beginTest("The JSON uses names for choices and A to D for the wave row");
    {
      PluginProcessor p;
      makeDistinctSound(p);
      const auto json = p.presetJson("x");
      expectEquals(json["format"].toString(), String(PresetFormat::FORMAT_NAME));
      expectEquals(json["effects"]["circuit"]["model"].toString(), String("PSG"));
      expectEquals(json["layers"]["voicing"]["mode"].toString(), String("PORTAMENTO"));
      expectWithinAbsoluteError((double)json["layers"]["L2"]["pan"], -35.0, 1e-6);
      expectEquals(json["oscillators"][1]["knobs"]["filterType"].toString(), String("BandPass"));
      expectEquals(json["oscillators"][0]["palette"][0].toString(), String("Square25"));
      expect(json["oscillators"][0]["palette"][1]["custom"].isArray());
      const auto waveRow = json["oscillators"][0]["rows"][(int)RowKind::Wave];
      expectEquals(waveRow["row"].toString(), String("wave"));
      expectEquals(waveRow["steps"][1].toString(), String("B"));
      expectEquals(json["oscillators"][0]["rows"][(int)RowKind::Arpeggio]["mode"].toString(), String("fixed"));
    }

    beginTest("A diff changes only what it names");
    {
      PluginProcessor p;
      makeDistinctSound(p);
      const auto before = p.getPatch().snapshot();
      const float pan = getParam(p, "L2_LAYER_PAN");
      const auto result = p.applyPreset(parse(R"({"effects": {"chorus": {"mix": 10}},
                                                  "oscillators": [{"layer": 2, "palette": [null, "Sine"]}]})"),
                                        false, "AI");
      expect(result.rejected.isEmpty(), result.rejected.joinIntoString("; "));
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 10.0f, 1e-3f);
      expectWithinAbsoluteError(getParam(p, "L2_LAYER_PAN"), pan, 1e-3f);
      auto expected = before;
      expected.layers[1].palette.slots[1] = Wave::Slot::builtin(Wave::Shape::Sine);
      expect(samePatch(p.getPatch().snapshot(), expected));
    }

    beginTest("A full preset resets what it does not name to the defaults");
    {
      PluginProcessor p;
      makeDistinctSound(p);
      p.applyPreset(parse(R"({"name": "Bare", "effects": {"reverb": {"mix": 20}}})"), true, "Load");
      expectWithinAbsoluteError(getParam(p, "REVERB_MIX"), 20.0f, 1e-3f);
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), defaultOf(p, "CHORUS_MIX"), 1e-3f);
      expectWithinAbsoluteError(getParam(p, "VOLUME"), defaultOf(p, "VOLUME"), 1e-3f);
      expect(samePatch(p.getPatch().snapshot(), Patch::Data()));
    }

    beginTest("Loading is one undo step for the patch and the knobs");
    {
      PluginProcessor p;
      makeDistinctSound(p);
      const auto before = p.getPatch().snapshot();
      const auto json = p.presetJson("before");
      p.applyPreset(parse(R"({"effects": {"circuit": {"bits": 2}}, "oscillators": [{"layer": 1, "rows": [{"row": "volume", "steps": [1]}]}]})"),
                    false, "AI");
      expectWithinAbsoluteError(getParam(p, "CIRCUIT_BITS"), 2.0f, 1e-3f);
      expect(p.getPatch().undo());
      expectWithinAbsoluteError(getParam(p, "CIRCUIT_BITS"), 6.0f, 1e-3f);
      expect(samePatch(p.getPatch().snapshot(), before));
      expect(p.getPatch().redo());
      expectWithinAbsoluteError(getParam(p, "CIRCUIT_BITS"), 2.0f, 1e-3f);
    }

    beginTest("Bad values are clamped, skipped or reported, never applied raw");
    {
      PluginProcessor p;
      const auto result = p.applyPreset(parse(R"({
          "unknownTop": 1,
          "oscillators": [
            {"layer": 1, "knobs": {"resonance": 500, "filterType": "Nope", "mystery": 3},
             "palette": ["Square50", "NotAWave", {"custom": [99, -4]}, "Custom", "Sine"],
             "rows": [{"row": "wave", "steps": ["A", "E"]},
                      {"row": "volume", "steps": [20, -3, 7], "loop": [5, 9], "release": 99, "stepMs": 0},
                      {"row": "arpeggio", "steps": [1], "mode": "sideways"},
                      {"row": "growl", "steps": [1]}]},
            {"layer": 3}],
          "effects": {"circuit": {"model": 7, "bits": 100}, "echo": "loud"}})"),
                                        false, "AI");
      expect(result.ok);
      const auto rejected = result.rejected.joinIntoString("\n");
      expect(rejected.contains("filterType"), rejected);
      expect(rejected.contains("palette[1]"), rejected);
      expect(rejected.contains("palette[3]"), rejected);
      expect(rejected.contains("more than 4 slots"), rejected);
      expect(rejected.contains("(wave).steps"), rejected);
      expect(rejected.contains("(arpeggio).mode"), rejected);
      expect(rejected.contains("growl"), rejected);
      expect(rejected.contains("oscillators[1].layer"), rejected);
      expect(rejected.contains("effects.circuit.model"), rejected);
      expect(rejected.contains("effects.echo"), rejected);
      expect(!rejected.contains("mystery") && !rejected.contains("unknownTop"), rejected);

      expectWithinAbsoluteError(getParam(p, "LAYER_RESONANCE"), 100.0f, 1e-3f);  // クランプ
      expectEquals(getParam(p, "LAYER_FILTER_TYPE"), defaultOf(p, "LAYER_FILTER_TYPE"));
      expectEquals(getParam(p, "CIRCUIT_TYPE"), defaultOf(p, "CIRCUIT_TYPE"));
      expectWithinAbsoluteError(getParam(p, "CIRCUIT_BITS"), 16.0f, 1e-3f);
      const auto data = p.getPatch().snapshot();
      const auto& l1 = data.layers[0];
      expect(l1.palette.slots[2].shape == Wave::Shape::Custom);
      expectEquals(l1.palette.slots[2].custom[0], 15);
      expectEquals(l1.palette.slots[2].custom[1], 0);
      const auto& volume = l1.table.row(RowKind::Volume);
      expect(volume.steps == std::vector<int>{15, 0, 7});
      expectEquals(volume.loopStart, -1);
      expectEquals(volume.releasePoint, -1);
      expectEquals(volume.length.ms, StepTable::StepLength::MS_MIN);
      expectEquals(l1.table.row(RowKind::Arpeggio).mode, 0);
    }

    beginTest("Long rows are cut and non-objects are refused");
    {
      PluginProcessor p;
      String steps;
      for (int i = 0; i < StepTable::STEP_MAX + 20; ++i) {
        steps << (i > 0 ? "," : "") << "5";
      }
      const auto result = p.applyPreset(
          parse("{\"oscillators\": [{\"layer\": 1, \"rows\": [{\"row\": \"volume\", \"steps\": [" + steps + "]}]}]}"),
          false, "AI");
      expectEquals((int)p.getPatch().snapshot().layers[0].table.row(RowKind::Volume).steps.size(), StepTable::STEP_MAX);
      expect(result.rejected.joinIntoString("").contains("cut"));

      const auto before = p.getPatch().snapshot();
      for (const auto* text : {"[1, 2]", "\"hello\"", "42", "null"}) {
        const auto bad = p.applyPreset(parse(text), true, "Load");
        expect(!bad.ok, text);
      }
      expect(samePatch(p.getPatch().snapshot(), before));
    }

    beginTest("The preset name is saved in the state; factory presets set it");
    {
      PluginProcessor p;
      expectEquals(p.getPresetName(), FactoryPresets::getName(0));
      p.applyPreset(parse(R"({"name": "Saved Name"})"), true, "Load");
      MemoryBlock mb;
      p.getStateInformation(mb);
      PluginProcessor q;
      q.setStateInformation(mb.getData(), (int)mb.getSize());
      expectEquals(q.getPresetName(), String("Saved Name"));
      q.loadFactoryPreset(3);
      expectEquals(q.getPresetName(), FactoryPresets::getName(3));
      // 同じ番号でも読み直す
      setParam(q, "CHORUS_MIX", 50.0f);
      q.loadFactoryPreset(3);
      expectWithinAbsoluteError(getParam(q, "CHORUS_MIX"), defaultOf(q, "CHORUS_MIX"), 1e-3f);
    }

    beginTest("The library saves, lists in name order and reads presets");
    {
      TempDir temp;
      PresetLibrary library(temp.dir);
      expect(library.userPresets().isEmpty());
      PluginProcessor p;
      expect(library.save("b sound", p.presetJson("b sound")) != File());
      expect(library.save("A/sound:2", p.presetJson("A/sound:2")) != File());
      expect(library.save("a sound 10", p.presetJson("a")) != File());
      expect(library.save("   ", p.presetJson("")) == File());
      const auto files = library.userPresets();
      expectEquals(files.size(), 3);
      expectEquals(files[0].getFileNameWithoutExtension(), String("a sound 10"));
      expectEquals(files[1].getFileNameWithoutExtension(), String("Asound2"));  // 使えない文字は除く
      expectEquals(files[2].getFileNameWithoutExtension(), String("b sound"));
      expectEquals(PresetLibrary::read(files[2])["name"].toString(), String("b sound"));

      const auto broken = temp.dir.getChildFile("broken.json");
      expect(broken.replaceWithText("{not json"));
      expect(PresetLibrary::read(broken).isVoid());
      expect(PresetLibrary::read(temp.dir.getChildFile("missing.json")).isVoid());
    }

    beginTest("Positions run through the factory presets, then the user presets");
    {
      const Array<File> users{File::getCurrentWorkingDirectory().getChildFile("a.json"),
                              File::getCurrentWorkingDirectory().getChildFile("b.json")};
      expectEquals(PresetLibrary::positionOf(3, File(), 12, users), 3);
      expectEquals(PresetLibrary::positionOf(3, users[1], 12, users), 13);
      expectEquals(PresetLibrary::positionOf(3, File::getCurrentWorkingDirectory().getChildFile("gone.json"), 12, users), 3);
      expectEquals(PresetLibrary::wrap(14, 12, users), 0);
      expectEquals(PresetLibrary::wrap(-1, 12, users), 13);
      expectEquals(PresetLibrary::wrap(-1, 12, {}), 11);
    }

    beginTest("The preset bar steps from the last factory preset into the user presets and back");
    {
      TempDir temp;
      PluginProcessor p;
      sana_gui::PresetBar bar(p, PresetLibrary(temp.dir));
      bar.setSize(400, 32);
      makeDistinctSound(p);
      const auto saved = bar.saveAs("Mine");
      expect(saved.existsAsFile());
      expectEquals(bar.displayedName(), String("Mine"));
      const auto mine = p.getPatch().snapshot();

      bar.loadPosition(FactoryPresets::count() - 1);
      expectEquals(bar.displayedName(), FactoryPresets::getName(FactoryPresets::count() - 1));
      expect(!samePatch(p.getPatch().snapshot(), mine));
      bar.step(1);
      expectEquals(bar.displayedName(), String("Mine"));
      expect(samePatch(p.getPatch().snapshot(), mine));
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 40.0f, 1e-3f);
      expectEquals(bar.currentPosition(), FactoryPresets::count());
      // カートリッジのラベル: 自作は U01、ファクトリーは P 番号、フォルダの外は USER（G24）
      expectEquals(bar.cartridgeTag(), String("U01"));
      {
        using sana_gui::PresetBar;
        const Array<File> users{temp.dir.getChildFile("a.json"), temp.dir.getChildFile("b.json"),
                                temp.dir.getChildFile("c.json")};
        expectEquals(PresetBar::cartridgeLabel(0, {}, 20, users).tag, String("P01"));
        expectEquals(PresetBar::cartridgeLabel(0, {}, 20, users).count, String("/20"));
        expectEquals(PresetBar::cartridgeLabel(19, {}, 20, users).tag, String("P20"));
        expectEquals(PresetBar::cartridgeLabel(0, users[1], 20, users).tag, String("U02"));
        expectEquals(PresetBar::cartridgeLabel(0, users[1], 20, users).count, String("/3"));
        const auto outside = PresetBar::cartridgeLabel(0, File::getSpecialLocation(File::tempDirectory).getChildFile("x.json"), 20, users);
        expectEquals(outside.tag, String("USER"));
        expect(outside.count.isEmpty());
      }
      bar.step(1);  // 最後の次は最初へ
      expectEquals(bar.displayedName(), FactoryPresets::getName(0));
      bar.step(-1);
      expectEquals(bar.displayedName(), String("Mine"));

      const auto broken = temp.dir.getChildFile("zz.json");
      expect(broken.replaceWithText("[]"));
      expect(bar.loadUserPreset(broken).isNotEmpty());

      // 読めないファイルは ◀▶ で飛ばす
      bar.loadPosition(FactoryPresets::count());
      expectEquals(bar.displayedName(), String("Mine"));
      expectEquals(bar.step(1).joinIntoString(","), String("zz.json"));
      expectEquals(bar.displayedName(), FactoryPresets::getName(0));
      expectEquals(bar.step(-1).joinIntoString(","), String("zz.json"));
      expectEquals(bar.displayedName(), String("Mine"));

      // 自作の音色の後は、ホストが同じ番号を選んでもファクトリーの音色に戻る
      const int program = p.getCurrentProgram();
      p.setCurrentProgram(program);
      expect(p.getPresetFile() == File());
      expectEquals(p.getPresetName(), FactoryPresets::getName(program));
    }

    beginTest("A long name is checked for overwriting under the name it is saved as");
    {
      TempDir temp;
      PluginProcessor p;
      sana_gui::PresetBar bar(p, PresetLibrary(temp.dir));
      const auto longName = String::repeatedString("x", PresetFormat::PRESET_NAME_MAX + 20);
      const auto saved = bar.saveAs(longName);
      expect(saved.existsAsFile());
      expect(bar.library().fileFor(sana_gui::PresetBar::savedName(longName)) == saved);
      expect(bar.library().fileFor(longName) != saved, "the untruncated name would miss the file");
      expect(bar.library().fileFor("  ") == File());
    }
  }
};

static PresetFormatTests presetFormatTests;
