#include "PresetFormat.h"

#include "FactoryPresets.h"
#include "StepEdit.h"

#include <algorithm>

namespace PresetFormat {

namespace {
const char* const ROW_KEYS[StepTable::ROW_COUNT] = {"volume", "arpeggio", "pitch", "wave", "cutoff"};
const char* const ARPEGGIO_MODES[] = {"relative", "fixed"};
const char* const PITCH_MODES[] = {"absolute", "accumulate"};
const juce::String LAYER2_PREFIX = "L2_";

// 短く書けるときは小数 4 桁に丸める（読み戻して float が変わるなら丸めない）
double rounded(float v) {
  const double r = std::round((double)v * 10000.0) / 10000.0;
  return juce::exactlyEqual((float)r, v) ? r : (double)v;
}

bool isNumber(const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble(); }

juce::var findProperty(const juce::var& object, const juce::String& key) {
  if (auto* o = object.getDynamicObject()) {
    return o->getProperty(key);
  }
  return {};
}

bool hasProperty(const juce::var& object, const juce::String& key) {
  auto* o = object.getDynamicObject();
  return o != nullptr && o->hasProperty(key);
}

// ---- 書き出し ----

juce::var encodeRow(StepTable::RowKind kind, const StepTable::Row& row) {
  auto* o = new juce::DynamicObject();
  juce::var result(o);
  o->setProperty("row", ROW_KEYS[(int)kind]);
  juce::Array<juce::var> steps;
  for (auto v : row.steps) {
    if (kind == StepTable::RowKind::Wave) {
      steps.add(juce::String::charToString((juce::juce_wchar)('A' + juce::jlimit(0, 3, v))));
    } else {
      steps.add(v);
    }
  }
  o->setProperty("steps", steps);
  if (row.hasLoop()) {
    o->setProperty("loop", juce::Array<juce::var>{row.loopStart, row.loopEnd});
  }
  if (row.releasePoint >= 0) {
    o->setProperty("release", row.releasePoint);
  }
  if (row.length.tempoSync) {
    o->setProperty("tempoSync", true);
    o->setProperty("division", row.length.division);
  } else {
    o->setProperty("stepMs", rounded(row.length.ms));
  }
  if (row.interpolation == StepTable::Interpolation::Linear) {
    o->setProperty("smooth", true);
  }
  if (kind == StepTable::RowKind::Arpeggio) {
    o->setProperty("mode", ARPEGGIO_MODES[juce::jlimit(0, 1, row.mode)]);
  } else if (kind == StepTable::RowKind::Pitch) {
    o->setProperty("mode", PITCH_MODES[juce::jlimit(0, 1, row.mode)]);
  }
  return result;
}

juce::var encodeSlot(const Wave::Slot& slot) {
  if (slot.shape != Wave::Shape::Custom) {
    return Wave::shapeName(slot.shape);
  }
  juce::Array<juce::var> samples;
  for (auto v : slot.custom) {
    samples.add(v);
  }
  auto* o = new juce::DynamicObject();
  o->setProperty("custom", samples);
  return juce::var(o);
}

juce::DynamicObject* childObject(juce::DynamicObject& parent, const juce::String& key) {
  if (auto* existing = parent.getProperty(key).getDynamicObject()) {
    return existing;
  }
  auto* o = new juce::DynamicObject();
  parent.setProperty(key, juce::var(o));
  return o;
}

// ---- 読み込み ----

struct Decoder {
  const Lookup& lookup;
  const Options& options;
  Result& result;

  void reject(const juce::String& where, const juce::String& why) { result.rejected.add(where + ": " + why); }

  void setKnob(const Key& key, int layer, const juce::var& value, const juce::String& where) {
    auto* param = lookup(paramIdFor(key, layer));
    jassert(param != nullptr);  // 対応表の ID はテストで確認している
    if (param == nullptr) {
      return;
    }
    float normalised = 0.0f;
    if (!normalisedFromVar(*param, value, normalised)) {
      reject(where, "invalid value " + juce::JSON::toString(value, true));
      return;
    }
    for (auto& [p, v] : result.params) {
      if (p == param) {
        v = normalised;
        return;
      }
    }
    result.params.emplace_back(param, normalised);
  }

  // section の中のキーを対応表で引いて設定する。未知のキーは無視する
  void readSection(const juce::var& object, const juce::String& section, int layer, const juce::String& where) {
    auto* o = object.getDynamicObject();
    if (o == nullptr) {
      if (!object.isVoid()) {
        reject(where, "not an object");
      }
      return;
    }
    for (const auto& key : keys()) {
      if (section == key.section && o->hasProperty(key.key)) {
        setKnob(key, layer, o->getProperty(key.key), where + "." + key.key);
      }
    }
  }

  bool readInt(const juce::var& v, int& out) {
    if (!isNumber(v)) {
      return false;
    }
    const double d = (double)v;
    out = (int)juce::jlimit(-1.0e6, 1.0e6, std::round(d));
    return true;
  }

  void readRow(const juce::var& rowVar, StepTable::Table& table, const juce::String& where) {
    const auto name = findProperty(rowVar, "row").toString().toLowerCase();
    int kindIndex = -1;
    for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
      if (name == ROW_KEYS[i]) {
        kindIndex = i;
      }
    }
    if (kindIndex < 0) {
      reject(where, "unknown row " + juce::JSON::toString(findProperty(rowVar, "row"), true));
      return;
    }
    const auto kind = (StepTable::RowKind)kindIndex;
    const juce::String at = where + "(" + ROW_KEYS[kindIndex] + ")";
    const int stepMax = options.ai ? AI_STEP_MAX : StepTable::STEP_MAX;
    StepTable::Row row;

    const auto steps = findProperty(rowVar, "steps");
    if (!steps.isVoid() && !steps.isArray()) {
      reject(at + ".steps", "not an array");
      return;
    }
    bool useShape = false;
    StepEdit::Shape shape{};
    int shapeLength = StepEdit::DEFAULT_LENGTH;
    float strength = 1.0f;
    if (hasProperty(rowVar, "shape")) {
      const auto shapeVar = findProperty(rowVar, "shape");
      const auto shapes = StepEdit::shapesFor(kind);
      if (!steps.isVoid()) {
        reject(at + ".shape", "both steps and shape (used steps)");
      } else if (!StepEdit::shapeFromKey(shapeVar.toString(), shape) ||
                 std::find(shapes.begin(), shapes.end(), shape) == shapes.end()) {
        reject(at + ".shape", "unknown shape for this row " + juce::JSON::toString(shapeVar, true));
        return;
      } else {
        useShape = true;
        if (hasProperty(rowVar, "length") && !readInt(findProperty(rowVar, "length"), shapeLength)) {
          reject(at + ".length", "not a number");
          shapeLength = StepEdit::DEFAULT_LENGTH;
        }
        if (shapeLength > stepMax) {
          reject(at + ".length", "more than " + juce::String(stepMax) + " steps (cut)");
        }
        shapeLength = juce::jlimit(1, stepMax, shapeLength);
        if (hasProperty(rowVar, "strength")) {
          const auto s = findProperty(rowVar, "strength");
          if (isNumber(s)) {
            strength = juce::jlimit(0.0f, 1.0f, (float)(double)s);
          } else {
            reject(at + ".strength", "not a number");
          }
        }
      }
    }
    if (auto* array = steps.getArray()) {
      if (array->size() > stepMax) {
        reject(at + ".steps", "more than " + juce::String(stepMax) + " steps (cut)");
      }
      for (int i = 0; i < juce::jmin(array->size(), stepMax); ++i) {
        const auto& s = array->getReference(i);
        int value = 0;
        if (kind == StepTable::RowKind::Wave && s.isString() && s.toString().length() == 1) {
          value = (int)(s.toString().toUpperCase()[0] - 'A');
          if (value < 0 || value > 3) {
            reject(at + ".steps", "wave step must be A to D");
            return;
          }
        } else if (!readInt(s, value)) {
          reject(at + ".steps", "invalid step " + juce::JSON::toString(s, true));
          return;
        }
        row.steps.push_back(value);
      }
    }

    const auto loop = findProperty(rowVar, "loop");
    if (auto* l = loop.getArray()) {
      if (l->size() != 2 || !readInt(l->getReference(0), row.loopStart) || !readInt(l->getReference(1), row.loopEnd)) {
        reject(at + ".loop", "must be [start, end]");
        row.loopStart = row.loopEnd = -1;
      }
    } else if (!loop.isVoid()) {
      reject(at + ".loop", "must be [start, end]");
    }
    if (hasProperty(rowVar, "release") && !readInt(findProperty(rowVar, "release"), row.releasePoint)) {
      reject(at + ".release", "not a number");
      row.releasePoint = -1;
    }
    if (hasProperty(rowVar, "stepMs")) {
      const auto ms = findProperty(rowVar, "stepMs");
      if (isNumber(ms)) {
        row.length.ms = (float)(double)ms;
      } else {
        reject(at + ".stepMs", "not a number");
      }
    }
    if (hasProperty(rowVar, "tempoSync")) {
      const auto sync = findProperty(rowVar, "tempoSync");
      if (sync.isBool()) {
        row.length.tempoSync = (bool)sync;
      } else {
        reject(at + ".tempoSync", "not true / false");
      }
    }
    if (hasProperty(rowVar, "division") && !readInt(findProperty(rowVar, "division"), row.length.division)) {
      reject(at + ".division", "not a number");
      row.length.division = StepTable::StepLength().division;
    }
    if (hasProperty(rowVar, "smooth")) {
      const auto smooth = findProperty(rowVar, "smooth");
      if (smooth.isBool()) {
        row.interpolation = (bool)smooth ? StepTable::Interpolation::Linear : StepTable::Interpolation::None;
      } else {
        reject(at + ".smooth", "not true / false");
      }
    }
    if (hasProperty(rowVar, "mode")) {
      const auto mode = findProperty(rowVar, "mode").toString().toLowerCase();
      const char* const* names = kind == StepTable::RowKind::Arpeggio ? ARPEGGIO_MODES
                                 : kind == StepTable::RowKind::Pitch  ? PITCH_MODES
                                                                      : nullptr;
      if (names != nullptr && (mode == names[0] || mode == names[1])) {
        row.mode = mode == names[1] ? 1 : 0;
      } else if (names != nullptr) {
        reject(at + ".mode", "unknown mode \"" + mode + "\"");
      }
    }
    if (useShape) {
      // 形で行を作り、書いてある印・補間・モードはそのあと当てる
      const auto written = row;
      StepEdit::applyShape(row, kind, shape, shapeLength, strength);
      if (hasProperty(rowVar, "loop")) {
        row.loopStart = written.loopStart;
        row.loopEnd = written.loopEnd;
      }
      if (hasProperty(rowVar, "release")) {
        row.releasePoint = written.releasePoint;
      }
      if (hasProperty(rowVar, "smooth")) {
        row.interpolation = written.interpolation;
      }
      if (hasProperty(rowVar, "mode")) {
        row.mode = written.mode;
      }
    }
    row.sanitize(kind);
    table.row(kind) = std::move(row);
  }

  void readPalette(const juce::var& paletteVar, Wave::Palette& palette, const juce::String& where) {
    auto* array = paletteVar.getArray();
    if (array == nullptr) {
      reject(where, "not an array");
      return;
    }
    if (array->size() > Wave::PALETTE_SIZE) {
      reject(where, "more than " + juce::String(Wave::PALETTE_SIZE) + " slots (cut)");
    }
    for (int i = 0; i < juce::jmin(array->size(), Wave::PALETTE_SIZE); ++i) {
      const auto& entry = array->getReference(i);
      const auto at = where + "[" + juce::String(i) + "]";
      Wave::Shape shape{};
      if (entry.isVoid()) {
        continue;  // 今のまま
      }
      if (entry.isString() && Wave::shapeFromName(entry.toString(), shape) && shape != Wave::Shape::Custom) {
        palette.slots[(size_t)i] = Wave::Slot::builtin(shape);
        continue;
      }
      if (auto* samples = findProperty(entry, "custom").getArray()) {
        Wave::CustomSamples custom{};
        bool valid = true;
        for (int s = 0; s < juce::jmin(samples->size(), Wave::CUSTOM_LENGTH); ++s) {
          valid = valid && readInt(samples->getReference(s), custom[(size_t)s]);
          custom[(size_t)s] = juce::jlimit(0, Wave::CUSTOM_MAX, custom[(size_t)s]);
        }
        if (valid) {
          palette.slots[(size_t)i] = Wave::Slot::customOf(custom);
          continue;
        }
      }
      reject(at, "unknown wave " + juce::JSON::toString(entry, true));
    }
  }

  void readOscillator(const juce::var& osc, Patch::Data& patch, const juce::String& where) {
    int layerNumber = 0;
    if (!readInt(findProperty(osc, "layer"), layerNumber) || layerNumber < 1 || layerNumber > Patch::LAYER_COUNT) {
      reject(where + ".layer", "must be 1 or 2");
      return;
    }
    const int layer = layerNumber - 1;
    if ((options.scope & (layer == 0 ? SCOPE_LAYER1 : SCOPE_LAYER2)) == 0) {
      reject(where, "layer " + juce::String(layerNumber) + " is outside the scope (ignored)");
      return;
    }
    auto& target = patch.layers[(size_t)layer];
    if (hasProperty(osc, "dcBlock")) {
      const auto dc = findProperty(osc, "dcBlock");
      if (dc.isBool()) {
        target.dcBlock = (bool)dc;
      } else {
        reject(where + ".dcBlock", "not true / false");
      }
    }
    if (hasProperty(osc, "palette")) {
      readPalette(findProperty(osc, "palette"), target.palette, where + ".palette");
    }
    readSection(findProperty(osc, "knobs"), "osc", layer, where + ".knobs");
    const auto rows = findProperty(osc, "rows");
    if (auto* array = rows.getArray()) {
      for (int i = 0; i < array->size(); ++i) {
        readRow(array->getReference(i), target.table, where + ".rows[" + juce::String(i) + "]");
      }
    } else if (!rows.isVoid()) {
      reject(where + ".rows", "not an array");
    }
  }
};
}  // namespace

const std::vector<Key>& keys() {
  static const std::vector<Key> table = {
      {"osc", "filterType", "LAYER_FILTER_TYPE"},
      {"osc", "resonance", "LAYER_RESONANCE"},
      {"osc", "cutoffKeytrack", "LAYER_CUTOFF_KEYTRACK"},
      {"osc", "cutoffDepth", "LAYER_CUTOFF_DEPTH"},
      {"osc", "arpeggioDepth", "LAYER_ARPEGGIO_DEPTH"},
      {"osc", "pitchDepth", "LAYER_PITCH_DEPTH"},
      {"osc", "velocitySense", "LAYER_VELOCITY_SENSE"},
      {"osc", "releaseTime", "LAYER_RELEASE"},
      {"osc", "vibratoOn", "VIBRATO_ENABLE"},
      {"osc", "vibratoDelay", "VIBRATO_ATTACK-DELEY-SWITCH"},
      {"osc", "vibratoDepth", "VIBRATO_DEPTH"},
      {"osc", "vibratoSpeed", "VIBRATO_SPEED"},
      {"osc", "vibratoAttack", "VIBRATO_ATTACKTIME"},
      {"mixer", "enable", "LAYER_ENABLE"},
      {"mixer", "level", "LAYER_LEVEL"},
      {"mixer", "detuneSemi", "LAYER_DETUNE_SEMI"},
      {"mixer", "detuneCent", "LAYER_DETUNE_CENT"},
      {"mixer", "pan", "LAYER_PAN"},
      {"effects.circuit", "model", "CIRCUIT_TYPE"},
      {"effects.circuit", "lowCut", "CIRCUIT_LOWCUT"},
      {"effects.circuit", "hiCut", "CIRCUIT_HICUT"},
      {"effects.circuit", "drive", "CIRCUIT_DRIVE"},
      {"effects.circuit", "bits", "CIRCUIT_BITS"},
      {"effects.circuit", "rate", "CIRCUIT_RATE"},
      {"effects.circuit", "mix", "CIRCUIT_MIX"},
      {"effects.chorus", "rate", "CHORUS_RATE"},
      {"effects.chorus", "depth", "CHORUS_DEPTH"},
      {"effects.chorus", "detune", "CHORUS_DETUNE"},
      {"effects.chorus", "width", "CHORUS_WIDTH"},
      {"effects.chorus", "mix", "CHORUS_MIX"},
      {"effects.echo", "on", "ECHO_ENABLE"},
      {"effects.echo", "time", "ECHO_DURATION"},
      {"effects.echo", "repeat", "ECHO_REPEAT"},
      {"effects.echo", "volume", "ECHO_VOLUMEOFFSET"},
      {"effects.echo", "pingPong", "ECHO_PINGPONG"},
      {"effects.reverb", "size", "REVERB_SIZE"},
      {"effects.reverb", "damping", "REVERB_DAMPING"},
      {"effects.reverb", "mix", "REVERB_MIX"},
      {"effects.filter", "hiCutOn", "HICUT_ENABLE"},
      {"effects.filter", "hiCut", "FILTER_HICUT-FREQ"},
      {"effects.filter", "lowCutOn", "LOWCUT_ENABLE"},
      {"effects.filter", "lowCut", "FILTER_LOWCUT-FREQ"},
      {"layers.voicing", "mode", "VOICING_TYPE"},
      {"layers.voicing", "portamento", "STEP_TIME"},
      {"layers.voicing", "stepSpeed", "STEP_SPEED"},
      {"layers.master", "volume", "VOLUME"},
      {"layers.master", "pitchStandard", "PITCH_STANDARD"},
      {"layers.master", "pitchBendRange", "PITCH_BEND_RANGE"},
  };
  return table;
}

juce::String paramIdFor(const Key& key, int layer) {
  const juce::String section(key.section);
  const bool perLayer = section == "osc" || section == "mixer";
  return (perLayer && layer == 1 ? LAYER2_PREFIX : juce::String()) + key.paramId;
}

juce::var encode(const juce::String& name, const Patch::Data& patch, const Lookup& lookup) {
  auto* root = new juce::DynamicObject();
  juce::var result(root);
  root->setProperty("format", FORMAT_NAME);
  root->setProperty("version", FORMAT_VERSION);
  root->setProperty("name", name.substring(0, PRESET_NAME_MAX));

  const auto valueOf = [&](const Key& key, int layer) -> juce::var {
    auto* param = lookup(paramIdFor(key, layer));
    jassert(param != nullptr);
    return param != nullptr ? varFromParameter(*param) : juce::var();
  };

  juce::Array<juce::var> oscillators;
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    const auto& source = patch.layers[(size_t)layer];
    auto* osc = new juce::DynamicObject();
    osc->setProperty("layer", layer + 1);
    osc->setProperty("dcBlock", source.dcBlock);
    juce::Array<juce::var> palette;
    for (const auto& slot : source.palette.slots) {
      palette.add(encodeSlot(slot));
    }
    osc->setProperty("palette", palette);
    auto* knobs = new juce::DynamicObject();
    for (const auto& key : keys()) {
      if (juce::String(key.section) == "osc") {
        knobs->setProperty(key.key, valueOf(key, layer));
      }
    }
    osc->setProperty("knobs", juce::var(knobs));
    juce::Array<juce::var> rows;
    for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
      rows.add(encodeRow((StepTable::RowKind)i, source.table.rows[(size_t)i]));
    }
    osc->setProperty("rows", rows);
    oscillators.add(juce::var(osc));
  }
  root->setProperty("oscillators", oscillators);

  auto* effects = new juce::DynamicObject();
  root->setProperty("effects", juce::var(effects));
  auto* layers = new juce::DynamicObject();
  root->setProperty("layers", juce::var(layers));
  for (const auto& key : keys()) {
    const juce::String section(key.section);
    if (section == "mixer") {
      for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
        childObject(*layers, "L" + juce::String(layer + 1))->setProperty(key.key, valueOf(key, layer));
      }
    } else if (section.startsWith("effects.")) {
      childObject(*effects, section.fromFirstOccurrenceOf(".", false, false))->setProperty(key.key, valueOf(key, 0));
    } else if (section.startsWith("layers.")) {
      childObject(*layers, section.fromFirstOccurrenceOf(".", false, false))->setProperty(key.key, valueOf(key, 0));
    }
  }
  return result;
}

Result decode(const juce::var& json, const Patch::Data& base, const Options& options, const Lookup& lookup) {
  const bool full = options.full;
  Result result;
  result.patch = full ? Patch::Data() : base;
  if (json.getDynamicObject() == nullptr) {
    result.rejected.add("not a JSON object");
    return result;
  }
  result.ok = true;
  Decoder decoder{lookup, options, result};

  if (full) {
    // 書いていない項目は既定値に戻す（あとで読んだ値で上書きする）
    for (const auto& key : keys()) {
      const bool perLayer = juce::String(key.section) == "osc" || juce::String(key.section) == "mixer";
      for (int layer = 0; layer < (perLayer ? Patch::LAYER_COUNT : 1); ++layer) {
        if (auto* param = lookup(paramIdFor(key, layer))) {
          result.params.emplace_back(param, param->getDefaultValue());
        }
      }
    }
  }

  const auto version = findProperty(json, "version");
  if (isNumber(version) && (int)version > FORMAT_VERSION) {
    result.rejected.add("version " + version.toString() + " is newer than this plugin (read what is known)");
  }
  result.name = findProperty(json, "name").toString().substring(0, options.ai ? AI_NAME_MAX : PRESET_NAME_MAX).trim();
  result.explanation =
      findProperty(json, "explanation").toString().substring(0, options.ai ? AI_EXPLANATION_MAX : EXPLANATION_MAX).trim();

  const auto oscillators = findProperty(json, "oscillators");
  if (auto* array = oscillators.getArray()) {
    for (int i = 0; i < juce::jmin(array->size(), Patch::LAYER_COUNT); ++i) {
      decoder.readOscillator(array->getReference(i), result.patch, "oscillators[" + juce::String(i) + "]");
    }
    if (array->size() > Patch::LAYER_COUNT) {
      decoder.reject("oscillators", "more than " + juce::String(Patch::LAYER_COUNT) + " layers (cut)");
    }
  } else if (!oscillators.isVoid()) {
    decoder.reject("oscillators", "not an array");
  }

  const auto effects = findProperty(json, "effects");
  if (!effects.isVoid() && (options.scope & SCOPE_EFFECTS) == 0) {
    decoder.reject("effects", "outside the scope (ignored)");
  } else {
    for (const auto* section : {"circuit", "chorus", "echo", "reverb", "filter"}) {
      decoder.readSection(findProperty(effects, section), juce::String("effects.") + section, 0,
                          juce::String("effects.") + section);
    }
  }
  const auto layers = findProperty(json, "layers");
  if (!layers.isVoid() && (options.scope & SCOPE_LAYERS) == 0) {
    decoder.reject("layers", "outside the scope (ignored)");
  } else {
    for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
      const auto name = "L" + juce::String(layer + 1);
      decoder.readSection(findProperty(layers, name), "mixer", layer, "layers." + name);
    }
    decoder.readSection(findProperty(layers, "voicing"), "layers.voicing", 0, "layers.voicing");
    decoder.readSection(findProperty(layers, "master"), "layers.master", 0, "layers.master");
  }

  if (options.ai) {
    // 音量の上がり幅に上限（耳と機材を守る）
    if (auto* volume = lookup("VOLUME")) {
      for (auto& [param, value] : result.params) {
        if (param == volume) {
          const float now = volume->convertFrom0to1(volume->getValue());
          const float limit = now + AI_VOLUME_RISE_MAX_DB;
          if (volume->convertFrom0to1(value) > limit + 0.001f) {
            value = volume->convertTo0to1(limit);
            decoder.reject("layers.master.volume",
                           "rise limited to +" + juce::String(AI_VOLUME_RISE_MAX_DB, 0) + " dB");
          }
        }
      }
    }
  }

  for (auto& layer : result.patch.layers) {
    layer.table.sanitize();
    layer.palette.sanitize();
  }
  return result;
}

juce::Array<juce::var> proposals(const juce::var& json, juce::String& problem) {
  juce::Array<juce::var> list;
  problem = {};
  if (json.getDynamicObject() == nullptr) {
    problem = "not a JSON object";
    return list;
  }
  const auto array = findProperty(json, "proposals");
  if (array.isVoid()) {
    list.add(json);  // 1 案だけの差分
    return list;
  }
  if (!array.isArray()) {
    problem = "proposals: not an array";
    return list;
  }
  for (const auto& p : *array.getArray()) {
    if (p.getDynamicObject() != nullptr && list.size() < AI_PROPOSALS_MAX) {
      list.add(p);
    }
  }
  if (list.isEmpty()) {
    problem = "proposals: no proposal";
  }
  return list;
}

namespace {
juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties) {
  auto* o = new juce::DynamicObject();
  for (const auto& [key, value] : properties) {
    o->setProperty(key, value);
  }
  return juce::var(o);
}

juce::var stringArray(const juce::StringArray& strings) {
  juce::Array<juce::var> a;
  for (const auto& s : strings) {
    a.add(s);
  }
  return a;
}

// 書いた項目だけ持つ（required なし）、未知のキーは不可
juce::var closedObject(const juce::var& properties, const juce::String& description = {}) {
  auto o = object({{"type", "object"}, {"properties", properties}, {"additionalProperties", false}});
  if (description.isNotEmpty()) {
    o.getDynamicObject()->setProperty("description", description);
  }
  return o;
}

juce::String number(double v) { return juce::String(v, 4).trimCharactersAtEnd("0").trimCharactersAtEnd("."); }

juce::var knobSchema(const juce::RangedAudioParameter& param) {
  // レイヤー 1 と 2 で共有するので "Layer1-" は外す
  const auto name = param.getName(64);
  const auto label = (name.startsWith("Layer1-") ? name.substring(7) : name) + (param.getLabel().isNotEmpty() ? " (" + param.getLabel() + ")" : "");
  if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&param)) {
    return object({{"type", "string"}, {"enum", stringArray(choice->choices)}, {"description", label}});
  }
  if (dynamic_cast<const juce::AudioParameterBool*>(&param) != nullptr) {
    return object({{"type", "boolean"}, {"description", label}});
  }
  const auto& range = param.getNormalisableRange();
  const auto text = label + ", " + number(range.start) + " to " + number(range.end) + ", default " +
                    number(param.convertFrom0to1(param.getDefaultValue()));
  if (dynamic_cast<const juce::AudioParameterInt*>(&param) != nullptr) {
    return object({{"type", "integer"}, {"description", text}});
  }
  return object({{"type", "number"}, {"description", text}});
}

juce::var sectionSchema(const juce::String& section, const Lookup& lookup, const juce::String& description = {}) {
  auto* properties = new juce::DynamicObject();
  juce::var holder(properties);
  for (const auto& key : keys()) {
    if (section == key.section) {
      if (auto* param = lookup(paramIdFor(key, 0))) {
        properties->setProperty(key.key, knobSchema(*param));
      }
    }
  }
  return closedObject(holder, description);
}

juce::var rowSchema() {
  juce::StringArray rows, shapes;
  for (const auto* r : ROW_KEYS) {
    rows.add(r);
  }
  for (int i = 0; i < StepEdit::SHAPE_COUNT; ++i) {
    shapes.add(StepEdit::shapeKey((StepEdit::Shape)i));
  }
  juce::String ranges;
  for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
    const auto range = StepTable::rangeOf((StepTable::RowKind)i);
    ranges << (i > 0 ? ", " : "") << ROW_KEYS[i]
           << (i == (int)StepTable::RowKind::Wave ? juce::String(" \"A\" to \"D\"")
                                                   : " " + juce::String(range.min) + " to " + juce::String(range.max));
  }
  const auto integer = object({{"type", "integer"}});
  auto properties = object({
      {"row", object({{"type", "string"}, {"enum", stringArray(rows)}})},
      {"steps", object({{"type", "array"},
                        {"items", object({{"anyOf", juce::Array<juce::var>{
                                                        integer, object({{"type", "string"},
                                                                         {"enum", stringArray({"A", "B", "C", "D"})}})}}})},
                        {"description", "One value per step, at most " + juce::String(AI_STEP_MAX) + ". " + ranges}})},
      {"shape", object({{"type", "string"},
                        {"enum", stringArray(shapes)},
                        {"description", "Instead of steps: a template expanded by the plugin"}})},
      {"length", object({{"type", "integer"}, {"description", "Steps of the shape, 1 to " + juce::String(AI_STEP_MAX)}})},
      {"strength", object({{"type", "number"}, {"description", "Strength of the shape, 0 to 1"}})},
      {"loop", object({{"type", "array"}, {"items", integer}, {"description", "[start, end] step indexes"}})},
      {"release", object({{"type", "integer"}, {"description", "Step index jumped to at note-off, -1 for none"}})},
      {"stepMs", object({{"type", "number"}, {"description", "Step length in ms, 1 to 10000 (60 Hz frame = 16.67)"}})},
      {"tempoSync", object({{"type", "boolean"}})},
      {"division", object({{"type", "integer"}, {"description", "Note division when tempoSync, 1 to 64 (16 = 1/16)"}})},
      {"smooth", object({{"type", "boolean"}, {"description", "Interpolate between steps"}})},
      {"mode", object({{"type", "string"},
                       {"enum", stringArray({ARPEGGIO_MODES[0], ARPEGGIO_MODES[1], PITCH_MODES[0], PITCH_MODES[1]})},
                       {"description", "arpeggio: relative / fixed, pitch (cents): absolute / accumulate"}})},
  });
  auto row = closedObject(properties, "Replaces the whole row; unwritten fields go to their defaults");
  row.getDynamicObject()->setProperty("required", stringArray({"row"}));
  return row;
}

juce::var oscillatorSchema(const Lookup& lookup) {
  juce::StringArray shapes;
  for (int i = 0; i < Wave::SHAPE_COUNT; ++i) {
    if ((Wave::Shape)i != Wave::Shape::Custom) {
      shapes.add(Wave::shapeName((Wave::Shape)i));
    }
  }
  const auto slot = object(
      {{"anyOf",
        juce::Array<juce::var>{
            object({{"type", "string"}, {"enum", stringArray(shapes)}}),
            closedObject(object({{"custom", object({{"type", "array"},
                                                    {"items", object({{"type", "integer"}})},
                                                    {"description", juce::String(Wave::CUSTOM_LENGTH) + " samples, 0 to " +
                                                                        juce::String(Wave::CUSTOM_MAX)}})}})),
            object({{"type", "null"}})}},
       {"description", "Wave slot A to D; null keeps the slot"}});
  auto properties = object({
      {"layer", object({{"type", "integer"}, {"enum", juce::Array<juce::var>{1, 2}}})},
      {"dcBlock", object({{"type", "boolean"}})},
      {"palette", object({{"type", "array"}, {"items", slot}, {"description", "Up to 4 slots (A to D)"}})},
      {"knobs", sectionSchema("osc", lookup)},
      {"rows", object({{"type", "array"}, {"items", rowSchema()}})},
  });
  auto osc = closedObject(properties);
  osc.getDynamicObject()->setProperty("required", stringArray({"layer"}));
  return osc;
}
}  // namespace

juce::var presetSchema(const Lookup& lookup) {
  const auto mixer = sectionSchema("mixer", lookup);
  auto properties = object({
      {"name", object({{"type", "string"}, {"description", "At most " + juce::String(AI_NAME_MAX) + " characters"}})},
      {"explanation",
       object({{"type", "string"}, {"description", "At most " + juce::String(AI_EXPLANATION_MAX) + " characters"}})},
      {"oscillators", object({{"type", "array"}, {"items", oscillatorSchema(lookup)}})},
      {"effects", closedObject(object({{"circuit", sectionSchema("effects.circuit", lookup)},
                                       {"chorus", sectionSchema("effects.chorus", lookup)},
                                       {"echo", sectionSchema("effects.echo", lookup)},
                                       {"reverb", sectionSchema("effects.reverb", lookup)},
                                       {"filter", sectionSchema("effects.filter", lookup)}}))},
      {"layers", closedObject(object({{"L1", mixer},
                                      {"L2", mixer},
                                      {"voicing", sectionSchema("layers.voicing", lookup)},
                                      {"master", sectionSchema("layers.master", lookup)}}))},
  });
  auto schema = closedObject(properties, "A SANA 8bit VST sound or a diff (only the items to change)");
  auto* o = schema.getDynamicObject();
  o->setProperty("$schema", "https://json-schema.org/draft/2020-12/schema");
  o->setProperty("title", FORMAT_NAME);
  // ファイルの印は書いてあってもよい
  properties.getDynamicObject()->setProperty("format", object({{"type", "string"}}));
  properties.getDynamicObject()->setProperty("version", object({{"type", "integer"}}));
  return schema;
}

juce::var responseSchema(const Lookup& lookup) {
  auto proposal = presetSchema(lookup);
  auto* p = proposal.getDynamicObject();
  p->removeProperty("$schema");
  p->removeProperty("title");
  auto* properties = p->getProperty("properties").getDynamicObject();
  properties->removeProperty("format");
  properties->removeProperty("version");
  p->setProperty("required", stringArray({"name", "explanation"}));
  auto schema = closedObject(
      object({{"proposals", object({{"type", "array"},
                                    {"items", proposal},
                                    {"description", "Exactly " + juce::String(AI_PROPOSALS_MAX) + " diffs"}})}}));
  auto* o = schema.getDynamicObject();
  o->setProperty("$schema", "https://json-schema.org/draft/2020-12/schema");
  o->setProperty("title", juce::String(FORMAT_NAME) + " AI response");
  o->setProperty("required", stringArray({"proposals"}));
  return schema;
}

}  // namespace PresetFormat
