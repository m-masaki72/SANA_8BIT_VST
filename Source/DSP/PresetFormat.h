/*
  ==============================================================================
    PresetFormat.h
    音色の共通形式（JSON）。ユーザープリセット・AI の出力・JSON 貼り付けで同じ形を使う。
    設計は docs/V3_AI_PRESET_PLAN.md §4.3。

    {
      "format": "SANA_8bit_VST preset", "version": 1,
      "name": "Bright Lead", "explanation": "…",
      "oscillators": [
        {"layer": 1, "dcBlock": false,
         "palette": ["Square25", "Triangle", "NoiseShort", {"custom": [0, 4, 8, … 32 個]}],
         "knobs": {"filterType": "LowPass", "resonance": 20, "vibratoDepth": 0.5},
         "rows": [{"row": "volume", "steps": [15, 13, 11], "loop": [1, 2], "release": 2,
                   "stepMs": 16.67, "tempoSync": false, "division": 16, "smooth": false},
                  {"row": "arpeggio", "steps": [0, 12], "mode": "fixed"},
                  {"row": "wave", "steps": ["A", "B"]}]}],
      "effects": {"circuit": {"model": "NES", "mix": 100}, "chorus": {…}, "echo": {…}, "reverb": {…},
                  "filter": {…}},
      "layers": {"L1": {"enable": true, "level": 100}, "L2": {…}, "voicing": {"mode": "POLY"},
                 "master": {"volume": -20}}
    }

    - プリセットは全項目を持つ。差分（AI の出力）は変えたい項目だけを持つ
    - 行は 1 行まるごと置き換える（書いていない欄は既定値）。パレットは書いた枠だけ置き換える（null は今のまま）
    - 選択肢は名前の文字列。未知のキーは無視し、範囲外の値はクランプし、解釈できない値はその項目だけ棄却する
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <functional>
#include <utility>
#include <vector>

#include "PatchState.h"

namespace PresetFormat {

constexpr const char* FORMAT_NAME = "SANA_8bit_VST preset";
constexpr int FORMAT_VERSION = 1;
constexpr int PRESET_NAME_MAX = 64;
constexpr int EXPLANATION_MAX = 1000;

using Lookup = std::function<juce::RangedAudioParameter*(const juce::String& id)>;

// 対応表（JSON のキー ⇔ パラメータ ID）の 1 項目。
// section が "osc"（oscillators[].knobs）と "mixer"（layers.L1 / L2）はレイヤーごとで、レイヤー 2 は ID に "L2_" を付ける
struct Key {
  const char* section;
  const char* key;
  const char* paramId;
};
const std::vector<Key>& keys();
// レイヤー（0 始まり）での ID
juce::String paramIdFor(const Key& key, int layer);

// 今の音色を全項目の JSON にする
juce::var encode(const juce::String& name, const Patch::Data& patch, const Lookup& lookup);

struct Result {
  juce::String name;
  juce::String explanation;
  Patch::Data patch;
  // 設定するパラメータと 0..1 の値（今と同じ値も含む）
  std::vector<std::pair<juce::RangedAudioParameter*, float>> params;
  // 棄却した項目（"effects.circuit.model" のような場所と理由）
  juce::StringArray rejected;
  bool ok = false;  // JSON のオブジェクトだったか
};

// JSON を読む。full なら書いていない項目は既定値（パッチは Patch::Data()、パラメータは既定値）、
// そうでなければ base と今のパラメータの値を残す（差分）
Result decode(const juce::var& json, const Patch::Data& base, bool full, const Lookup& lookup);

}  // namespace PresetFormat
