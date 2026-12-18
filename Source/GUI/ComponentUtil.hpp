#pragma once
#include "JuceHeader.h"
#include "../DSP/SynthParameters.h"
#include "Console.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <vector>

// 各パネル共通の見た目（パラメータパネルとスコープで共有する）
namespace sana_gui {
constexpr float HEADER_HEIGHT = 22.0f;

// 色は panel の LookAndFeel（テーマ）から引く
inline void paintPanelHeader(Graphics& g, const Component& panel, const String& text) {
  const auto bounds = panel.getLocalBounds();
  if (panel.getProperties().contains(TRAY_PROPERTY)) {
    // 筐体のくぼみ（E4 の「回路のつまみ」）: 見出しは太い字で左上に
    console::drawTray(g, bounds.toFloat(), panel, 12.0f);
    g.setFont(shellFont(12.0f));
    g.setColour(colourOf(panel, silkColourId));
    g.drawText(text + panel.getProperties()[TRAY_PROPERTY].toString(), bounds.withHeight((int)HEADER_HEIGHT + SP_M).withTrimmedLeft(SP_L).withTrimmedTop(SP_S),
               Justification::centredLeft, true);
    return;
  }
  {  // 枠の描画
    auto x = 0.0f, y = HEADER_HEIGHT / 2.0f;
    auto width = (float)bounds.getWidth(), height = (float)bounds.getHeight() - y;
    drawPixelFrame(g, Rectangle<float>(x, y, width, height), colourOf(panel, panelOutlineColourId));
  }
  {  // ヘッダー描画（字の幅は切り上げて左右に余白を足す。ぴったりだと最後の字が落ちる）
    g.setFont(dotFont(FONT_PANEL));  // ページの見出し（FONT_PAGE）より小さく
    const float pad = (float)SP_S;
    auto x = (float)SP_M, y = 0.0f;
    auto width = std::ceil(GlyphArrangement::getStringWidth(g.getCurrentFont(), text)) + pad * 2, height = HEADER_HEIGHT;
    width = std::min(width, (float)bounds.getWidth() - x * 2);
    g.setColour(colourOf(panel, backgroundColourId));
    g.fillRect(x, y, width, height);
    g.setColour(colourOf(panel, panelTitleColourId));
    g.drawFittedText(text, Rectangle<float>(x, y, width, height).toNearestInt(), Justification::centred, 1, 0.8f);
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
inline float enabledAlpha(bool enabled) { return enabled ? 1.0f : DISABLED_ALPHA; }

// ラベル・チェック・コンボの左端をそろえる（字の左端 = 部品の左端 + LABEL_INSET）
constexpr int LABEL_INSET = 4;
inline void alignLabel(Label& label) {
  label.setJustificationType(Justification::centredLeft);
  label.setBorderSize(BorderSize<int>(1, LABEL_INSET, 1, 2));
}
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
    if (unit == "Hz") {
      // 1000 Hz 以上は kHz で短く出す（打ち込みは「2.5k」「2500」どちらでも）
      slider.textFromValueFunction = [this](double v) {
        return v >= 1000.0 ? String(v / 1000.0, 1) + " kHz"
                           : String(v, slider.getNumDecimalPlacesToDisplay()) + " Hz";
      };
      slider.valueFromTextFunction = [](const String& text) {
        const double v = text.retainCharacters("0123456789.-").getDoubleValue();
        return text.containsIgnoreCase("k") ? v * 1000.0 : v;
      };
      slider.updateText();
    } else {
      slider.setTextValueSuffix(std::string(" ") + unit);
    }

    if (pivot > 0.0f) {
      slider.setSkewFactorFromMidPoint(pivot);
    }

    label.setText(labelName, dontSendNotification);
    sana_gui::alignLabel(label);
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

  // つまみの形（G24）: 上に名前、真ん中に回すつまみ（上下・左右のドラッグ）、下に値
  void setKnob(bool knob) {
    _knob = knob;
    slider.setSliderStyle(knob ? Slider::RotaryHorizontalVerticalDrag : Slider::LinearHorizontal);
    label.setJustificationType(knob ? Justification::centred : Justification::centredLeft);
    label.setMinimumHorizontalScale(knob ? 0.6f : 0.0f);  // 狭いつまみの名前は字を詰めて収める
    if (!knob) {
      // 横のスライダーに戻す: 値の欄は左、地と枠はテーマの色（Slider の既定の大きさ）
      slider.setTextBoxStyle(Slider::TextBoxLeft, false, 80, 20);
      slider.removeColour(Slider::textBoxBackgroundColourId);
      slider.removeColour(Slider::textBoxOutlineColourId);
    }
    resized();
  }
  bool isKnob() const { return _knob; }

  virtual void resized() override {
    Rectangle<int> bounds = getLocalBounds();
    if (_knob) {
      label.setBounds(bounds.removeFromTop(KNOB_LABEL_HEIGHT));
      slider.setTextBoxStyle(Slider::TextBoxBelow, false, bounds.getWidth(), KNOB_VALUE_HEIGHT);
      // つまみの数値は LCD に直接書いた字に見せる（箱の地と枠は透明）
      slider.setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
      slider.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
      slider.setBounds(bounds);
      return;
    }
    label.setBounds(bounds.removeFromLeft(LABEL_WIDTH).reduced(0, LOCAL_MARGIN));
    slider.setBounds(bounds.reduced(LOCAL_MARGIN));
  }

  virtual void setValue(float val) {
    slider.setValue(val, dontSendNotification);
  }

  virtual float getValue() { return (float)slider.getValue(); }

 private:
  static constexpr int KNOB_LABEL_HEIGHT = 20;
  static constexpr int KNOB_VALUE_HEIGHT = 20;
  TextSlider();
  bool _knob = false;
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
    sana_gui::alignLabel(label);
    label.setEditable(false, false, false);
    addAndMakeVisible(label);
  }

  void syncFromParameter() override { setSelectedItemIndex(_param->getIndex()); }

  virtual void resized() override {
    Rectangle<int> bounds = getLocalBounds();
    label.setBounds(bounds.removeFromLeft(LABEL_WIDTH).reduced(0, LOCAL_MARGIN));
    selector.setBounds(bounds.reduced(LOCAL_MARGIN));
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
    button.setBounds(bounds.reduced(0, LOCAL_MARGIN));  // チェックの左端をラベルの字にそろえる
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
    sana_gui::setButtonRole(button, sana_gui::ButtonRole::Toggle);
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
