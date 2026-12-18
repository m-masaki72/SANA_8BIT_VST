#include "ParametersComponent.h"

namespace {
const float MIN_DELTA = 0.0001f;
}  // namespace

VibratoParametersComponent::VibratoParametersComponent(VibratoParameters* vibratoParams)
    : BaseComponent("VIBRATO"),
      _vibratoParamsPtr(vibratoParams),
      enableSwitch("On", vibratoParams->VibratoEnable),
      attackDeleySwitch("Attack-Deley-Switch", vibratoParams->VibratoAttackDeleySwitch),
      amountSlider("Depth", "Half tone(s)", vibratoParams->VibratoAmount, MIN_DELTA, 2.0f),
      speedSlider("Speed", "Hz", vibratoParams->VibratoSpeed, MIN_DELTA, 10.0f),
      attackDeleyTimeSlider("Attack", "sec", vibratoParams->VibratoAttackTime, 0.001f, 2.0f) {
  addParameterWidget(enableSwitch);
  addParameterWidget(attackDeleySwitch);
  addParameterWidget(amountSlider);
  addParameterWidget(speedSlider);
  addParameterWidget(attackDeleyTimeSlider);
  enableSwitch.onUserChange = [this] { resized(); };
  attackDeleySwitch.onUserChange = [this] { resized(); };

  // 切り替えSwitchのカスタマイズ
  attackDeleySwitch.button.setButtonText("Attack / Delay");
}

void VibratoParametersComponent::resized() {
  const auto compHeight = rowHeight();
  auto bounds = contentBounds();

  updateState();
  {
    auto b = bounds.removeFromTop(compHeight);
    enableSwitch.setBounds(b.removeFromLeft((int)((float)b.getWidth() * 0.3f)));
    attackDeleySwitch.setBounds(b);
  }
  amountSlider.setBounds(bounds.removeFromTop(compHeight));
  speedSlider.setBounds(bounds.removeFromTop(compHeight));
  attackDeleyTimeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void VibratoParametersComponent::updateState() {
  const float alpha = sana_gui::enabledAlpha(_vibratoParamsPtr->VibratoEnable->get());
  amountSlider.setAlpha(alpha);
  speedSlider.setAlpha(alpha);
  attackDeleyTimeSlider.setAlpha(alpha);

  //切り替えスイッチ処理
  const auto labelText = _vibratoParamsPtr->VibratoAttackDeleySwitch->get() ? "Attack" : "Delay";
  attackDeleyTimeSlider.label.setText(labelText, dontSendNotification);
}

MidiEchoParametersComponent::MidiEchoParametersComponent(MidiEchoParameters* midiEchoParams)
    : BaseComponent("MIDI ECHO"),
      _midiEchoParamsPtr(midiEchoParams),
      enableButton("ON", midiEchoParams->IsEchoEnable),
      durationSlider("Duration", "sec", midiEchoParams->EchoDuration, 0.01f, 0.5f),
      repeatSlider("Repeat", "", midiEchoParams->EchoRepeat),
      volumeOffsetSlider("Vol Offset", "%", midiEchoParams->VolumeOffset, 0.1f, 100.0f) {
  addParameterWidget(enableButton);
  addParameterWidget(durationSlider);
  addParameterWidget(repeatSlider);
  addParameterWidget(volumeOffsetSlider);
  enableButton.onUserChange = [this] { resized(); };
}

void MidiEchoParametersComponent::resized() {
  const auto compHeight = rowHeight();
  auto bounds = contentBounds();

  updateState();
  enableButton.setBounds(bounds.removeFromTop(compHeight));
  durationSlider.setBounds(bounds.removeFromTop(compHeight));
  repeatSlider.setBounds(bounds.removeFromTop(compHeight));
  volumeOffsetSlider.setBounds(bounds.removeFromTop(compHeight));
}

void MidiEchoParametersComponent::updateState() {
  const float alpha = sana_gui::enabledAlpha(_midiEchoParamsPtr->IsEchoEnable->get());
  durationSlider.setAlpha(alpha);
  repeatSlider.setAlpha(alpha);
  volumeOffsetSlider.setAlpha(alpha);
}

FilterParametersComponent::FilterParametersComponent(FilterParameters* filterParams)
    : BaseComponent("FILTER"),
      _filterParamsPtr(filterParams),
      hiCutSwitch("HiCut: ON / OFF", filterParams->HicutEnable),
      lowCutSwitch("LowCut: ON / OFF", filterParams->LowcutEnable),
      hicutFreqSlider("hicut", "Hz", filterParams->HicutFreq, 0.1f, 2000.0f),
      lowcutFreqSlider("lowcut", "Hz", filterParams->LowcutFreq, 0.1f, 2000.0f) {
  addParameterWidget(hiCutSwitch);
  addParameterWidget(lowCutSwitch);
  addParameterWidget(hicutFreqSlider);
  addParameterWidget(lowcutFreqSlider);
  hiCutSwitch.onUserChange = [this] { resized(); };
  lowCutSwitch.onUserChange = [this] { resized(); };
}

void FilterParametersComponent::resized() {
  const auto compHeight = rowHeight();
  auto bounds = contentBounds();

  updateState();
  hiCutSwitch.setBounds(bounds.removeFromTop(compHeight));
  hicutFreqSlider.setBounds(bounds.removeFromTop(compHeight));
  lowCutSwitch.setBounds(bounds.removeFromTop(compHeight));
  lowcutFreqSlider.setBounds(bounds.removeFromTop(compHeight));
}

void FilterParametersComponent::updateState() {
  hicutFreqSlider.setAlpha(sana_gui::enabledAlpha(_filterParamsPtr->HicutEnable->get()));
  lowcutFreqSlider.setAlpha(sana_gui::enabledAlpha(_filterParamsPtr->LowcutEnable->get()));
}

ParameterListPanel::ParameterListPanel(String title, const std::vector<Item>& items)
    : BaseComponent(std::move(title)) {
  for (const auto& item : items) {
    std::unique_ptr<ParameterWidget> widget;
    if (auto* f = dynamic_cast<AudioParameterFloat*>(item.param)) {
      widget = std::make_unique<TextSlider>(item.label, item.unit, f);
    } else if (auto* i = dynamic_cast<AudioParameterInt*>(item.param)) {
      widget = std::make_unique<TextSlider>(item.label, item.unit, i);
    } else if (auto* c = dynamic_cast<AudioParameterChoice*>(item.param)) {
      widget = std::make_unique<TextSelector>(item.label, c);
    } else if (auto* b = dynamic_cast<AudioParameterBool*>(item.param)) {
      widget = std::make_unique<SwitchButton>(item.label, b);
    }
    jassert(widget != nullptr);
    if (widget != nullptr) {
      addParameterWidget(*widget);
      _items.push_back(std::move(widget));
    }
  }
  _basic = itemCount();
  _conditions.resize(_items.size());
  _active.assign(_items.size(), true);
}

void ParameterListPanel::setCondition(int index, std::function<bool()> condition) {
  if (index >= 0 && index < itemCount()) {
    _conditions[(size_t)index] = std::move(condition);
    updateState();
  }
}

bool ParameterListPanel::itemActive(int index) const {
  return index >= 0 && index < itemCount() && _active[(size_t)index];
}

void ParameterListPanel::setBasicCount(int basic) {
  _basic = jlimit(0, itemCount(), basic);
  updateShown();
}

void ParameterListPanel::setExpanded(bool expanded) {
  _expanded = expanded;
  updateShown();
}

void ParameterListPanel::updateShown() {
  for (int i = 0; i < itemCount(); ++i) {
    _items[(size_t)i]->setVisible(i < shownCount());
  }
  resized();
}

namespace {
bool isKnob(ParameterWidget& widget) {
  auto* slider = dynamic_cast<TextSlider*>(&widget);
  return slider != nullptr && slider->isKnob();
}
}  // namespace

void ParameterListPanel::setKnobs(bool knobs, int columns, int height, int sideWidth) {
  _sideWidth = std::max(sideWidth, 0);
  _knobs = knobs;
  _knobColumns = std::max(columns, 1);
  _knobHeight = height;
  for (auto& item : _items) {
    // 押して増減する数（IncDec）はつまみにしない
    auto* slider = dynamic_cast<TextSlider*>(item.get());
    if (slider != nullptr && dynamic_cast<TextSliderIncDec*>(item.get()) == nullptr) {
      slider->setKnob(knobs);
    }
  }
  resized();
}

int ParameterListPanel::preferredHeight() const {
  int rows = 0, knobs = 0;
  for (int i = 0; i < shownCount(); ++i) {
    (isKnob(*_items[(size_t)i]) ? knobs : rows) += 1;
  }
  const int knobRows = (knobs + _knobColumns - 1) / _knobColumns;
  if (_sideWidth > 0 && rows > 0 && knobs > 0) {
    return heightFor(0) + std::max(rows * rowHeight(), knobRows * _knobHeight);
  }
  return heightFor(rows) + knobRows * _knobHeight;
}

void ParameterListPanel::resized() {
  const auto compHeight = rowHeight();
  auto bounds = contentBounds();
  // 行（スイッチ・選択欄・スライダー）を上から、つまみはその下に格子で
  std::vector<ParameterWidget*> knobs, rows;
  for (int i = 0; i < shownCount(); ++i) {
    auto& item = *_items[(size_t)i];
    (isKnob(item) ? knobs : rows).push_back(&item);
  }
  const bool beside = _sideWidth > 0 && !rows.empty() && !knobs.empty();
  auto rowArea = beside ? bounds.removeFromLeft(_sideWidth) : bounds;
  for (auto* row : rows) {
    row->setBounds(rowArea.removeFromTop(compHeight));
  }
  if (knobs.empty()) {
    return;
  }
  if (!beside) {
    bounds = rowArea.withTrimmedTop(sana_gui::SP_S);
  }
  const int width = bounds.getWidth() / _knobColumns;
  for (size_t i = 0; i < knobs.size(); i += (size_t)_knobColumns) {
    auto row = bounds.removeFromTop(_knobHeight);
    for (size_t j = i; j < std::min(knobs.size(), i + (size_t)_knobColumns); ++j) {
      knobs[j]->setBounds(row.removeFromLeft(width).reduced(sana_gui::SP_S, 0));
    }
  }
}

void ParameterListPanel::updateState() {
  bool panelOn = true;
  bool nextOn = true;
  for (size_t i = 0; i < _items.size(); ++i) {
    auto* sw = dynamic_cast<SwitchButton*>(_items[i].get());
    const bool on = (i == 0 || (panelOn && nextOn)) && (_conditions[i] == nullptr || _conditions[i]());
    _active[i] = on;
    _items[i]->setAlpha(sana_gui::enabledAlpha(on));
    nextOn = true;
    if (sw != nullptr) {
      if (i == 0) {
        panelOn = sw->getToggleState();
      } else {
        nextOn = sw->getToggleState();
      }
    }
  }
}

void ParameterListPanel::setLabelWidth(int width) {
  for (auto& item : _items) {
    if (auto* slider = dynamic_cast<TextSlider*>(item.get())) {
      slider->LABEL_WIDTH = width;
    } else if (auto* selector = dynamic_cast<TextSelector*>(item.get())) {
      selector->LABEL_WIDTH = width;
    }
    item->resized();
  }
}
