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
                  {"row": "wave", "steps": ["A", "B"]},
                  {"row": "cutoff", "shape": "wah", "length": 16, "strength": 0.7}]}],
      "effects": {"circuit": {"model": "NES", "mix": 100}, "chorus": {…}, "echo": {…}, "reverb": {…},
                  "filter": {…}},
      "layers": {"L1": {"enable": true, "level": 100}, "L2": {…}, "voicing": {"mode": "POLY"},
                 "master": {"volume": -20}}
    }

    - プリセットは全項目を持つ。差分（AI の出力）は変えたい項目だけを持つ
    - 行は 1 行まるごと置き換える（書いていない欄は既定値）。パレットは書いた枠だけ置き換える（null は今のまま）
    - 選択肢は名前の文字列。未知のキーは無視し、範囲外の値はクランプし、解釈できない値はその項目だけ棄却する
    - 行は steps（値の列）か shape（形のテンプレート。StepEdit と同じ。length と strength 0〜1）で書く
    - AI の出力は {"proposals": [差分, 差分, 差分]}。変更範囲の外の区分は捨てる。文字数・ステップ数・音量の上がり幅に上限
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

// AI の出力の上限（§4.2, §4.3）
constexpr int AI_NAME_MAX = 24;
constexpr int AI_EXPLANATION_MAX = 80;
constexpr int AI_STEP_MAX = 32;
constexpr int AI_PROPOSALS_MAX = 3;
constexpr float AI_VOLUME_RISE_MAX_DB = 6.0f;  // マスター音量・レイヤーの音量の上がり幅

// 変更範囲（§3 の AI バーのチップ）。組み合わせて使う
enum Scope : int {
  SCOPE_LAYER1 = 1,   // oscillators の layer 1
  SCOPE_LAYER2 = 2,   // oscillators の layer 2
  SCOPE_EFFECTS = 4,  // effects
  SCOPE_LAYERS = 8,   // layers（ミキサー・ボイシング・マスター）
  SCOPE_ALL = 15,
};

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

struct Options {
  bool full = false;      // 書いていない項目は既定値（パッチは Patch::Data()、パラメータは既定値）
  int scope = SCOPE_ALL;  // 範囲外の区分は棄却する
  bool ai = false;        // AI の出力の上限を当てる
};

// JSON を読む。full でなければ base と今のパラメータの値を残す（差分）
Result decode(const juce::var& json, const Patch::Data& base, const Options& options, const Lookup& lookup);
inline Result decode(const juce::var& json, const Patch::Data& base, bool full, const Lookup& lookup) {
  Options options;
  options.full = full;
  return decode(json, base, options, lookup);
}

// AI の応答（{"proposals": [...]}）か 1 案だけの差分から、案を最大 AI_PROPOSALS_MAX 個取り出す。
// 形が違えば空で、problem に理由
juce::Array<juce::var> proposals(const juce::var& json, juce::String& problem);

// 共通スキーマ（JSON Schema）。preset = 1 つの音色または差分、response = AI の応答（3 案）。
// 構造化出力で使えるよう、数値の範囲は description に書く。schema/ にコミットし、テストでずれを検出する
juce::var presetSchema(const Lookup& lookup);
juce::var responseSchema(const Lookup& lookup);

}  // namespace PresetFormat
