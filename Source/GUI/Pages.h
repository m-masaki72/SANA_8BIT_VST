/*
  ==============================================================================

    Pages.h
    通り道の帯（SignalFlowBar）の箱ごとの画面。L1・L2 はオシレーター画面（表示するレイヤーを替える）、
    ほかの箱はパラメータのパネルを横に並べた PanelPage（makeBoxPage で作る）。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>
#include <vector>
#include <memory>

#include "../DSP/PatchState.h"
#include "LineEditor.h"
#include "ParametersComponent.h"
#include "SequenceList.h"
#include "SignalFlowBar.h"
#include "StepTableEditor.h"
#include "TileStrip.h"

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

// 「▸ More」のボタン（開くと「▾ Less」）。押すと onExpandedChanged で知らせる
class MoreButton : public TextButton {
 public:
  static constexpr int WIDTH = 72;
  static constexpr int HEIGHT = 20;

  MoreButton();
  void setExpanded(bool expanded);
  bool expanded() const { return _expanded; }
  std::function<void(bool expanded)> onExpandedChanged;

 private:
  bool _expanded = false;
};

// オシレーター（箱 L1・L2）: 左に SEQUENCE の一覧と波形パレット、真ん中に選んだ行の線エディタ（Table で 5 行の表）、
// 右に音源のつまみ（フィルタ・深さ・ビブラート）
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
  SequenceList& sequence() { return _sequence; }
  LineEditor& lineEditor() { return _line; }
  // 選んだ行の型（Wave の行では波形のタイル: パレットの A を替える）
  TileStrip& presetTiles() { return _presets; }
  void pickPreset(int index);
  // 真ん中を 5 行の表にする（false で線エディタに戻す）
  void showTable(bool table);
  bool tableShown() const { return _tableShown; }
  // SEQUENCE の行を選ぶ（別のレイヤーなら onLayerSelected で箱を切り替える）
  void selectRow(int layer, StepTable::RowKind kind);
  // SEQUENCE で別のレイヤーの行を押したとき（エディタが箱を切り替える。なければ自分で showLayer）
  std::function<void(int layer)> onLayerSelected;
  // 「▸ More」: 閉じているときは右にビブラートだけ、左に SEQUENCE だけ。開くと音源のつまみと波形パレットも出す
  void setExpanded(bool expanded);
  bool expanded() const { return _more.expanded(); }
  MoreButton& moreButton() { return _more; }
  std::function<void(bool expanded)> onExpandedChanged;

  void resized() override;

 private:
  void valueTreePropertyChanged(ValueTree&, const Identifier&) override { triggerAsyncUpdate(); }
  void valueTreeChildAdded(ValueTree&, ValueTree&) override { triggerAsyncUpdate(); }
  void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override { triggerAsyncUpdate(); }
  void valueTreeChildOrderChanged(ValueTree&, int, int) override { triggerAsyncUpdate(); }
  void handleAsyncUpdate() override { refreshFromPatch(); }
  void refreshPresets(const Patch::Layer& layer);

  Patch::State& _patch;
  ValueTree _tree;
  int _layer = 0;

  bool _tableShown = false;

  SequenceList _sequence;
  LineEditor _line;
  TileStrip _presets{"Preset"};
  int _presetKind = -1;  // タイルを並べた行（-1 = まだ）
  TextButton _backToLine{"Back to line"};
  StepTablePanel _table;
  PaletteSelector _palette;
  std::array<std::unique_ptr<ParameterListPanel>, Patch::LAYER_COUNT> _knobs;
  std::array<std::unique_ptr<VibratoParametersComponent>, Patch::LAYER_COUNT> _vibrato;
  MoreButton _more;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscillatorPage)
};

// パネルを左から同じ幅で並べる画面（幅は COLUMN_MAX まで。余りは右に空ける）。
// 「▸ More」を閉じている間は、よく使うつまみだけ（ParameterListPanel の basic）と advanced でないパネルだけを出す
class PanelPage : public Component {
 public:
  static constexpr int COLUMN_MAX = 300;

  // advanced: 開いたときだけ出すパネル（panels と同じ並び。空なら全部いつも出す）
  explicit PanelPage(std::vector<std::unique_ptr<Component>> panels, std::vector<bool> advanced = {});
  void resized() override;

  int panelCount() const { return (int)_panels.size(); }
  Component& panel(int index) { return *_panels[(size_t)index]; }

  // 閉じていると隠れるものがあるか（無ければボタンを出さない）
  bool hasMore() const;
  void setExpanded(bool expanded);
  bool expanded() const { return _more.expanded(); }
  MoreButton& moreButton() { return _more; }
  std::function<void(bool expanded)> onExpandedChanged;

 private:
  std::vector<std::unique_ptr<Component>> _panels;
  std::vector<bool> _advanced;
  MoreButton _more;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanelPage)
};

// L1・L2 以外の箱の画面を作る（L1・L2 は nullptr。OscillatorPage を使う）
//   MIXER: 2 層のミキサーと Voicing、CIRCUIT / CHORUS / ECHO / REVERB: それぞれのパネル、OUT: Master と Hi/Low Cut
std::unique_ptr<PanelPage> makeBoxPage(PluginProcessor& p, Box box);

}  // namespace sana_gui
