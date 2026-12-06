#include "PresetFormat.h"

#include "FactoryPresets.h"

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
    StepTable::Row row;

    const auto steps = findProperty(rowVar, "steps");
    if (!steps.isVoid() && !steps.isArray()) {
      reject(at + ".steps", "not an array");
      return;
    }
    if (auto* array = steps.getArray()) {
      if (array->size() > StepTable::STEP_MAX) {
        reject(at + ".steps", "more than " + juce::String(StepTable::STEP_MAX) + " steps (cut)");
      }
      for (int i = 0; i < juce::jmin(array->size(), StepTable::STEP_MAX); ++i) {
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

Result decode(const juce::var& json, const Patch::Data& base, bool full, const Lookup& lookup) {
  Result result;
  result.patch = full ? Patch::Data() : base;
  if (json.getDynamicObject() == nullptr) {
    result.rejected.add("not a JSON object");
    return result;
  }
  result.ok = true;
  Decoder decoder{lookup, result};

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
  result.name = findProperty(json, "name").toString().substring(0, PRESET_NAME_MAX).trim();
  result.explanation = findProperty(json, "explanation").toString().substring(0, EXPLANATION_MAX).trim();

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
  for (const auto* section : {"circuit", "chorus", "echo", "reverb", "filter"}) {
    decoder.readSection(findProperty(effects, section), juce::String("effects.") + section, 0,
                        juce::String("effects.") + section);
  }
  const auto layers = findProperty(json, "layers");
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    const auto name = "L" + juce::String(layer + 1);
    decoder.readSection(findProperty(layers, name), "mixer", layer, "layers." + name);
  }
  decoder.readSection(findProperty(layers, "voicing"), "layers.voicing", 0, "layers.voicing");
  decoder.readSection(findProperty(layers, "master"), "layers.master", 0, "layers.master");

  for (auto& layer : result.patch.layers) {
    layer.table.sanitize();
    layer.palette.sanitize();
  }
  return result;
}

}  // namespace PresetFormat
