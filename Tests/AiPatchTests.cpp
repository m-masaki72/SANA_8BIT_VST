// AI の差分（§4.3）: 形の展開、変更範囲、AI の上限、3 案の取り出し、共通スキーマ
#include <JuceHeader.h>

#include "DSP/FactoryPresets.h"
#include "DSP/PresetFormat.h"
#include "DSP/StepEdit.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using namespace sana_test;
using StepTable::RowKind;

namespace {
var parse(const String& text) { return JSON::parse(text); }

PresetFormat::Options aiOptions(int scope = PresetFormat::SCOPE_ALL) {
  PresetFormat::Options options;
  options.ai = true;
  options.scope = scope;
  return options;
}

PresetFormat::Lookup lookupOf(PluginProcessor& p) {
  return [&p](const String& id) { return p.findParameter(id); };
}

File schemaDir() { return File(SANA_TESTS_DIR).getParentDirectory().getChildFile("schema"); }

String stateOf(PluginProcessor& p) {
  MemoryBlock mb;
  p.getStateInformation(mb);
  return mb.toBase64Encoding();
}

// JSON Schema の、このスキーマで使う範囲だけを確かめる（type / enum / properties / additionalProperties /
// required / items / anyOf）。問題がなければ空
String validate(const var& value, const var& schema, const String& path) {
  if (auto* alternatives = schema["anyOf"].getArray()) {
    for (const auto& alternative : *alternatives) {
      if (validate(value, alternative, path).isEmpty()) {
        return {};
      }
    }
    return path + ": matches no alternative";
  }
  const auto type = schema["type"].toString();
  if (type == "object") {
    auto* o = value.getDynamicObject();
    if (o == nullptr) {
      return path + ": not an object";
    }
    const auto properties = schema["properties"];
    for (const auto& p : o->getProperties()) {
      if (!properties.hasProperty(p.name)) {
        return path + "." + p.name.toString() + ": not in the schema";
      }
      const auto problem = validate(p.value, properties[p.name], path + "." + p.name.toString());
      if (problem.isNotEmpty()) {
        return problem;
      }
    }
    if (auto* required = schema["required"].getArray()) {
      for (const auto& r : *required) {
        if (!o->hasProperty(r.toString())) {
          return path + ": missing " + r.toString();
        }
      }
    }
    return {};
  }
  if (type == "array") {
    auto* a = value.getArray();
    if (a == nullptr) {
      return path + ": not an array";
    }
    for (int i = 0; i < a->size(); ++i) {
      const auto problem = validate(a->getReference(i), schema["items"], path + "[" + String(i) + "]");
      if (problem.isNotEmpty()) {
        return problem;
      }
    }
    return {};
  }
  bool ok = false;
  if (type == "string") {
    ok = value.isString();
  } else if (type == "integer") {
    ok = value.isInt() || value.isInt64();
  } else if (type == "number") {
    ok = value.isInt() || value.isInt64() || value.isDouble();
  } else if (type == "boolean") {
    ok = value.isBool();
  } else if (type == "null") {
    ok = value.isVoid();
  }
  if (!ok) {
    return path + ": not " + type + " (" + JSON::toString(value, true) + ")";
  }
  if (auto* values = schema["enum"].getArray()) {
    if (!values->contains(value)) {
      return path + ": not one of the enum (" + JSON::toString(value, true) + ")";
    }
  }
  return {};
}

void checkCommitted(UnitTest& test, const String& fileName, const var& schema, const File& dir = schemaDir()) {
  const auto text = JSON::toString(schema).replace("\r\n", "\n") + "\n";  // Windows では CRLF で出る
  const auto file = dir.getChildFile(fileName);
  if (SystemStats::getEnvironmentVariable("SANA_UPDATE_SCHEMA", {}) == "1") {
    dir.createDirectory();
    test.expect(file.replaceWithText(text, false, false, "\n"));
    return;
  }
  test.expect(file.existsAsFile(), "missing " + file.getFullPathName() + " (run with SANA_UPDATE_SCHEMA=1)");
  test.expect(file.loadFileAsString().replace("\r\n", "\n") == text,
              fileName + " is out of date (run the tests with SANA_UPDATE_SCHEMA=1 and commit it)");
}

// 同じ JSON か。数は相対 1e-5 までの違いを許す（float の値を double の桁で書くので、
// 最後の桁が OS の数学ライブラリで変わる。macOS と Windows で 16.666666030883789 が揃わない）
bool sameJson(const var& a, const var& b) {
  const auto isNumber = [](const var& v) { return v.isInt() || v.isInt64() || v.isDouble(); };
  if (isNumber(a) && isNumber(b)) {
    const double x = a, y = b;
    return std::abs(x - y) <= 1.0e-5 * jmax(1.0, std::abs(x), std::abs(y));
  }
  if (a.isArray() || b.isArray()) {
    const auto* left = a.getArray();
    const auto* right = b.getArray();
    if (left == nullptr || right == nullptr || left->size() != right->size()) {
      return false;
    }
    for (int i = 0; i < left->size(); ++i) {
      if (!sameJson(left->getReference(i), right->getReference(i))) {
        return false;
      }
    }
    return true;
  }
  if (a.isObject() || b.isObject()) {
    const auto* left = a.getDynamicObject();
    const auto* right = b.getDynamicObject();
    if (left == nullptr || right == nullptr || left->getProperties().size() != right->getProperties().size()) {
      return false;
    }
    for (const auto& property : left->getProperties()) {
      if (!right->hasProperty(property.name) || !sameJson(property.value, right->getProperty(property.name))) {
        return false;
      }
    }
    return true;
  }
  return a.isVoid() == b.isVoid() && a.isBool() == b.isBool() && a.toString() == b.toString();
}

// checkCommitted と同じだが、数の最後の桁の違いは見ない（音色の値を書いたファイル用）
void checkCommittedValues(UnitTest& test, const String& fileName, const var& json, const File& dir) {
  const auto file = dir.getChildFile(fileName);
  if (SystemStats::getEnvironmentVariable("SANA_UPDATE_SCHEMA", {}) == "1") {
    checkCommitted(test, fileName, json, dir);
    return;
  }
  test.expect(file.existsAsFile(), "missing " + file.getFullPathName() + " (run with SANA_UPDATE_SCHEMA=1)");
  test.expect(sameJson(JSON::parse(file), json),
              fileName + " is out of date (run the tests with SANA_UPDATE_SCHEMA=1 and commit it)");
}
}  // namespace

class AiPatchTests : public UnitTest {
 public:
  AiPatchTests() : UnitTest("AI patch", "Parameters") {}

  void runTest() override {
    beginTest("A shape expands to the same steps as the step editor's template");
    {
      PluginProcessor p;
      const auto result = p.decodePreset(
          parse(R"({"oscillators": [{"layer": 1, "rows": [
                     {"row": "volume", "shape": "decay", "length": 12, "strength": 0.8, "stepMs": 25},
                     {"row": "cutoff", "shape": "wah", "loop": [0, 3], "smooth": true}]}]})"),
          aiOptions());
      expect(result.rejected.isEmpty(), result.rejected.joinIntoString("; "));
      StepTable::Row expected;
      expected.length.ms = 25.0f;
      StepEdit::applyShape(expected, RowKind::Volume, StepEdit::Shape::Decay, 12, 0.8f);
      expected.sanitize(RowKind::Volume);
      const auto& volume = result.patch.layers[0].table.row(RowKind::Volume);
      expect(volume.steps == expected.steps);
      expectEquals(volume.length.ms, 25.0f);

      const auto& cutoff = result.patch.layers[0].table.row(RowKind::Cutoff);
      expectEquals((int)cutoff.steps.size(), StepEdit::DEFAULT_LENGTH);
      expectEquals(cutoff.loopStart, 0);  // 書いた印が形の印より優先
      expectEquals(cutoff.loopEnd, 3);
      expect(cutoff.interpolation == StepTable::Interpolation::Linear);
    }

    beginTest("Bad shapes are reported; steps win over a shape");
    {
      PluginProcessor p;
      const auto before = p.getPatch().snapshot();
      const auto result = p.decodePreset(
          parse(R"({"oscillators": [{"layer": 1, "rows": [
                     {"row": "wave", "shape": "decay"},
                     {"row": "volume", "shape": "zigzag"},
                     {"row": "arpeggio", "steps": [0, 7], "shape": "arp_major"},
                     {"row": "pitch", "shape": "pitch_up", "length": 99, "strength": "big"}]}]})"),
          aiOptions());
      const auto rejected = result.rejected.joinIntoString("\n");
      expect(rejected.contains("(wave).shape"), rejected);
      expect(rejected.contains("(volume).shape"), rejected);
      expect(rejected.contains("both steps and shape"), rejected);
      expect(rejected.contains("(pitch).length"), rejected);
      expect(rejected.contains("(pitch).strength"), rejected);
      const auto& table = result.patch.layers[0].table;
      expect(table.row(RowKind::Wave).steps == before.layers[0].table.row(RowKind::Wave).steps);
      expect(table.row(RowKind::Volume).steps == before.layers[0].table.row(RowKind::Volume).steps);
      expect(table.row(RowKind::Arpeggio).steps == std::vector<int>{0, 7});
      expectEquals((int)table.row(RowKind::Pitch).steps.size(), PresetFormat::AI_STEP_MAX);
    }

    beginTest("Sections outside the scope never reach the sound");
    {
      PluginProcessor p;
      const auto before = p.getPatch().snapshot();
      const auto json = parse(R"({"oscillators": [{"layer": 1, "rows": [{"row": "volume", "steps": [3]}]},
                                                  {"layer": 2, "rows": [{"row": "volume", "steps": [4]}]}],
                                  "effects": {"chorus": {"mix": 55}},
                                  "layers": {"master": {"volume": -25}}})");
      const auto effectsOnly = p.decodePreset(json, aiOptions(PresetFormat::SCOPE_EFFECTS));
      p.applyDecoded(effectsOnly, "AI");
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 55.0f, 1e-3f);
      expectWithinAbsoluteError(getParam(p, "VOLUME"), defaultOf(p, "VOLUME"), 1e-3f);
      expect(Patch::toValueTree(p.getPatch().snapshot()).isEquivalentTo(Patch::toValueTree(before)));
      const auto rejected = effectsOnly.rejected.joinIntoString("\n");
      expect(rejected.contains("layer 1 is outside the scope") && rejected.contains("layer 2 is outside the scope"),
             rejected);
      expect(rejected.contains("layers: outside the scope"), rejected);

      const auto layer2 = p.decodePreset(json, aiOptions(PresetFormat::SCOPE_LAYER2 | PresetFormat::SCOPE_LAYERS));
      expect(layer2.patch.layers[0].table.row(RowKind::Volume).steps == before.layers[0].table.row(RowKind::Volume).steps);
      expect(layer2.patch.layers[1].table.row(RowKind::Volume).steps == std::vector<int>{4});
      expect(layer2.rejected.joinIntoString("\n").contains("effects: outside the scope"));
    }

    beginTest("AI limits: name, explanation, steps and the volume rise");
    {
      PluginProcessor p;
      setParam(p, "VOLUME", -20.0f);
      String steps;
      for (int i = 0; i < 40; ++i) {
        steps << (i > 0 ? "," : "") << "9";
      }
      const auto result = p.decodePreset(
          parse("{\"name\": \"" + String::repeatedString("n", 40) + "\", \"explanation\": \"" +
                String::repeatedString("e", 200) + "\", \"layers\": {\"master\": {\"volume\": 8}}," +
                "\"oscillators\": [{\"layer\": 1, \"rows\": [{\"row\": \"volume\", \"steps\": [" + steps + "]}]}]}"),
          aiOptions());
      expectEquals(result.name.length(), PresetFormat::AI_NAME_MAX);
      expectEquals(result.explanation.length(), PresetFormat::AI_EXPLANATION_MAX);
      expectEquals((int)result.patch.layers[0].table.row(RowKind::Volume).steps.size(), PresetFormat::AI_STEP_MAX);
      p.applyDecoded(result, "AI");
      expectWithinAbsoluteError(getParam(p, "VOLUME"), -20.0f + PresetFormat::AI_VOLUME_RISE_MAX_DB, 0.01f);
      expect(result.rejected.joinIntoString("\n").contains("rise limited"));

      // 下げるのは自由。AI でなければ上限なし
      p.applyDecoded(p.decodePreset(parse(R"({"layers": {"master": {"volume": -30}}})"), aiOptions()), "AI");
      expectWithinAbsoluteError(getParam(p, "VOLUME"), -30.0f, 0.01f);
      p.applyPreset(parse(R"({"layers": {"master": {"volume": 8}}})"), false, "Load");
      expectWithinAbsoluteError(getParam(p, "VOLUME"), 8.0f, 0.01f);
    }

    beginTest("Proposals: up to three, or a single diff");
    {
      String problem;
      auto list = PresetFormat::proposals(parse(R"({"proposals": [{"name": "a"}, {"name": "b"}, 5, {"name": "c"}, {"name": "d"}]})"),
                                          problem);
      expectEquals(list.size(), 3);
      expect(problem.isEmpty());
      expectEquals(list[2]["name"].toString(), String("c"));
      list = PresetFormat::proposals(parse(R"({"name": "one", "effects": {}})"), problem);
      expectEquals(list.size(), 1);
      list = PresetFormat::proposals(parse(R"({"proposals": "x"})"), problem);
      expect(list.isEmpty() && problem.isNotEmpty());
      list = PresetFormat::proposals(parse(R"({"proposals": []})"), problem);
      expect(list.isEmpty() && problem.isNotEmpty());
      list = PresetFormat::proposals(parse("[1]"), problem);
      expect(list.isEmpty() && problem.isNotEmpty());
    }

    beginTest("Applying an AI diff and undoing it restores the whole state");
    {
      PluginProcessor p;
      p.loadFactoryPreset(4);
      const auto before = stateOf(p);
      const auto result = p.decodePreset(
          parse(R"({"name": "x", "explanation": "y",
                    "oscillators": [{"layer": 2, "palette": ["Saw", null, {"custom": [1, 2, 3]}],
                                     "knobs": {"resonance": 70, "filterType": "HighPass"},
                                     "rows": [{"row": "arpeggio", "shape": "arp_minor"}]}],
                    "effects": {"reverb": {"mix": 30, "size": 70}, "circuit": {"model": "GameBoy"}},
                    "layers": {"L2": {"enable": true, "pan": 40}, "voicing": {"mode": "MONO"}}})"),
          aiOptions());
      expect(result.rejected.isEmpty(), result.rejected.joinIntoString("; "));
      p.applyDecoded(result, "AI");
      expect(stateOf(p) != before);
      expect(p.getPatch().undo());
      expect(stateOf(p) == before);
    }

    beginTest("Every factory preset fits the preset schema");
    {
      PluginProcessor p;
      const auto schema = PresetFormat::presetSchema(lookupOf(p));
      for (int i = 0; i < FactoryPresets::count(); ++i) {
        p.loadFactoryPreset(i);
        // 文字列を経由して、ファイルから読んだときと同じ型にする
        const auto json = parse(JSON::toString(p.presetJson(FactoryPresets::getName(i))));
        const auto problem = validate(json, schema, FactoryPresets::getName(i));
        expect(problem.isEmpty(), problem);
      }
      expect(validate(parse(R"({"effects": {"chorus": {"mix": 1, "wobble": 2}}})"), schema, "x").contains("wobble"));
      expect(validate(parse(R"({"layers": {"voicing": {"mode": "STRUM"}}})"), schema, "x").contains("enum"));
    }

    beginTest("The response schema wraps the preset schema and an AI-shaped answer fits it");
    {
      PluginProcessor p;
      const auto schema = PresetFormat::responseSchema(lookupOf(p));
      const auto answer = parse(R"({"proposals": [
          {"name": "Bright", "explanation": "a",
           "oscillators": [{"layer": 1, "palette": ["Square25", null],
                            "rows": [{"row": "volume", "shape": "adsr", "length": 16, "strength": 1},
                                     {"row": "wave", "steps": ["A", "B"]}]}]},
          {"name": "Soft", "explanation": "b", "effects": {"reverb": {"mix": 20}}},
          {"name": "Odd", "explanation": "c", "layers": {"L2": {"enable": true}}}]})");
      expect(validate(answer, schema, "response").isEmpty(), validate(answer, schema, "response"));
      expect(validate(parse(R"({"proposals": [{"name": "no explanation"}]})"), schema, "r").contains("missing"));
      expect(validate(parse(R"({"proposals": [{"name": "a", "explanation": "b", "format": "x"}]})"), schema, "r")
                 .contains("format"));
    }

    beginTest("The committed schema files are up to date");
    {
      PluginProcessor p;
      checkCommitted(*this, "preset.schema.json", PresetFormat::presetSchema(lookupOf(p)));
      checkCommitted(*this, "response.schema.json", PresetFormat::responseSchema(lookupOf(p)));
    }

    beginTest("The AI eval base sounds are up to date");
    {
      // 評価（Tests/ai_eval、server/eval）で「今の音色」として送るファクトリープリセット
      expect(sameJson(parse(R"({"a": [16.666666030883789, true, "x"], "b": {"c": 2}})"),
                      parse(R"({"b": {"c": 2.0000000001}, "a": [16.66666603088379, true, "x"]})")));
      expect(!sameJson(parse(R"({"a": 16.6})"), parse(R"({"a": 16.7})")));
      expect(!sameJson(parse(R"({"a": [1, 2]})"), parse(R"({"a": [1]})")));
      expect(!sameJson(parse(R"({"a": 1})"), parse(R"({"a": 1, "b": 2})")));
      expect(!sameJson(parse(R"({"a": "1"})"), parse(R"({"a": true})")));

      PluginProcessor p;
      const auto dir = File(SANA_TESTS_DIR).getChildFile("ai_eval").getChildFile("bases");
      for (const auto& [slug, program] : std::initializer_list<std::pair<const char*, const char*>>{
               {"init", "Initial Program"}, {"twin_lead", "Twin Lead"}, {"gb_bass", "GB Bass"}, {"c64_pad", "C64 Pad"}}) {
        int index = -1;
        for (int i = 0; i < p.getNumPrograms(); ++i) {
          if (p.getProgramName(i) == program) {
            index = i;
          }
        }
        expect(index >= 0, program);
        p.setCurrentProgram(index);
        const auto json = p.presetJson(program);
        expect(validate(json, PresetFormat::presetSchema(lookupOf(p)), "preset").isEmpty());
        checkCommittedValues(*this, String(slug) + ".json", json, dir);
      }
    }
  }
};

static AiPatchTests aiPatchTests;
