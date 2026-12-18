/*
  ==============================================================================

    PatchState.h
    音色のうちホストのパラメータでない部分（レイヤーごとのステップ表と波形パレット）。
    ValueTree に持ち、UndoManager で取り消せるようにし、オーディオスレッドへはロックなしで渡す。
    設計は docs/V3_AI_PRESET_PLAN.md §2.6。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>

#include "Handoff.h"
#include "StepTable.h"
#include "WavePalette.h"

namespace Patch {

constexpr int LAYER_COUNT = 2;

struct Layer {
  StepTable::Table table;
  Wave::Palette palette;
  // NES 矩形の DC カット（v1〜v3 の NES_Square* から変換した時だけ true。ボイスごとにかける）
  bool dcBlock = false;
};

struct Data {
  std::array<Layer, LAYER_COUNT> layers;
};

// Data ⇔ ValueTree
//   <PATCH>
//     <LAYER index="0" dcBlock="0"> <STEP_TABLE>…</STEP_TABLE> <WAVE_PALETTE>…</WAVE_PALETTE> </LAYER>
//     <LAYER index="1"> … </LAYER>
//   </PATCH>
// 読込では、無いレイヤー・壊れた値は既定値にする
juce::ValueTree toValueTree(const Data& data);
Data fromValueTree(const juce::ValueTree& tree);
const juce::Identifier& patchType();

// ホストのパラメータの変更を Undo の 1 操作にする（メッセージスレッドから）。
// 戻すときも値を設定してホストに通知する
class ParameterAction : public juce::UndoableAction {
 public:
  ParameterAction(juce::RangedAudioParameter& parameter, float newNormalisedValue);
  // もう値を変えた後で記録する（old から new へ。最初の perform は何も書かない）
  ParameterAction(juce::RangedAudioParameter& parameter, float oldNormalisedValue, float newNormalisedValue);
  // Undo・Redo・プリセットの適用で値を書いている最中か（GestureUndo がその変更を記録しないため）
  static bool applying();

  bool perform() override;
  bool undo() override;
  int getSizeInUnits() override { return 1; }

 private:
  void set(float normalisedValue);

  juce::RangedAudioParameter& _parameter;
  float _oldValue;
  float _newValue;
  bool _alreadySet = false;  // 記録だけの操作（値はもう入っている）。最初の perform では書かない
};

// パッチの持ち主。編集・Undo はメッセージスレッドから、acquire はオーディオスレッドから
class State : private juce::ValueTree::Listener {
 public:
  State();
  ~State() override;

  // 保存した状態（または変換した v1〜v3 の音色）から読み込む。Undo の履歴は消す
  void load(const juce::ValueTree& tree);
  void load(const Data& data) { load(toValueTree(data)); }

  // 編集（Undo できる）。transaction の名前を付けると新しい 1 操作を始める
  void beginTransaction(const juce::String& name);
  void setLayerTable(int layer, const StepTable::Table& table);
  void setLayerPalette(int layer, const Wave::Palette& palette);
  void setAll(const Data& data);
  void setParameter(juce::RangedAudioParameter& parameter, float normalisedValue);
  // もう old から今の値へ変えたパラメータを、Undo の新しい 1 操作として記録する
  void recordParameter(juce::RangedAudioParameter& parameter, float oldNormalisedValue);
  // 試聴（AI の案の聴き比べ）: Undo の履歴に残さず中身を差し替える。履歴は消さない
  void preview(const Data& data);

  // 取り消し・やり直し（1 操作ぶん）。オーディオスレッドへは最後に 1 回だけ渡す
  bool undo();
  bool redo();

  juce::UndoManager& undoManager() { return _undo; }
  const juce::ValueTree& tree() const { return _tree; }
  Data snapshot() const { return fromValueTree(_tree); }

  // どのスレッドからでも: 最後にオーディオスレッドへ渡した中身のコピー（ホストの保存用。tree() はメッセージスレッド専用）
  Data published() const;
  // どのスレッドからでも: ツリーは変えずにオーディオスレッドへ直接渡す（ホストのスレッドからの読込。
  // ツリーはあとでメッセージスレッドの load で揃える）
  void publishDirect(const Data& data);

  // オーディオスレッドから、ブロックの頭で 1 回
  const Data* acquire() { return _handoff.acquire(); }

 private:
  juce::ValueTree layerChild(int layer, const juce::Identifier& type);
  void publish();

  void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override { publish(); }
  void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { publish(); }
  void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override { publish(); }
  void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override { publish(); }

  juce::ValueTree _tree;
  juce::UndoManager _undo;
  Handoff<Data> _handoff;
  mutable juce::CriticalSection _publishedLock;  // _published と、渡す順番の保護
  Data _published;
  bool _publishing = true;  // まとめて書き換える間は止め、最後に 1 回だけ渡す
};

// GUI のつまみ・スイッチ・選択（ジェスチャーで挟んだ変更）を、つかんでから離すまでで Undo の 1 操作にする。
// メッセージスレッドのジェスチャーだけを見る（オーディオスレッドやホストの自動化は記録しない）
class GestureUndo : private juce::AudioProcessorParameter::Listener {
 public:
  GestureUndo(State& state, const juce::Array<juce::AudioProcessorParameter*>& parameters);
  ~GestureUndo() override;

 private:
  void parameterValueChanged(int, float) override {}
  void parameterGestureChanged(int parameterIndex, bool gestureIsStarting) override;

  State& _state;
  juce::Array<juce::AudioProcessorParameter*> _parameters;
  std::vector<float> _startValues;  // ジェスチャー中でなければ負
};

}  // namespace Patch
