#pragma once
#include "../DSP/SynthParameters.h"
#include "ComponentUtil.hpp"

// .wfm（波形メモリ）ファイルの読み書き。値は 0..15 に丸め、32個を超える分は無視する
String waveformToText(const WaveformMemoryParameters& params);
std::int32_t parseWaveformText(const String& text, WaveformMemoryParameters& params);
bool loadWaveformFile(const File& file, WaveformMemoryParameters& params);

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

  // 見出しを除いた領域と、それを rows 等分した1行の高さ
  Rectangle<int> contentBounds() const { return getLocalBounds().withTrimmedTop((int)sana_gui::HEADER_HEIGHT); }
  std::int32_t rowHeight(float rows) const { return std::int32_t(((float)getHeight() - sana_gui::HEADER_HEIGHT) / rows); }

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

class ChipOscillatorComponent : public BaseComponent {
 public:
  ChipOscillatorComponent(ChipOscillatorParameters* oscParams);
  virtual void resized() override;

 private:
  ChipOscillatorComponent();

  TextSelector waveTypeSelector;
  TextSlider volumeLevelSlider;
  TextSlider attackSlider;
  TextSlider decaySlider;
  TextSlider sustainSlider;
  TextSlider releaseSlider;
  TextSelector colorTypeSelector;
  TextSlider colorDurationSlider;
};

class SweepParametersComponent : public BaseComponent {
 public:
  SweepParametersComponent(SweepParameters* sweepParams);
  virtual void resized() override;

 private:
  SweepParametersComponent();
  void updateState() override;

  SweepParameters* _sweepParamsPtr;

  TextSelector sweepSwitchSelector;
  TextSlider timeSlider;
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

class VoicingParametersComponent : public BaseComponent {
 public:
  VoicingParametersComponent(VoicingParameters* voicingParams);
  virtual void resized() override;

 private:
  VoicingParametersComponent();
  void updateState() override;

  VoicingParameters* _voicingParamsPtr;

  TextSelector voicingTypeSelector;
  TextSlider stepTimeSlider;
};

class OptionsParametersComponent : public BaseComponent {
 public:
  OptionsParametersComponent(OptionsParameters* optionsParams);
  virtual void resized() override;

 private:
  OptionsParametersComponent();

  TextSliderIncDec pitchStandardSlider;
  TextSliderIncDec pitchBendRangeSlider;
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

class WaveformMemoryParametersComponent : public Component,
                                          Button::Listener,
                                          public FileDragAndDropTarget, 
                                          public FileBrowserListener {
 public:
  WaveformMemoryParametersComponent(WaveformMemoryParameters* waveformMemoryParams);
  ~WaveformMemoryParametersComponent() override;

  virtual void paint(Graphics& g) override;
  virtual void resized() override;

 private:
  WaveformMemoryParametersComponent();

  // Button::Listener
  virtual void buttonClicked(Button* button) override;

  // FIleDragAndDropTarget
  virtual bool isInterestedInFileDrag(const StringArray& files) override;
  virtual void filesDropped(const StringArray& files, int x, int y) override;
  virtual void fileDragEnter(const StringArray&, int, int) override {}
  virtual void fileDragMove(const StringArray&, int, int) override {}
  virtual void fileDragExit(const StringArray&) override {}

  // FileBrowserListener
  virtual void fileClicked(const File& file, const MouseEvent& event) override;	
  virtual void selectionChanged() override {}
  virtual void fileDoubleClicked(const File &) override {}	
  virtual void browserRootChanged(const File &file) override;	

  WaveformMemoryParameters* _waveformMemoryParamsPtr;

  std::unique_ptr<FileChooser> fc;

  WaveSampleSliders waveRangeSlider;
  std::unique_ptr<FileBrowserComponent> _fileBrowser;
  TextButton saveButton;
  TextButton loadButton;
  TextButton fileBrowserButton;
  bool isFileBrowserEnabled = false;
  const int BUTTON_HEIGHT = 32;
  const int FILE_BROWSER_WIDTH = 240;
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

class WavePatternsComponent : public BaseComponent {
 public:
  WavePatternsComponent(WavePatternParameters* wavePatternParameters);
  virtual void resized() override;

 private:
  SwitchButton _enableSwitch;
  SwitchButton _loopSwitch;
  TextSlider _stepTimeSlider;
  TextSelector _waveTypeSelectors[4];
  PatternSliders _rangeSliders;
};

// パラメータを上から 1 行ずつ並べるパネル（V3 のページ用）。型に合わせてスライダー・選択欄・スイッチを作る
class ParameterListPanel : public BaseComponent {
 public:
  struct Item {
    RangedAudioParameter* param;
    std::string label;
    std::string unit;
  };

  // rows: 行の高さを決める行数（0 なら項目の数）。パネルの高さが違っても行の高さをそろえるため
  ParameterListPanel(String title, const std::vector<Item>& items, int rows = 0);
  void resized() override;

  int itemCount() const { return (int)_items.size(); }
  ParameterWidget& item(int index) { return *_items[(size_t)index]; }

 private:
  std::vector<std::unique_ptr<ParameterWidget>> _items;
  int _rows;
};
