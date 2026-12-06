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
#include <atomic>

#include "Handoff.h"
#include "StepTable.h"
#include "WavePalette.h"

namespace Patch {

constexpr int LAYER_COUNT = 2;

struct Layer {
  StepTable::Table table;
  Wave::Palette palette;
};

struct Data {
  std::array<Layer, LAYER_COUNT> layers;
};

// Data ⇔ ValueTree
//   <PATCH>
//     <LAYER index="0"> <STEP_TABLE>…</STEP_TABLE> <WAVE_PALETTE>…</WAVE_PALETTE> </LAYER>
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

  bool perform() override;
  bool undo() override;
  int getSizeInUnits() override { return 1; }

 private:
  void set(float normalisedValue);

  juce::RangedAudioParameter& _parameter;
  float _oldValue;
  float _newValue;
};

// パッチの持ち主。編集・Undo はメッセージスレッドから、acquire はオーディオスレッドから
class State : private juce::ValueTree::Listener {
 public:
  State();
  ~State() override;

  // 保存した状態（または変換した v1〜v3 の音色）から読み込み、パッチで鳴らす。Undo の履歴は消す
  void load(const juce::ValueTree& tree);
  void load(const Data& data) { load(toValueTree(data)); }
  // パッチを使わない（つまみから変換して鳴らす）状態に戻す。Undo の履歴は消す
  void deactivate();
  // パッチで鳴らしているか（V3 ステップ 4 で画面が置き換わるまでは、つまみから鳴らすのが既定）
  bool isActive() const { return _active.load(); }

  // 編集（Undo できる）。transaction の名前を付けると新しい 1 操作を始める
  void beginTransaction(const juce::String& name);
  void setLayerTable(int layer, const StepTable::Table& table);
  void setLayerPalette(int layer, const Wave::Palette& palette);
  void setAll(const Data& data);
  void setParameter(juce::RangedAudioParameter& parameter, float normalisedValue);

  // 取り消し・やり直し（1 操作ぶん）。オーディオスレッドへは最後に 1 回だけ渡す
  bool undo();
  bool redo();

  juce::UndoManager& undoManager() { return _undo; }
  const juce::ValueTree& tree() const { return _tree; }
  Data snapshot() const { return fromValueTree(_tree); }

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
  std::atomic<bool> _active{false};
  bool _publishing = true;  // まとめて書き換える間は止め、最後に 1 回だけ渡す
};

}  // namespace Patch
