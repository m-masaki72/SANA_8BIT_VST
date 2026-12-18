/*
  ==============================================================================

    Pages.h
    G12 の画面: 上のタブの 3 つ（波形をつくる / レイヤー / エフェクト）と、⚙ やチャットから開く「詳しい設定」。
    - 波形をつくる: L1・L2、ステップ数と速さ、行（音量・音程・波形・アルペジオ）の棒エディタ、くり返す / 1 回だけ、型のタイル
    - レイヤー: L1・L2 のカード（バランス・ビブラート・フィルター = 明るさ）
    - エフェクト: 回路 → コーラス → エコー → リバーブ → 出口 のカードを選び、下に型とつまみ
    - 詳しい設定: 鳴らし方・ポルタメント・チューニング・ベンド幅と、レイヤーごとの深さ・強さ
    ホストのパラメータは、どれもちょうど 1 つの画面から触れる。どこにあるかは Places に登録する
    （下の「いま触っている」と、テスト）。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include "../DSP/PatchState.h"
#include "Console.h"
#include "FlowMap.h"
#include "ParametersComponent.h"
#include "StepBars.h"
#include "TileStrip.h"

class PluginProcessor;

namespace sana_gui {

// パラメータのある場所（画面・箱・レイヤー）と、画面での名前
struct ParamPlace {
  Screen screen = Screen::Count;
  Box box = Box::Count;
  int layer = -1;
  String group;
  String label;
};

class Places {
 public:
  void add(const AudioProcessorParameter* param, ParamPlace place);
  // 最初に登録した場所（無ければ nullptr）
  const ParamPlace* find(const AudioProcessorParameter* param) const;
  int count(const AudioProcessorParameter* param) const;
  // 「レイヤー › L1 › ビブラート › 深さ」
  static String describe(const ParamPlace& place);

 private:
  std::vector<std::pair<const AudioProcessorParameter*, ParamPlace>> _items;
};

// [−] 値 [+]
class Stepper : public Component {
 public:
  explicit Stepper(String caption);
  void setText(const String& text);
  String text() const { return _value.getText(); }
  std::function<void(int dir)> onStep;
  TextButton& minus() { return _minus; }
  TextButton& plus() { return _plus; }
  static constexpr int ARROW_WIDTH = 18;  // ◂ ▸ の幅
  void paint(Graphics& g) override;
  void resized() override;
  void lookAndFeelChanged() override;
  // 見出しがちょうど入る幅
  int captionWidth() const;

 private:
  Label _caption;
  console::SegmentLabel _value;  // 数字は 7 セグメントで
  TextButton _minus{"-"}, _plus{"+"};
};

//==============================================================================
class WavePage : public Component, private ValueTree::Listener, private AsyncUpdater, private Timer {
 public:
  WavePage(PluginProcessor& p, Places& places);
  ~WavePage() override;

  void showLayer(int layer);
  int currentLayer() const { return _layer; }
  void selectRow(StepTable::RowKind kind);
  StepTable::RowKind currentRow() const { return _row; }
  // パッチの今の中身を出す（パッチが変わると自動で呼ばれる）
  void refreshFromPatch();

  // 操作（ボタンから。テストからも呼ぶ）。どれも Undo 1 回
  void pickTile(int index);
  void setLoops(bool loop);
  void changeStepCount(int dir);
  void changeSpeed(int dir);
  void changeRelease(int dir);
  // 棒エディタの 1 歩を変える（first で Undo の 1 操作を始める）
  void editStep(int step, int value, bool first);
  // 音量の行のリリース点を step に（-1 = 外す）。first で Undo の 1 操作を始める
  void setReleaseStep(int step, bool first);
  // 波形の行で、マスに塗る形（waveTiles の番号）
  int brush() const { return _brush; }
  // 波形の行の 1 マスだけを形 shape（waveTiles の番号、打撃は除く）にする。筆もその形にする。
  // 1 つのレイヤーで使える形は 4 種類まで（超えるなら何もせず false）
  bool setStepShape(int step, int shape);
  // 1 マスの形を次（dir = +1）・前（-1）の形にする（使えない形は飛ばす）
  void cycleStepShape(int step, int dir);
  // マスの今の形（waveTiles の番号。どれでもなければ -1）
  int stepShape(int step) const;

  StepBars& bars() { return _bars; }
  TileStrip& tiles() { return _tiles; }
  Stepper& stepsControl() { return _steps; }
  Stepper& speedControl() { return _speed; }
  Stepper& releaseControl() { return _release; }
  TextButton& layerButton(int layer) { return _layerButtons[(size_t)layer]; }
  TextButton& rowButton(int index) { return _rowButtons[(size_t)index]; }
  TextButton& loopButton() { return _loop; }
  TextButton& onceButton() { return _once; }
  // 表示中のレイヤーがオフのときだけ出る「オンにする」
  TextButton& enableLayerButton() { return _enableLayer; }

  std::function<void(int layer)> onLayerChanged;
  std::function<void()> onRowChanged;  // 行のタブを替えた（枠の見出しに行の名前）
  String currentRowTitle() const;
  std::function<void(const String&)> onStatus;

  void resized() override;
  void paint(Graphics& g) override;

 private:
  void valueTreePropertyChanged(ValueTree&, const Identifier&) override { triggerAsyncUpdate(); }
  void valueTreeChildAdded(ValueTree&, ValueTree&) override { triggerAsyncUpdate(); }
  void valueTreeChildRemoved(ValueTree&, ValueTree&, int) override { triggerAsyncUpdate(); }
  void valueTreeChildOrderChanged(ValueTree&, int, int) override { triggerAsyncUpdate(); }
  void handleAsyncUpdate() override { refreshFromPatch(); }
  void timerCallback() override {
    refreshSpeed();
    refreshRelease();
    refreshLayerEnabled();
  }
  void refreshLayerEnabled();
  void showShapeMenu(int step, Rectangle<int> cell);
  void refreshTiles(const Patch::Layer& layer);
  void refreshSpeed();
  void refreshRelease();
  int length() const;
  void status(const String& what);

  PluginProcessor& _processor;
  Patch::State& _patch;
  ValueTree _tree;
  int _layer = 0;
  StepTable::RowKind _row = StepTable::RowKind::Volume;
  int _tileKind = -1;
  int _brush = 0;
  Patch::Data _data;

  std::array<TextButton, Patch::LAYER_COUNT> _layerButtons;
  Stepper _steps, _speed, _release;
  std::array<TextButton, 4> _rowButtons;
  TextButton _loop, _once;
  TextButton _enableLayer;
  StepBars _bars;
  TileStrip _tiles{""};
  Rectangle<int> _hint;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WavePage)
};

//==============================================================================
// レイヤーの「フィルター」: 明るさ（Cutoff の行を一定に。パッチへ書く）・種類・レゾナンス
class LayerFilterPanel : public BaseComponent {
 public:
  static constexpr int ROWS = 3;  // 明るさ・種類・クセ
  LayerFilterPanel(PluginProcessor& p, int layer);
  void resized() override;
  TextSlider& brightness() { return _brightness; }
  // 明るさを変える（first で Undo の 1 操作を始める）
  void setBrightness(int value, bool first);
  std::function<void(const String&)> onStatus;

 private:
  void updateState() override;

  Patch::State& _patch;
  int _layer;
  TextSlider _brightness;
  TextSelector _type;
  TextSlider _resonance;
  bool _newGesture = false;
  bool _dragging = false;
};

class LayerPage : public Component {
 public:
  LayerPage(PluginProcessor& p, Places& places);
  LayerFilterPanel& filter(int layer) { return *_filters[(size_t)layer]; }
  ParameterListPanel& balance(int layer) { return *_balance[(size_t)layer]; }
  std::function<void(const String&)> onStatus;
  void resized() override;
  void paint(Graphics& g) override;

 private:
  std::array<std::unique_ptr<ParameterListPanel>, Patch::LAYER_COUNT> _balance;
  std::array<std::unique_ptr<ParameterListPanel>, Patch::LAYER_COUNT> _vibrato;
  std::array<std::unique_ptr<LayerFilterPanel>, Patch::LAYER_COUNT> _filters;
  std::array<Rectangle<int>, Patch::LAYER_COUNT> _titles;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LayerPage)
};

//==============================================================================
class EffectsPage : public Component, private Timer {
 public:
  static constexpr Box BOXES[] = {Box::Circuit, Box::Chorus, Box::Echo, Box::Reverb, Box::Out};
  static constexpr int CARD_COUNT = 5;
  // E4: 上の短い液晶（流れの列と回路モニター）。下は筐体の型キーとつまみのくぼみ
  static constexpr int LCD_HEIGHT = 118;

  EffectsPage(PluginProcessor& p, Places& places);
  ~EffectsPage() override;
  void selectBox(Box box);
  Box currentBox() const { return _box; }
  Rectangle<int> cardBounds(Box box) const;
  // 箱の型のタイル（型の無い箱は nullptr）と、つまみのパネル
  TileStrip* typeStrip(Box box);
  Component& panel(Box box, int index = 0);
  std::function<void(Box)> onBoxChanged;
  // 液晶の場所（このページの座標）と、筐体の部品が始まる高さ。置かなければ上の LCD_HEIGHT が液晶
  void setScreenArea(Rectangle<int> lcd, int shellTop);
  // 型キーとつまみのくぼみは筐体の見た目（ページ自体は液晶の LookAndFeel）
  void setShellLookAndFeel(LookAndFeel* lookAndFeel);

  void resized() override;
  void paint(Graphics& g) override;
  void mouseDown(const MouseEvent& e) override;
  void visibilityChanged() override;

 private:
  static int indexOf(Box box);
  void timerCallback() override { repaint(_lcd); }
  void paintMonitor(Graphics& g, Rectangle<float> area);
  String monitorText() const;

  PluginProcessor& _processor;
  Box _box = Box::Circuit;
  Rectangle<int> _lcd, _cards, _monitor, _typeCaption;
  bool _placed = false;
  int _shellTop = 0;
  std::array<Rectangle<int>, CARD_COUNT> _cardBounds;
  std::array<std::unique_ptr<TileStrip>, CARD_COUNT> _types;
  std::array<std::vector<std::unique_ptr<ParameterListPanel>>, CARD_COUNT> _panels;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsPage)
};

//==============================================================================
class SettingsPage : public Component {
 public:
  SettingsPage(PluginProcessor& p, Places& places);
  TextButton& closeButton() { return _close; }
  std::function<void()> onClose;
  int panelCount() const { return (int)_panels.size(); }
  ParameterListPanel& panel(int index) { return *_panels[(size_t)index]; }
  void resized() override;
  void paint(Graphics& g) override;

 private:
  std::vector<std::unique_ptr<ParameterListPanel>> _panels;
  TextButton _close;
  Rectangle<int> _title;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsPage)
};

}  // namespace sana_gui
