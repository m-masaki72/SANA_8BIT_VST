#include "FactoryPresets.h"

namespace {
// ホストのプログラム一覧の並び。番号は保存されるので並べ替えない（先頭 12 個は v2 と同じ、後ろに足すだけ）。
// v2 からのものは "params"（つまみの値）、V3 からのものは "preset"（PresetFormat の JSON、AI の出力と同じ形）で持つ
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
                                        "SWEEP_TIME": 0.4}},
  {"name": "Twin Lead", "preset": {"name": "Twin Lead", "explanation": "Two detuned pulses spread left and right, light chorus and echo",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 4},
       "rows": [{"row": "volume", "shape": "adsr", "length": 16, "strength": 1}]},
      {"layer": 2, "palette": ["Square12.5"], "knobs": {"vibratoOn": true, "vibratoDelay": true, "vibratoDepth": 0.3, "vibratoSpeed": 5, "vibratoAttack": 4},
       "rows": [{"row": "volume", "shape": "adsr", "length": 16, "strength": 1}]}],
    "effects": {"chorus": {"mix": 25}, "echo": {"on": true, "time": 0.25, "repeat": 2, "volume": 40, "pingPong": true}},
    "layers": {"L1": {"pan": -30, "detuneCent": -6}, "L2": {"enable": true, "level": 70, "pan": 30, "detuneCent": 6}}}},
  {"name": "Chord Arp", "preset": {"name": "Chord Arp", "explanation": "Fast major arpeggio loop on one key, NES circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Square50"],
       "rows": [{"row": "volume", "shape": "decay", "length": 24, "strength": 1},
                {"row": "arpeggio", "steps": [0, 4, 7, 12], "loop": [0, 3], "stepMs": 50}]}],
    "effects": {"circuit": {"model": "NES"}, "reverb": {"mix": 15}}}},
  {"name": "GB Bass", "preset": {"name": "GB Bass", "explanation": "Punchy pulse bass with a sub triangle an octave down, Game Boy circuit",
    "oscillators": [
      {"layer": 1, "palette": ["Square25"], "rows": [{"row": "volume", "shape": "decay", "length": 12, "strength": 1}]},
      {"layer": 2, "palette": ["Triangle"], "rows": [{"row": "volume", "steps": [15]}]}],
    "effects": {"circuit": {"model": "GameBoy"}},
    "layers": {"L2": {"enable": true, "level": 80, "detuneSemi": -12}}}},
  {"name": "C64 Pad", "preset": {"name": "C64 Pad", "explanation": "Slow saw swell through a low-pass sweep, wide chorus and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 30, "cutoffKeytrack": 50},
       "rows": [{"row": "volume", "shape": "swell", "length": 24, "strength": 1, "stepMs": 40},
                {"row": "cutoff", "shape": "swell", "length": 32, "strength": 1, "stepMs": 40}]}],
    "effects": {"circuit": {"model": "C64"}, "chorus": {"mix": 45, "depth": 50, "width": 100}, "reverb": {"size": 80, "mix": 35}}}},
  {"name": "Wah Bass", "preset": {"name": "Wah Bass", "explanation": "Saw bass with a looping resonant wah",
    "oscillators": [
      {"layer": 1, "palette": ["Saw"], "knobs": {"filterType": "LowPass", "resonance": 65, "cutoffKeytrack": 50},
       "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1},
                {"row": "cutoff", "shape": "wah", "strength": 0.7, "loop": [0, 7], "smooth": true}]}]}},
  {"name": "Chip Kick", "preset": {"name": "Chip Kick", "explanation": "Triangle with a fast pitch drop, short decay",
    "oscillators": [
      {"layer": 1, "palette": ["Triangle"],
       "rows": [{"row": "volume", "shape": "decay", "length": 8, "strength": 1},
                {"row": "pitch", "shape": "pitch_down", "length": 6, "strength": 1}]}]}},
  {"name": "PSG Bell", "preset": {"name": "PSG Bell", "explanation": "Thin pulse with a long decay, PSG circuit, echo and reverb",
    "oscillators": [
      {"layer": 1, "palette": ["Square12.5"], "rows": [{"row": "volume", "shape": "decay", "length": 32, "strength": 1, "stepMs": 40}]},
      {"layer": 2, "palette": ["Sine"], "rows": [{"row": "volume", "shape": "decay", "length": 16, "strength": 0.8, "stepMs": 40}]}],
    "effects": {"circuit": {"model": "PSG"}, "echo": {"on": true, "time": 0.3, "repeat": 3, "volume": 35}, "reverb": {"mix": 25}},
    "layers": {"L2": {"enable": true, "level": 40, "detuneSemi": 12}}}},
  {"name": "Layer Snare", "preset": {"name": "Layer Snare", "explanation": "Short noise burst over a dropping triangle body",
    "oscillators": [
      {"layer": 1, "palette": ["NoiseShort"], "rows": [{"row": "volume", "shape": "decay", "length": 10, "strength": 1}]},
      {"layer": 2, "palette": ["Triangle"],
       "rows": [{"row": "volume", "shape": "decay", "length": 6, "strength": 1},
                {"row": "pitch", "shape": "pitch_down", "length": 4, "strength": 0.6}]}],
    "layers": {"L2": {"enable": true, "level": 70}}}}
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

var getPreset(int index) { return isPositiveAndBelow(index, count()) ? presets()[index]["preset"] : var(); }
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
