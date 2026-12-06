#pragma once
#include "JuceHeader.h"
#include "../DSP/SynthParameters.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <vector>

// 各パネル共通の見た目（パラメータパネルとスコープで共有する）
namespace sana_gui {
constexpr float HEADER_HEIGHT = 24.0f;

// 色は panel の LookAndFeel（テーマ）から引く
inline void paintPanelHeader(Graphics& g, const Component& panel, const String& text) {
  const auto bounds = panel.getLocalBounds();
  {  // 枠の描画
    auto x = 0.0f, y = HEADER_HEIGHT / 2.0f;
    auto width = (float)bounds.getWidth(), height = (float)bounds.getHeight() - y;
    g.setColour(colourOf(panel, panelOutlineColourId));
    g.drawRoundedRectangle(x, y, width, height, 8.0f, 2.0f);
  }
  {  // ヘッダー描画
    g.setFont(Font(FontOptions(24.0f, Font::bold)));
    auto x = 20.f, y = 0.0f;
    // 旧 Font::getStringWidth と同じく整数に丸めた幅を使う（見た目を変えない）
    auto width = (float)roundToInt(GlyphArrangement::getStringWidth(g.getCurrentFont(), text)), height = HEADER_HEIGHT;
    g.setColour(colourOf(panel, backgroundColourId));
    g.fillRect(x, y, width, height);
    g.setColour(colourOf(panel, panelTitleColourId));
    g.drawText(text, Rectangle<float>(x, y, width, height), Justification::centred, false);
  }
}

// GUI からパラメータを書き込む。ホストのオートメーション記録のため beginChangeGesture/endChangeGesture で挟む。
// スライダーのドラッグ中は onDragStart/onDragEnd 側でジェスチャーを張っているので二重に挟まない
template <typename Param, typename Value>
void setParameter(Param* param, Value value, bool alreadyInGesture = false) {
  if (!alreadyInGesture) {
    param->beginChangeGesture();
  }
  *param = value;
  if (!alreadyInGesture) {
    param->endChangeGesture();
  }
}
inline float enabledAlpha(bool enabled) { return enabled ? 1.0f : 0.4f; }
}  // namespace sana_gui

// パラメータと結び付いたウィジェット。GUI 操作は自分でパラメータへ書き込み、
// syncFromParameter() でパラメータ側の値（オートメーション等）を表示へ反映する
class ParameterWidget : public Component {
 public:
  // GUI 操作でパラメータを書き込んだ後に呼ばれる（パネルのレイアウト更新など用）
  std::function<void()> onUserChange;

  virtual void syncFromParameter() = 0;

 protected:
  void notifyUserChange() {
    if (onUserChange) {
      onUserChange();
    }
  }
};

class TextSlider : public ParameterWidget {
  public:
  int LOCAL_MARGIN = 2;
  int LABEL_WIDTH = 60;

  Slider slider;
  Label label;

  TextSlider(std::string labelName, std::string unit, float value, float start,
             float end, float degree = 0.1f, float pivot = 0.0f)
      : slider(Slider::SliderStyle::LinearHorizontal,
               Slider::TextEntryBoxPosition::TextBoxLeft) {
    slider.setRange(start, end, degree);
    slider.setValue(value, dontSendNotification);
    slider.setTextValueSuffix(std::string(" ") + unit);

    if (pivot > 0.0f) {
      slider.setSkewFactorFromMidPoint(pivot);
    }

    label.setText(labelName, dontSendNotification);
    label.setJustificationType(Justification::centred);
    label.setEditable(false, false, false);

    addAndMakeVisible(slider);
    addAndMakeVisible(label);
  }

  TextSlider(std::string labelName, std::string unit,
             AudioParameterFloat *param, float degree = 0.1f, float pivot = 0.0f)
      : TextSlider(labelName, unit, param->get(), param->range.start,
                   param->range.end, degree, pivot) {
    attachGesture(param);
    bindParameter(param);
  }
  TextSlider(std::string labelName, std::string unit, AudioParameterInt *param)
      : TextSlider(labelName, unit, (float)param->get(), (float)param->getRange().getStart(),
                   (float)param->getRange().getEnd(), 1.0f) {
    attachGesture(param);
    bindParameter(param);
  }

  // ドラッグ（IncDec ボタン操作を含む）の間はホストにジェスチャー中であることを伝える
  void attachGesture(AudioProcessorParameter *param) {
    slider.onDragStart = [this, param] {
      _dragging = true;
      param->beginChangeGesture();
    };
    slider.onDragEnd = [this, param] {
      param->endChangeGesture();
      _dragging = false;
    };
  }

  // スライダー操作でパラメータへ書き込み、同期時はパラメータの値を表示する
  template <typename Param>
  void bindParameter(Param *param) {
    slider.onValueChange = [this, param] {
      sana_gui::setParameter(param, (decltype(param->get()))getValue(), isDragging());
      notifyUserChange();
    };
    _sync = [this, param] { setValue((float)param->get()); };
  }

  void syncFromParameter() override {
    if (_sync) {
      _sync();
    }
  }

  bool isDragging() const { return _dragging; }

  virtual void setAlpha(float alpha) {
    slider.setAlpha(alpha);
    label.setAlpha(alpha);
  }

  virtual void resized() override {
    Rectangle<int> bounds = getLocalBounds();
    label.setBounds(bounds.removeFromLeft(LABEL_WIDTH).reduced(LOCAL_MARGIN));
    slider.setBounds(bounds.reduced(LOCAL_MARGIN));
  }

  virtual void setValue(float val) {
    slider.setValue(val, dontSendNotification);
  }

  virtual float getValue() { return (float)slider.getValue(); }

 private:
  TextSlider();
  bool _dragging = false;
  std::function<void()> _sync;
};

class TextSliderIncDec : public TextSlider {
 public:
  TextSliderIncDec(std::string labelName, std::string unit, int value,
                   int start, int end)
      : TextSlider(labelName, unit, (float)value, (float)start, (float)end, 1.0f) {
    slider.setSliderStyle(Slider::SliderStyle::IncDecButtons);
  }

  // IncDec はクリックごとに setParameter 側でジェスチャーを張る（ドラッグジェスチャーは付けない）
  TextSliderIncDec(std::string labelName, std::string unit, AudioParameterInt *param)
      : TextSliderIncDec(labelName, unit, param->get(),
                         param->getRange().getStart(),
                         param->getRange().getEnd()) {
    bindParameter(param);
  }

 private:
  TextSliderIncDec();
};

class TextSelector : public ParameterWidget {
 public:
  int LOCAL_MARGIN = 2;
  int LABEL_WIDTH = 60;

  ComboBox selector;
  Label label;

  TextSelector(std::string labelName, AudioParameterChoice *param)
      : selector(labelName), _param(param) {
    selector.addItemList(param->getAllValueStrings(), 1);
    selector.setSelectedItemIndex(param->getIndex(), dontSendNotification);
    selector.setJustificationType(Justification::centred);
    selector.onChange = [this] {
      sana_gui::setParameter(_param, getSelectedItemIndex());
      notifyUserChange();
    };
    addAndMakeVisible(selector);

    label.setText(labelName, dontSendNotification);
    label.setJustificationType(Justification::centred);
    label.setEditable(false, false, false);
    addAndMakeVisible(label);
  }

  void syncFromParameter() override { setSelectedItemIndex(_param->getIndex()); }

  virtual void resized() override {
    Rectangle<int> bounds = getLocalBounds();
    label.setBounds(bounds.removeFromLeft(LABEL_WIDTH).reduced(LOCAL_MARGIN));
    selector.setBounds(bounds.reduced(LOCAL_MARGIN * 2));
  }

  virtual int getSelectedItemIndex() {
    return selector.getSelectedItemIndex();
  }

  virtual void setSelectedItemIndex(int index) {
    selector.setSelectedItemIndex(index, dontSendNotification);
  }

  void removeLabel() {
    this->LABEL_WIDTH = 0;
    this->LOCAL_MARGIN = 0;
  }

 private:
  TextSelector();
  AudioParameterChoice *_param;
};

class SwitchButton : public ParameterWidget {
 public:
  const std::int32_t LOCAL_MARGIN = 2;
  const std::int32_t LABEL_WIDTH = 60;

  ToggleButton button;

  SwitchButton(std::string label, AudioParameterBool *param) : _param(param) {
    button.setButtonText(label);
    button.setToggleState(param->get(), dontSendNotification);
    button.onClick = [this] {
      sana_gui::setParameter(_param, getToggleState());
      notifyUserChange();
    };
    addAndMakeVisible(button);
  }

  void syncFromParameter() override { setToggleState(_param->get()); }

  virtual void resized() override {
    Rectangle<int> bounds = getLocalBounds();
    bounds.removeFromLeft((int)(LABEL_WIDTH * 0.2));
    button.setBounds(bounds.reduced(LOCAL_MARGIN));
  }

  virtual void setToggleState(bool flag) {
    button.setToggleState(flag, dontSendNotification);
  }

  virtual bool getToggleState() { return button.getToggleState(); }

 private:
  SwitchButton();
  AudioParameterBool *_param;
};

class PageButton : public Component {
 public:
  const int LOCAL_MARGIN = 2;
  const int LABEL_WIDTH = 60;

  TextButton button;

  PageButton(std::string labelName, Button::Listener *listener)
      : button(labelName) {
    button.addListener(listener);
    updateColours();
    button.setToggleState(true, NotificationType::dontSendNotification);

    addAndMakeVisible(button);
  }
  virtual void resized() override {
    Rectangle<int> bounds = getLocalBounds();
    button.setBounds(bounds.reduced(LOCAL_MARGIN));
  }

  virtual void setToggleState(bool flag) {
    button.setToggleState(flag, NotificationType::dontSendNotification);
  }

  void lookAndFeelChanged() override { updateColours(); }
  void parentHierarchyChanged() override { updateColours(); }

 private:
  PageButton();

  // ページボタンだけはテーマのページ色で塗る（文字色は LookAndFeel のまま）
  void updateColours() {
    button.setColour(TextButton::ColourIds::buttonColourId, sana_gui::colourOf(*this, sana_gui::pageButtonColourId));
    button.setColour(TextButton::ColourIds::buttonOnColourId,
                     sana_gui::colourOf(*this, sana_gui::pageButtonOnColourId));
  }
};

// 縦棒をマウスでなぞって値を入力するステップ入力UIの共通実装。
// 値の書き込みはマウス操作時のみ行い、paint() は描画だけに専念する。
class StepSliders : public Component, private juce::Timer {
 public:
  StepSliders(std::int32_t numSteps, std::int32_t numLevels, std::int32_t gridColumns,
              std::int32_t gridRows)
      : _numSteps(numSteps),
        _numLevels(numLevels),
        _gridColumns(gridColumns),
        _gridRows(gridRows),
        _values((size_t)numSteps, 0) {
    startTimerHz(10);
  }

  virtual void paint(Graphics& g) override {
    const auto width = (float)getWidth();
    const auto height = (float)getHeight();

    // Draw Scale Line
    g.setColour(sana_gui::colourOf(*this, sana_gui::gridColourId));
    for (auto i = 0; i <= _gridRows; ++i) {
      const float p_y = height / (float)_gridRows * (float)i;
      g.drawLine(Line<float>(0.0f, p_y, width, p_y), 1.0f);
    }
    for (auto i = 0; i <= _gridColumns; ++i) {
      const float p_x = width / (float)_gridColumns * (float)i;
      g.drawLine(Line<float>(p_x, 0.0f, p_x, height), 1.0f);
    }

    // Draw Slider
    const auto barWidth = width / (float)_numSteps;
    const auto accent = sana_gui::colourOf(*this, sana_gui::accentColourId);
    for (auto i = 0; i < _numSteps; ++i) {
      const auto barHeight = height * ((float)_values[(size_t)i] + 1.0f) / (float)_numLevels;
      Rectangle<float> area((float)i * barWidth, height - barHeight, barWidth, barHeight);
      const float saturateRate = ((float)i + (float)_numSteps / 2.f) / ((float)_numSteps + (float)_numSteps / 2.f);
      g.setColour(accent.withSaturation(accent.getSaturation() * saturateRate));
      g.fillRect(area.reduced(0.5f));
    }
  }

  // 座標から (ステップ, 値) を求める。テストからも使えるよう public
  static std::pair<std::int32_t, std::int32_t> positionToStep(Point<float> pos, float width,
                                                              float height, std::int32_t numSteps,
                                                              std::int32_t numLevels) {
    if (width <= 0.0f || height <= 0.0f) {
      return {0, 0};
    }
    auto index = (std::int32_t)std::floor(pos.x * (float)numSteps / width);
    index = jlimit(0, numSteps - 1, index);
    auto value = (numLevels - 1) - (std::int32_t)std::floor(pos.y * (float)numLevels / height);
    value = jlimit(0, numLevels - 1, value);
    return {index, value};
  }

 protected:
  virtual std::int32_t readParam(std::int32_t index) = 0;
  virtual void writeParam(std::int32_t index, std::int32_t value) = 0;

 private:
  virtual void timerCallback() override {
    bool changed = false;
    for (auto i = 0; i < _numSteps; ++i) {
      const auto v = readParam(i);
      if (_values[(size_t)i] != v) {
        _values[(size_t)i] = v;
        changed = true;
      }
    }
    if (changed) {
      repaint();
    }
  }

  void applyPosition(Point<float> pos) {
    const auto step = positionToStep(pos, (float)getWidth(), (float)getHeight(), _numSteps, _numLevels);
    if (_values[(size_t)step.first] != step.second) {
      _values[(size_t)step.first] = step.second;
      writeParam(step.first, step.second);
      repaint();
    }
  }

  // ドラッグが速いと途中のステップを飛ばすので、前回位置との間を補間して書き込む
  void applyStroke(Point<float> from, Point<float> to) {
    const auto stepWidth = (float)getWidth() / (float)_numSteps;
    const auto distance = std::abs(to.x - from.x);
    const auto count = std::max(1, (int)std::ceil(distance / std::max(1.0f, stepWidth * 0.5f)));
    for (auto i = 1; i <= count; ++i) {
      applyPosition(from + (to - from) * ((float)i / (float)count));
    }
  }

  virtual void mouseDown(const MouseEvent& e) override {
    _lastPosition = e.position;
    applyPosition(e.position);
  }

  virtual void mouseDrag(const MouseEvent& e) override {
    applyStroke(_lastPosition, e.position);
    _lastPosition = e.position;
  }

  const std::int32_t _numSteps;
  const std::int32_t _numLevels;
  const std::int32_t _gridColumns;
  const std::int32_t _gridRows;
  std::vector<std::int32_t> _values;
  Point<float> _lastPosition;
};

class WaveSampleSliders : public StepSliders {
 public:
  WaveSampleSliders(WaveformMemoryParameters* waveformMemoryParams)
      : StepSliders(WAVESAMPLE_LENGTH, 16, 8, 4),
        _waveformMemoryParamsPtr(waveformMemoryParams) {}

 protected:
  virtual std::int32_t readParam(std::int32_t index) override {
    return _waveformMemoryParamsPtr->WaveSamplesArray[index]->get();
  }
  virtual void writeParam(std::int32_t index, std::int32_t value) override {
    sana_gui::setParameter(_waveformMemoryParamsPtr->WaveSamplesArray[index], value);
  }

 private:
  WaveformMemoryParameters* _waveformMemoryParamsPtr;
};

class PatternSliders : public StepSliders {
 public:
  PatternSliders(WavePatternParameters* wavePatternParameters)
      : StepSliders(WAVEPATTERN_LENGTH, WAVEPATTERN_TYPES, WAVEPATTERN_LENGTH, WAVEPATTERN_TYPES),
        _wavePatternParameters(wavePatternParameters) {}

 protected:
  virtual std::int32_t readParam(std::int32_t index) override {
    return _wavePatternParameters->WavePatternArray[index]->get();
  }
  virtual void writeParam(std::int32_t index, std::int32_t value) override {
    sana_gui::setParameter(_wavePatternParameters->WavePatternArray[index], value);
  }

 private:
  WavePatternParameters* _wavePatternParameters;
};
