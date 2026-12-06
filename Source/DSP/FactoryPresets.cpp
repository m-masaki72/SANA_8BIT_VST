#include "FactoryPresets.h"

namespace {
// ホストのプログラム一覧の並び（v2 と同じ）。番号は保存されるので並べ替えない
const char* const FACTORY_PRESETS_JSON = R"JSON([
  {"name": "Initial Program", "params": {}},
  {"name": "Voice Lead", "params": {"OSC_WAVE_TYPE": "NES_Square12.5%", "AMPENV_DECAY": 5.0, "AMPENV_SUSTAIN": 0.0,
                                    "VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 0.05, "VIBRATO_SPEED": 13.0}},
  {"name": "String", "params": {"AMPENV_ATTACK": 1.0, "VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 0.05, "VIBRATO_SPEED": 5.0}},
  {"name": "Mallet", "params": {"AMPENV_DECAY": 0.5, "AMPENV_SUSTAIN": 0.0}},
  {"name": "Brass", "params": {"OSC_WAVE_TYPE": "NES_Square25%", "AMPENV_DECAY": 0.05, "AMPENV_SUSTAIN": 0.6,
                               "VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 0.05, "VIBRATO_SPEED": 6.0}},
  {"name": "Modulated Lead", "params": {"VIBRATO_ENABLE": true, "VIBRATO_DEPTH": 1.0, "VIBRATO_SPEED": 6.0,
                                        "VIBRATO_ATTACKTIME": 3.0}},
  {"name": "Backing Lead", "params": {"AMPENV_DECAY": 0.3, "AMPENV_SUSTAIN": 0.5}},
  {"name": "Riser Lead", "params": {"SWEEP_SWITCH": "Positive", "SWEEP_TIME": 3.0}},
  {"name": "Noise Hihat", "params": {"OSC_WAVE_TYPE": "NES_LongNoise", "AMPENV_DECAY": 0.2, "AMPENV_SUSTAIN": 0.0}},
  {"name": "Noise Snare", "params": {"OSC_WAVE_TYPE": "NES_LongNoise", "AMPENV_DECAY": 0.8, "AMPENV_SUSTAIN": 0.0}},
  {"name": "Noise Cymbal", "params": {"OSC_WAVE_TYPE": "NES_LongNoise", "AMPENV_ATTACK": 0.1, "AMPENV_DECAY": 2.5,
                                      "AMPENV_SUSTAIN": 0.0}},
  {"name": "Pulse Bass&Tom", "params": {"AMPENV_DECAY": 0.2, "AMPENV_SUSTAIN": 0.0, "SWEEP_SWITCH": "Negative",
                                        "SWEEP_TIME": 0.4}}
])JSON";

const Array<var>& presets() {
  static const Array<var> parsed = [] {
    const auto json = JSON::parse(FACTORY_PRESETS_JSON);
    jassert(json.isArray());
    return json.isArray() ? *json.getArray() : Array<var>();
  }();
  return parsed;
}
}  // namespace

namespace FactoryPresets {
int count() { return presets().size(); }

String getName(int index) {
  return isPositiveAndBelow(index, count()) ? presets()[index]["name"].toString() : String();
}

var getParams(int index) { return isPositiveAndBelow(index, count()) ? presets()[index]["params"] : var(); }
}  // namespace FactoryPresets

bool normalisedFromVar(const RangedAudioParameter& param, const var& value, float& normalised) {
  float plain = 0.0f;
  if (auto* choice = dynamic_cast<const AudioParameterChoice*>(&param)) {
    const auto index = choice->choices.indexOf(value.toString());
    if (!value.isString() || index < 0) {
      return false;
    }
    plain = (float)index;
  } else if (dynamic_cast<const AudioParameterBool*>(&param) != nullptr) {
    if (!value.isBool()) {
      return false;
    }
    plain = (bool)value ? 1.0f : 0.0f;
  } else {
    if (!(value.isDouble() || value.isInt() || value.isInt64())) {
      return false;
    }
    plain = param.getNormalisableRange().snapToLegalValue((float)(double)value);
  }
  normalised = param.convertTo0to1(plain);
  return true;
}

bool setParameterFromVar(RangedAudioParameter& param, const var& value) {
  float normalised = 0.0f;
  if (!normalisedFromVar(param, value, normalised)) {
    return false;
  }
  param.setValueNotifyingHost(normalised);
  return true;
}

var varFromParameter(const RangedAudioParameter& param) {
  const float plain = param.convertFrom0to1(param.getValue());
  if (auto* choice = dynamic_cast<const AudioParameterChoice*>(&param)) {
    return choice->choices[roundToInt(plain)];
  }
  if (dynamic_cast<const AudioParameterBool*>(&param) != nullptr) {
    return plain >= 0.5f;
  }
  if (dynamic_cast<const AudioParameterInt*>(&param) != nullptr) {
    return roundToInt(plain);
  }
  // 人が読める桁に丸める（読み戻して値が変わるなら丸めない）
  const double r = std::round((double)plain * 10000.0) / 10000.0;
  return juce::exactlyEqual((float)r, plain) ? r : (double)plain;
}
