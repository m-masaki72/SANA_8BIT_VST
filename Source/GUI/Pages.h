/*
  ==============================================================================

    Pages.h
    エディタのページ。音色の 3 段（docs/V3_AI_PRESET_PLAN.md §2.3・§3）にそろえ、
    オシレーター / エフェクト / レイヤーの 3 ページにする。ページごとに 1 つの Component にまとめ、
    表示の切り替えはページ単位で行う。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>
#include <memory>

#include "../DSP/PatchState.h"
#include "ParametersComponent.h"
#include "StepTableEditor.h"

class PluginProcessor;

namespace sana_gui {

// 波形パレット A〜D の選択欄。選んだ結果は onChange で外へ渡す
class PaletteSelector : public Component {
 public:
  PaletteSelector();

  void setPalette(const Wave::Palette& palette);
  const Wave::Palette& palette() const { return _palette; }

  std::function<void(const Wave::Palette&)> onChange;

  // 枠の形を変える（選択欄から。テストからも呼ぶ）。自作に変えたときは、前が自作でなければ見本の形を入れる
  void selectShape(int slot, Wave::Shape shape);
  ComboBox& selector(int slot) { return *_selectors[(size_t)slot]; }

  void paint(Graphics& g) override;
  void resized() override;

 private:
  Wave::Palette _palette;
  std::array<std::unique_ptr<ComboBox>, Wave::PALETTE_SIZE> _selectors;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PaletteSelector)
};

// オシレーター: レイヤーの切り替え、ステップ表 5 行、波形パレット、音源のつまみ（フィルタ・深さ・ビブラート）
class OscillatorPage : public Component, private ValueTree::Listener, private AsyncUpdater {
 public:
  explicit OscillatorPage(PluginProcessor& p);
  ~OscillatorPage() override;

  int currentLayer() const { return _layer; }
  void showLayer(int layer);
  // パッチの今の中身を表とパレットに出す（パッチが変わると自動で呼ばれる）
  void refreshFromPatch();

  StepTablePanel& stepTable() { return _table; }
  PaletteSelector& paletteSelector() { return _palette; }

  void resized() override;

 private:
  void valueTreePropertyChanged(ValueTree&, const Identifier&) override { triggerAsyncUpdate(); }
  void valueTreeChildAdded(ValueTree&, ValueTree&) override { triggerAsyncUpdate(); }
  void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override { triggerAsyncUpdate(); }
  void valueTreeChildOrderChanged(ValueTree&, int, int) override { triggerAsyncUpdate(); }
  void handleAsyncUpdate() override { refreshFromPatch(); }

  Patch::State& _patch;
  ValueTree _tree;
  int _layer = 0;

  std::array<TextButton, Patch::LAYER_COUNT> _layerButtons;
  StepTablePanel _table;
  PaletteSelector _palette;
  std::array<std::unique_ptr<ParameterListPanel>, Patch::LAYER_COUNT> _knobs;
  std::array<std::unique_ptr<VibratoParametersComponent>, Patch::LAYER_COUNT> _vibrato;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscillatorPage)
};

// エフェクト: 処理の順（回路 → コーラス → エコー → リバーブ）に左から並べ、最後に v2 のカットフィルタ
class EffectsPage : public Component {
 public:
  explicit EffectsPage(PluginProcessor& p);
  void resized() override;

 private:
  ParameterListPanel _circuit;
  ParameterListPanel _chorus;
  MidiEchoParametersComponent _echo;
  ParameterListPanel _reverb;
  FilterParametersComponent _filter;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsPage)
};

// レイヤー: 2 枚を左右に並べたミキサーと、両レイヤー共通の演奏設定・マスター
class LayerPage : public Component {
 public:
  explicit LayerPage(PluginProcessor& p);
  void resized() override;

 private:
  std::array<std::unique_ptr<ParameterListPanel>, Patch::LAYER_COUNT> _mixers;
  ParameterListPanel _voicing;
  ParameterListPanel _master;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LayerPage)
};

}  // namespace sana_gui
