#pragma once
#include "../DSP/SynthParameters.h"
#include "ComponentUtil.hpp"

// パラメータパネルの共通部分: 見出しの描画、登録ウィジェットの定期同期、行レイアウト補助
class BaseComponent : public Component, private juce::Timer {
 public:
  explicit BaseComponent(String title) : _title(std::move(title)) { startTimerHz(5); }

  // 非表示のパネル（別ページ）はポーリングを止め、表示された瞬間に最新値へ同期する
  void visibilityChanged() override {
    if (isVisible()) {
      timerCallback();
      startTimerHz(5);
    } else {
      stopTimer();
    }
  }

  void paint(Graphics& g) override { sana_gui::paintPanelHeader(g, *this, _title); }

 protected:
  // 表示してから、定期同期の対象に登録する
  void addParameterWidget(ParameterWidget& widget) {
    addAndMakeVisible(widget);
    _widgets.push_back(&widget);
  }

  // 同期の後に呼ばれる。パラメータに応じた見た目（有効/無効の透明度など）を更新する
  virtual void updateState() {}

  // 見出しと枠の内側を除いた領域。行はどのパネルも ROW_H で上から詰める
  Rectangle<int> contentBounds() const {
    return getLocalBounds().withTrimmedTop((int)sana_gui::HEADER_HEIGHT).reduced(sana_gui::SP_S, 0);
  }
  static constexpr std::int32_t rowHeight() { return sana_gui::ROW_H; }

 public:
  // rows 行を並べたパネルの高さ（見出し + 行 + 下の余白）
  static constexpr int heightFor(int rows) { return (int)sana_gui::HEADER_HEIGHT + rows * sana_gui::ROW_H + sana_gui::SP_M; }

 private:
  void timerCallback() override {
    for (auto* widget : _widgets) {
      widget->syncFromParameter();
    }
    updateState();
  }

  String _title;
  std::vector<ParameterWidget*> _widgets;
};

class VibratoParametersComponent : public BaseComponent {
 public:
  VibratoParametersComponent(VibratoParameters* vibratoParams);
  virtual void resized() override;

 private:
  VibratoParametersComponent();
  void updateState() override;

  VibratoParameters* _vibratoParamsPtr;

  SwitchButton enableSwitch;
  SwitchButton attackDeleySwitch;
  TextSlider amountSlider;
  TextSlider speedSlider;
  TextSlider attackDeleyTimeSlider;
};

class MidiEchoParametersComponent : public BaseComponent {
 public:
  MidiEchoParametersComponent(MidiEchoParameters* midiEchoParams);
  virtual void resized() override;

 private:
  MidiEchoParametersComponent();
  void updateState() override;

  MidiEchoParameters* _midiEchoParamsPtr;

  SwitchButton enableButton;
  TextSlider durationSlider;
  TextSlider repeatSlider;
  TextSlider volumeOffsetSlider;
};

class FilterParametersComponent : public BaseComponent {
 public:
  FilterParametersComponent(FilterParameters* filterParams);
  virtual void resized() override;

 private:
  FilterParametersComponent();
  void updateState() override;

  FilterParameters* _filterParamsPtr;

  SwitchButton hiCutSwitch;
  SwitchButton lowCutSwitch;

  TextSlider hicutFreqSlider;
  TextSlider lowcutFreqSlider;
};

// パラメータを上から 1 行ずつ並べるパネル（V3 のページ用）。型に合わせてスライダー・選択欄・スイッチを作る
class ParameterListPanel : public BaseComponent {
 public:
  struct Item {
    RangedAudioParameter* param;
    std::string label;
    std::string unit;
  };

  ParameterListPanel(String title, const std::vector<Item>& items);
  void resized() override;
  // 今出している項目がちょうど入る高さ
  int preferredHeight() const;
  // スライダーをつまみにする（G24）。スイッチと選択欄は上に 1 行ずつ、つまみはその下に KNOB_COLUMNS 個ずつ並べる
  // columns / height で 1 行の数とつまみの高さを変えられる。sideWidth > 0 なら行は左の幅 sideWidth に積み、
  // つまみはその右に並べる（縦の狭い画面用、G26）
  void setKnobs(bool knobs, int columns = sana_gui::KNOB_COLUMNS, int height = sana_gui::KNOB_H, int sideWidth = 0);
  bool hasKnobs() const { return _knobs; }

  int itemCount() const { return (int)_items.size(); }
  ParameterWidget& item(int index) { return *_items[(size_t)index]; }

  // 先頭の basic 個だけいつも出し、残りは「▸ More」で開いたときだけ出す（既定は全部いつも出す）
  void setBasicCount(int basic);
  void setExpanded(bool expanded);
  bool hasMore() const { return _basic < itemCount(); }
  int shownCount() const { return _expanded ? itemCount() : _basic; }
  // ラベルの幅（日本語の長い名前用）
  void setLabelWidth(int width);
  // 項目 index が効くのは condition() が true のときだけ（そうでなければ暗くする）
  void setCondition(int index, std::function<bool()> condition);
  // 項目 index が今効いているか（暗くしていないか）
  bool itemActive(int index) const;
  // スイッチで切れている項目と条件に合わない項目を暗くする（先頭のスイッチは残り全部、途中のスイッチはすぐ下の 1 項目）
  void updateState() override;

 private:
  void updateShown();

  std::vector<std::unique_ptr<ParameterWidget>> _items;
  std::vector<std::function<bool()>> _conditions;
  std::vector<bool> _active;
  int _basic = 0;
  bool _expanded = false;
  bool _knobs = false;
  int _knobColumns = sana_gui::KNOB_COLUMNS;
  int _knobHeight = sana_gui::KNOB_H;
  int _sideWidth = 0;
};
