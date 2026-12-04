#include "ParametersComponent.h"

namespace {
const Colour PANEL_COLOUR() { return Colours::cornsilk; }
const Colour HEADER_COLOUR() { return Colours::darkorange; }
const Colour FONT_COLOUR() { return Colours::black; }
const Colour TEXT_COLOUR() { return Colours::white; }
const Colour BACKGROUND_COLOUR() { return Colour(60,14,60); }

const float MIN_DELTA = 0.0001f;

const float HEADER_HEIGHT = 24.0f;
const std::int32_t LOCAL_MARGIN = 2;

static File preFilePath = File::getSpecialLocation(File::currentApplicationFile);
}  // namespace

static File getPreFileDirectory(File* file) {
  if (file->isDirectory()) {
    return *file;
  } else {
    return file->getParentDirectory();
  }
}

static void paintHeader(Graphics& g, Rectangle<int> bounds, std::string text) {
  sana_gui::paintPanelHeader(g, bounds, text);
}

String waveformToText(const WaveformMemoryParameters& params) {
  String text;
  for (auto i = 0; i < WAVESAMPLE_LENGTH; ++i) {
    text << params.WaveSamplesArray[i]->get() << " ";
  }
  return text;
}

std::int32_t parseWaveformText(const String& text, WaveformMemoryParameters& params) {
  auto tokens = StringArray::fromTokens(text, " \t\r\n,", "");
  tokens.removeEmptyStrings();
  const auto count = std::min(tokens.size(), (int)WAVESAMPLE_LENGTH);
  for (auto i = 0; i < count; ++i) {
    sana_gui::setParameter(params.WaveSamplesArray[i], jlimit(0, 15, tokens[i].getIntValue()));
  }
  return count;
}

bool loadWaveformFile(const File& file, WaveformMemoryParameters& params) {
  if (!file.existsAsFile() || !file.hasFileExtension("wfm")) {
    return false;
  }
  return parseWaveformText(file.loadFileAsString(), params) > 0;
}

static void saveWaveFile(WaveformMemoryParameters* _waveformMemoryParamsPtr, std::unique_ptr<FileChooser>& fc) {
  fc = std::make_unique<FileChooser>("Save File As", preFilePath, "*.wfm");
  fc->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles,
    [_waveformMemoryParamsPtr] (const FileChooser& chooser) {
      const auto result = chooser.getResult();
      if (result == File()) {
        return;
      }
      result.replaceWithText(waveformToText(*_waveformMemoryParamsPtr));
      preFilePath = result;
    }
  );
}

static void loadWaveFile(WaveformMemoryParameters* _waveformMemoryParamsPtr, std::unique_ptr<FileChooser>& fc) {
  fc = std::make_unique<FileChooser>("Load File From", preFilePath, "*.wfm");
  fc->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
    [_waveformMemoryParamsPtr] (const FileChooser& chooser) {
      const auto result = chooser.getResult();
      if (result == File()) {
        return;
      }
      loadWaveformFile(result, *_waveformMemoryParamsPtr);
      preFilePath = result;
    }
  );
}

ChipOscillatorComponent::ChipOscillatorComponent(ChipOscillatorParameters* oscParams)
    : _oscParamsPtr(oscParams),
      waveTypeSelector("Wave", _oscParamsPtr->OscWaveType, this),
      volumeLevelSlider("Volume", "dB", _oscParamsPtr->VolumeLevel, this, 0.01f),
      attackSlider("Attack", "sec", _oscParamsPtr->Attack, this, MIN_DELTA, 1.0f),
      decaySlider("Decay", "sec", _oscParamsPtr->Decay, this, MIN_DELTA, 1.0f),
      sustainSlider("Sustain", "", _oscParamsPtr->Sustain, this, MIN_DELTA),
      releaseSlider("Release", "sec", _oscParamsPtr->Release, this, MIN_DELTA, 1.0f),
      colorTypeSelector("Color", _oscParamsPtr->ColorType, this),
      colorDurationSlider("Duration", "sec", _oscParamsPtr->ColorDuration, this, MIN_DELTA, 0.2f) {
  addAndMakeVisible(waveTypeSelector);
  addAndMakeVisible(volumeLevelSlider);
  addAndMakeVisible(attackSlider);
  addAndMakeVisible(decaySlider);
  addAndMakeVisible(sustainSlider);
  addAndMakeVisible(releaseSlider);
  addAndMakeVisible(colorTypeSelector);
  addAndMakeVisible(colorDurationSlider);

  colorDurationSlider.LABEL_WIDTH = 0.f;
}

void ChipOscillatorComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "OSCILLATOR");
}

void ChipOscillatorComponent::resized() {
  float rowSize = 7.0f;
  auto compHeight = ((getHeight() - HEADER_HEIGHT) / rowSize);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  waveTypeSelector.setBounds(bounds.removeFromTop(compHeight));
  volumeLevelSlider.setBounds(bounds.removeFromTop(compHeight));
  attackSlider.setBounds(bounds.removeFromTop(compHeight));
  decaySlider.setBounds(bounds.removeFromTop(compHeight));
  sustainSlider.setBounds(bounds.removeFromTop(compHeight));
  releaseSlider.setBounds(bounds.removeFromTop(compHeight));
  {
    auto area = bounds.removeFromTop(compHeight);
    auto width = area.getWidth() / 2.0f;
    colorTypeSelector.setBounds(area.removeFromLeft(width));
    colorDurationSlider.setBounds(area);
  }
}

void ChipOscillatorComponent::timerCallback() {
  waveTypeSelector.setSelectedItemIndex(_oscParamsPtr->OscWaveType->getIndex());
  volumeLevelSlider.setValue(_oscParamsPtr->VolumeLevel->get());
  attackSlider.setValue(_oscParamsPtr->Attack->get());
  decaySlider.setValue(_oscParamsPtr->Decay->get());
  sustainSlider.setValue(_oscParamsPtr->Sustain->get());
  releaseSlider.setValue(_oscParamsPtr->Release->get());
  colorTypeSelector.setSelectedItemIndex(_oscParamsPtr->ColorType->getIndex());
  colorDurationSlider.setValue(_oscParamsPtr->ColorDuration->get());
}

void ChipOscillatorComponent::sliderValueChanged(Slider* slider) {
  if (slider == &volumeLevelSlider.slider) {
    sana_gui::setParameter(_oscParamsPtr->VolumeLevel, (float)volumeLevelSlider.getValue(), volumeLevelSlider.isDragging());
  } else if (slider == &attackSlider.slider) {
    sana_gui::setParameter(_oscParamsPtr->Attack, (float)attackSlider.getValue(), attackSlider.isDragging());
  } else if (slider == &decaySlider.slider) {
    sana_gui::setParameter(_oscParamsPtr->Decay, (float)decaySlider.getValue(), decaySlider.isDragging());
  } else if (slider == &sustainSlider.slider) {
    sana_gui::setParameter(_oscParamsPtr->Sustain, (float)sustainSlider.getValue(), sustainSlider.isDragging());
  } else if (slider == &releaseSlider.slider) {
    sana_gui::setParameter(_oscParamsPtr->Release, (float)releaseSlider.getValue(), releaseSlider.isDragging());
  } else if (slider == &colorDurationSlider.slider) {
    sana_gui::setParameter(_oscParamsPtr->ColorDuration, (float)colorDurationSlider.getValue(), colorDurationSlider.isDragging());
  }
}

void ChipOscillatorComponent::comboBoxChanged(ComboBox* comboBoxThatHasChanged) {
  if (comboBoxThatHasChanged == &waveTypeSelector.selector) {
    sana_gui::setParameter(_oscParamsPtr->OscWaveType, waveTypeSelector.getSelectedItemIndex());
  } else if (comboBoxThatHasChanged == &colorTypeSelector.selector) {
    sana_gui::setParameter(_oscParamsPtr->ColorType, colorTypeSelector.getSelectedItemIndex());
  }
}

SweepParametersComponent::SweepParametersComponent(SweepParameters* sweepParams)
    : _sweepParamsPtr(sweepParams),
      sweepSwitchSelector("SweepType", _sweepParamsPtr->SweepSwitch, this),
      timeSlider("Speed", "sec", _sweepParamsPtr->SweepTime, this, 0.01f, 1.0f) {
  addAndMakeVisible(sweepSwitchSelector);
  addAndMakeVisible(timeSlider);
}

void SweepParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "PITCH SWEEP");
}

void SweepParametersComponent::resized() {
  float rowSize = 2.0f;
  float divide = 1.0f / rowSize;
  std::int32_t compHeight =
      std::int32_t((getHeight() - HEADER_HEIGHT) * divide);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  updateAlpha();
  sweepSwitchSelector.setBounds(bounds.removeFromTop(compHeight * 0.6f));
  timeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void SweepParametersComponent::updateAlpha() {
  timeSlider.setAlpha(isEditable() ? 1.0f : 0.4f);
}

void SweepParametersComponent::timerCallback() {
  sweepSwitchSelector.setSelectedItemIndex(
      _sweepParamsPtr->SweepSwitch->getIndex());
  timeSlider.setValue(_sweepParamsPtr->SweepTime->get());
  updateAlpha();
}

void SweepParametersComponent::sliderValueChanged(Slider* slider) {
  if (slider == &timeSlider.slider) {
    sana_gui::setParameter(_sweepParamsPtr->SweepTime, (float)timeSlider.getValue(), timeSlider.isDragging());
  }
}

void SweepParametersComponent::comboBoxChanged(
    ComboBox* comboBoxThatHasChanged) {
  if (comboBoxThatHasChanged == &sweepSwitchSelector.selector) {
    sana_gui::setParameter(_sweepParamsPtr->SweepSwitch, sweepSwitchSelector.getSelectedItemIndex());
  }
  resized();
}

bool SweepParametersComponent::isEditable() {
  return (_sweepParamsPtr->SweepSwitch->getIndex() >= 1) ? true : false;
}

VibratoParametersComponent::VibratoParametersComponent(
    VibratoParameters* vibratoParams)
    : _vibratoParamsPtr(vibratoParams),
      enableSwitch("On", _vibratoParamsPtr->VibratoEnable, this),
      attackDeleySwitch("Attack-Deley-Switch", _vibratoParamsPtr->VibratoAttackDeleySwitch, this),
      amountSlider("Depth", "HarfTone", _vibratoParamsPtr->VibratoAmount, this, MIN_DELTA, 2.0f),
      speedSlider("Speed", "hz", _vibratoParamsPtr->VibratoSpeed, this, MIN_DELTA, 10.0f),
      attackDeleyTimeSlider("Attack", "sec", _vibratoParamsPtr->VibratoAttackTime, this, 0.001f, 2.0f) {
  addAndMakeVisible(enableSwitch);
  addAndMakeVisible(attackDeleySwitch);
  addAndMakeVisible(amountSlider);
  addAndMakeVisible(speedSlider);
  addAndMakeVisible(attackDeleyTimeSlider);

  // 切り替えSwitchのカスタマイズ
  { attackDeleySwitch.button.setButtonText("Attack / Deley"); }
}

void VibratoParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "VIBRATO");
}

void VibratoParametersComponent::resized() {
  float rowSize = 4.0f;
  float divide = 1.0f / rowSize;
  std::int32_t compHeight =
      std::int32_t((getHeight() - HEADER_HEIGHT) * divide);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  updateAlpha();
  {
    auto b = bounds.removeFromTop(compHeight);
    enableSwitch.setBounds(b.removeFromLeft(b.getWidth() * 0.3f));
    attackDeleySwitch.setBounds(b);
  }
  amountSlider.setBounds(bounds.removeFromTop(compHeight));
  speedSlider.setBounds(bounds.removeFromTop(compHeight));
  attackDeleyTimeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void VibratoParametersComponent::updateAlpha() {
  const float alpha = isEditable() ? 1.0f : 0.4f;
  amountSlider.setAlpha(alpha);
  speedSlider.setAlpha(alpha);
  attackDeleyTimeSlider.setAlpha(alpha);

  //切り替えスイッチ処理
  const auto labelText = _vibratoParamsPtr->VibratoAttackDeleySwitch->get() ? "Attack" : "Deley";
  attackDeleyTimeSlider.label.setText(labelText, dontSendNotification);
}

void VibratoParametersComponent::timerCallback() {
  enableSwitch.setToggleState(_vibratoParamsPtr->VibratoEnable->get());
  attackDeleySwitch.setToggleState(
      _vibratoParamsPtr->VibratoAttackDeleySwitch->get());
  amountSlider.setValue(_vibratoParamsPtr->VibratoAmount->get());
  speedSlider.setValue(_vibratoParamsPtr->VibratoSpeed->get());
  attackDeleyTimeSlider.setValue(_vibratoParamsPtr->VibratoAttackTime->get());
  updateAlpha();
}

void VibratoParametersComponent::sliderValueChanged(Slider* slider) {
  if (slider == &amountSlider.slider) {
    sana_gui::setParameter(_vibratoParamsPtr->VibratoAmount, (float)amountSlider.getValue(), amountSlider.isDragging());
  } else if (slider == &speedSlider.slider) {
    sana_gui::setParameter(_vibratoParamsPtr->VibratoSpeed, (float)speedSlider.getValue(), speedSlider.isDragging());
  } else if (slider == &attackDeleyTimeSlider.slider) {
    sana_gui::setParameter(_vibratoParamsPtr->VibratoAttackTime, (float)attackDeleyTimeSlider.getValue(), attackDeleyTimeSlider.isDragging());
  }
}

void VibratoParametersComponent::buttonClicked(Button* button) {
  if (button == &enableSwitch.button) {
    sana_gui::setParameter(_vibratoParamsPtr->VibratoEnable, enableSwitch.getToggleState());
  } else if (button == &attackDeleySwitch.button) {
    sana_gui::setParameter(_vibratoParamsPtr->VibratoAttackDeleySwitch, attackDeleySwitch.getToggleState());
  }
  resized();
}

bool VibratoParametersComponent::isEditable() {
  return _vibratoParamsPtr->VibratoEnable->get();
}

VoicingParametersComponent::VoicingParametersComponent(
    VoicingParameters* voicingParams)
    : _voicingParamsPtr(voicingParams),
      voicingTypeSelector("Type", _voicingParamsPtr->VoicingSwitch, this),
      stepTimeSlider("StepTime", "sec", _voicingParamsPtr->StepTime, this,
                     0.001f, 0.5f) {
  addAndMakeVisible(voicingTypeSelector);
  addAndMakeVisible(stepTimeSlider);
}

void VoicingParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "VOICING");
}

void VoicingParametersComponent::resized() {
  float rowSize = 2.0f;
  float divide = 1.0f / rowSize;
  std::int32_t compHeight =
      std::int32_t((getHeight() - HEADER_HEIGHT) * divide);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  updateAlpha();
  voicingTypeSelector.setBounds(bounds.removeFromTop(compHeight));
  stepTimeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void VoicingParametersComponent::updateAlpha() {
  // StepTime はポルタメント（VOICING_SWITCH の index 2）でのみ有効
  const bool isPortamento = _voicingParamsPtr->VoicingSwitch->getIndex() == 2;
  stepTimeSlider.setAlpha(isPortamento ? 1.0f : 0.4f);
}

void VoicingParametersComponent::timerCallback() {
  voicingTypeSelector.setSelectedItemIndex(
      _voicingParamsPtr->VoicingSwitch->getIndex());
  stepTimeSlider.setValue(_voicingParamsPtr->StepTime->get());
  updateAlpha();
}

void VoicingParametersComponent::sliderValueChanged(Slider* slider) {
  if (slider == &stepTimeSlider.slider) {
    sana_gui::setParameter(_voicingParamsPtr->StepTime, (float)stepTimeSlider.getValue(), stepTimeSlider.isDragging());
  }
}

void VoicingParametersComponent::comboBoxChanged(
    ComboBox* comboBoxThatHasChanged) {
  if (comboBoxThatHasChanged == &voicingTypeSelector.selector) {
    sana_gui::setParameter(_voicingParamsPtr->VoicingSwitch, voicingTypeSelector.getSelectedItemIndex());
  }
  resized();
}

OptionsParametersComponent::OptionsParametersComponent(
    OptionsParameters* optionsParams)
    : _optionsParamsPtr(optionsParams),
      pitchStandardSlider("Tunes", "", _optionsParamsPtr->PitchStandard, this),
      pitchBendRangeSlider("PB Range", "", _optionsParamsPtr->PitchBendRange, this) {
  addAndMakeVisible(pitchStandardSlider);
  addAndMakeVisible(pitchBendRangeSlider);
}

void OptionsParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "OPTIONS");
}

void OptionsParametersComponent::resized() {
  float columnSize = 2.0f;
  float divide = 1.0f / columnSize;
  std::int32_t compHeight =
      std::int32_t((getHeight() - HEADER_HEIGHT) * divide);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  pitchStandardSlider.setBounds(bounds.removeFromTop(compHeight));
  pitchBendRangeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void OptionsParametersComponent::timerCallback() {
  pitchStandardSlider.setValue(_optionsParamsPtr->PitchStandard->get());
  pitchBendRangeSlider.setValue(_optionsParamsPtr->PitchBendRange->get());
}

void OptionsParametersComponent::sliderValueChanged(Slider* slider) {
  if (slider == &pitchStandardSlider.slider) {
    sana_gui::setParameter(_optionsParamsPtr->PitchStandard, (std::int32_t)pitchStandardSlider.getValue(), pitchStandardSlider.isDragging());
  } else if (slider == &pitchBendRangeSlider.slider) {
    sana_gui::setParameter(_optionsParamsPtr->PitchBendRange, (std::int32_t)pitchBendRangeSlider.getValue(), pitchBendRangeSlider.isDragging());
  }
}

MidiEchoParametersComponent::MidiEchoParametersComponent(
    MidiEchoParameters* midiEchoParams)
    : _midiEchoParamsPtr(midiEchoParams),
      enableButton("ON", _midiEchoParamsPtr->IsEchoEnable, this),
      durationSlider("Duration", "sec", _midiEchoParamsPtr->EchoDuration, this, 0.01f, 0.5f),
      repeatSlider("Repeat", "", _midiEchoParamsPtr->EchoRepeat, this),
      volumeOffsetSlider("Vol Offset", "%", _midiEchoParamsPtr->VolumeOffset, this, 0.1f, 100.0f) {
  addAndMakeVisible(repeatSlider);
  addAndMakeVisible(durationSlider);
  addAndMakeVisible(enableButton);
  addAndMakeVisible(volumeOffsetSlider);
}

void MidiEchoParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "MIDI ECHO");
}

void MidiEchoParametersComponent::resized() {
  float rowSize = 4.0f;
  float divide = 1.0f / rowSize;
  std::int32_t compHeight =
      std::int32_t((getHeight() - HEADER_HEIGHT) * divide);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  updateAlpha();

  enableButton.setBounds(bounds.removeFromTop(compHeight));
  durationSlider.setBounds(bounds.removeFromTop(compHeight));
  repeatSlider.setBounds(bounds.removeFromTop(compHeight));
  volumeOffsetSlider.setBounds(bounds.removeFromTop(compHeight));
}

void MidiEchoParametersComponent::updateAlpha() {
  const float alpha = isEditable() ? 1.0f : 0.4f;
  durationSlider.setAlpha(alpha);
  repeatSlider.setAlpha(alpha);
  volumeOffsetSlider.setAlpha(alpha);
}

void MidiEchoParametersComponent::timerCallback() {
  enableButton.setToggleState(_midiEchoParamsPtr->IsEchoEnable->get());
  durationSlider.setValue(_midiEchoParamsPtr->EchoDuration->get());
  repeatSlider.setValue(_midiEchoParamsPtr->EchoRepeat->get());
  volumeOffsetSlider.setValue(_midiEchoParamsPtr->VolumeOffset->get());
  updateAlpha();
}

void MidiEchoParametersComponent::sliderValueChanged(Slider* slider) {
  if (slider == &durationSlider.slider) {
    sana_gui::setParameter(_midiEchoParamsPtr->EchoDuration, (float)durationSlider.getValue(), durationSlider.isDragging());
  } else if (slider == &repeatSlider.slider) {
    sana_gui::setParameter(_midiEchoParamsPtr->EchoRepeat, (std::int32_t)repeatSlider.getValue(), repeatSlider.isDragging());
  } else if (slider == &volumeOffsetSlider.slider) {
    sana_gui::setParameter(_midiEchoParamsPtr->VolumeOffset, (float)volumeOffsetSlider.getValue(), volumeOffsetSlider.isDragging());
  }
}

void MidiEchoParametersComponent::buttonClicked(Button* button) {
  if (button == &enableButton.button) {
    sana_gui::setParameter(_midiEchoParamsPtr->IsEchoEnable, enableButton.getToggleState());
  }
  resized();
}

bool MidiEchoParametersComponent::isEditable() {
  return _midiEchoParamsPtr->IsEchoEnable->get();
}

WaveformMemoryParametersComponent::WaveformMemoryParametersComponent(
    WaveformMemoryParameters* waveformMemoryParams)
    : _waveformMemoryParamsPtr(waveformMemoryParams),
      waveRangeSlider(waveformMemoryParams),
      saveButton(),
      loadButton(),
      fileBrowserButton() {
  auto fileMode = 
    FileBrowserComponent::FileChooserFlags::openMode + 
    FileBrowserComponent::FileChooserFlags::canSelectFiles + 
    FileBrowserComponent::FileChooserFlags::filenameBoxIsReadOnly + 
    FileBrowserComponent::FileChooserFlags::doNotClearFileNameOnRootChange;

  _fileBrowser = std::make_unique<FileBrowserComponent>(fileMode, preFilePath.getParentDirectory(), nullptr, nullptr);
  _fileBrowser->addListener(this);
  addAndMakeVisible(*_fileBrowser);

  saveButton.setButtonText("Save to File");
  saveButton.addListener(this);
  addAndMakeVisible(saveButton);

  loadButton.setButtonText("Load from File");
  loadButton.addListener(this);
  addAndMakeVisible(loadButton);

  fileBrowserButton.setButtonText("Browser");
  fileBrowserButton.addListener(this);
  addAndMakeVisible(fileBrowserButton);

  waveRangeSlider.addMouseListener(this, true);
  addAndMakeVisible(waveRangeSlider);
}

WaveformMemoryParametersComponent::~WaveformMemoryParametersComponent() {
  _fileBrowser->removeListener(this);
}

void WaveformMemoryParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "WAVEFORM MEMORY");
}

void WaveformMemoryParametersComponent::resized() {
  Rectangle<int> bounds = getLocalBounds();
  bounds.removeFromTop(HEADER_HEIGHT);

  {
    Rectangle<int> area = bounds.removeFromBottom(BUTTON_HEIGHT);
    const auto width = area.getWidth() / 3.f;
    fileBrowserButton.setBounds(area.removeFromLeft(width).reduced(LOCAL_MARGIN));
    saveButton.setBounds(area.removeFromLeft(width).reduced(LOCAL_MARGIN));
    loadButton.setBounds(area.removeFromLeft(width).reduced(LOCAL_MARGIN));
  }

  if (isFileBrowserEnabled) {
    _fileBrowser->setBounds(bounds.removeFromLeft(FILE_BROWSER_WIDTH));
  }
  _fileBrowser->setVisible(isFileBrowserEnabled);

  waveRangeSlider.setBounds(bounds);
}

void WaveformMemoryParametersComponent::buttonClicked(Button* button) {
  if (button == &saveButton) {
    saveWaveFile(_waveformMemoryParamsPtr, fc);
    _fileBrowser->setRoot(getPreFileDirectory(&preFilePath));
  } else if (button == &loadButton) {
    loadWaveFile(_waveformMemoryParamsPtr, fc);
    _fileBrowser->setRoot(getPreFileDirectory(&preFilePath));
  } else if (button == &fileBrowserButton) {
    isFileBrowserEnabled = !isFileBrowserEnabled;
    _fileBrowser->setRoot(getPreFileDirectory(&preFilePath));
    resized();
  }
}

bool WaveformMemoryParametersComponent::isInterestedInFileDrag(
    const StringArray& files) {
  for (const auto& path : files) {
    if (File(path).hasFileExtension("wfm")) {
      return true;
    }
  }
  return false;
}

void WaveformMemoryParametersComponent::filesDropped(const StringArray& files,
                                                     int x, int y) {
  for (const auto& path : files) {
    if (loadWaveformFile(File(path), *_waveformMemoryParamsPtr)) {
      return;
    }
  }
}

void WaveformMemoryParametersComponent::fileClicked(const File& file, const MouseEvent& event) {
  loadWaveformFile(file, *_waveformMemoryParamsPtr);
}

void WaveformMemoryParametersComponent::browserRootChanged(const File &file) {
  preFilePath = file.getFullPathName();
}

FilterParametersComponent::FilterParametersComponent(FilterParameters* filterParams)
    : BaseComponent(),
      _filterParamsPtr(filterParams),
      hiCutSwitch("HiCut: ON / OFF", _filterParamsPtr->HicutEnable, this),
      lowCutSwitch("LowCut: ON / OFF", _filterParamsPtr->LowcutEnable, this),
      hicutFreqSlider("hicut", "Hz", _filterParamsPtr->HicutFreq, this, 0.1f, 2000.0f),
      lowcutFreqSlider("lowcut", "Hz", _filterParamsPtr->LowcutFreq, this, 0.1f, 2000.0f) {
  addAndMakeVisible(hiCutSwitch);
  addAndMakeVisible(lowCutSwitch);
  addAndMakeVisible(hicutFreqSlider);
  addAndMakeVisible(lowcutFreqSlider);
}

void FilterParametersComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "FILTER");
}

void FilterParametersComponent::resized() {
  float rowSize = 4.0f;
  float divide = 1.0f / rowSize;
  std::int32_t compHeight =
      std::int32_t((getHeight() - HEADER_HEIGHT) * divide);

  Rectangle<int> bounds = getLocalBounds();  // コンポーネント基準の値
  bounds.removeFromTop(HEADER_HEIGHT);

  updateAlpha();

  hiCutSwitch.setBounds(bounds.removeFromTop(compHeight));
  hicutFreqSlider.setBounds(bounds.removeFromTop(compHeight));
  lowCutSwitch.setBounds(bounds.removeFromTop(compHeight));
  lowcutFreqSlider.setBounds(bounds.removeFromTop(compHeight));
}

void FilterParametersComponent::updateAlpha() {
  hicutFreqSlider.setAlpha(_filterParamsPtr->HicutEnable->get() ? 1.0f : 0.4f);
  lowcutFreqSlider.setAlpha(_filterParamsPtr->LowcutEnable->get() ? 1.0f : 0.4f);
}

void FilterParametersComponent::timerCallback() {
  hiCutSwitch.setToggleState(_filterParamsPtr->HicutEnable->get());
  lowCutSwitch.setToggleState(_filterParamsPtr->LowcutEnable->get());
  hicutFreqSlider.setValue(_filterParamsPtr->HicutFreq->get());
  lowcutFreqSlider.setValue(_filterParamsPtr->LowcutFreq->get());
  updateAlpha();
}

void FilterParametersComponent::sliderValueChanged(Slider* slider) {
  if (slider == &hicutFreqSlider.slider) {
    sana_gui::setParameter(_filterParamsPtr->HicutFreq, (float)hicutFreqSlider.getValue(), hicutFreqSlider.isDragging());
  } else if (slider == &lowcutFreqSlider.slider) {
    sana_gui::setParameter(_filterParamsPtr->LowcutFreq, (float)lowcutFreqSlider.getValue(), lowcutFreqSlider.isDragging());
  }
}

void FilterParametersComponent::buttonClicked(Button* button) {
  if (button == &hiCutSwitch.button) {
    sana_gui::setParameter(_filterParamsPtr->HicutEnable, hiCutSwitch.getToggleState());
  } else if (button == &lowCutSwitch.button) {
    sana_gui::setParameter(_filterParamsPtr->LowcutEnable, lowCutSwitch.getToggleState());
  }
  resized();
}

WavePatternsComponent::WavePatternsComponent(WavePatternParameters* wavePatternParameters)
    : BaseComponent(), 
      _wavePatternParameters(wavePatternParameters),
      _enableSwitch("On", _wavePatternParameters->PatternEnabled, this),
      _loopSwitch("Loop", _wavePatternParameters->LoopEnabled, this),
      _stepTimeSlider("Duration", "sec", _wavePatternParameters->StepTime, this, MIN_DELTA, 0.25f),
      _waveTypeSelectors{
        {"", _wavePatternParameters->WaveTypes[0], this},
        {"", _wavePatternParameters->WaveTypes[1], this},
        {"", _wavePatternParameters->WaveTypes[2], this},
        {"", _wavePatternParameters->WaveTypes[3], this}},
      _rangeSliders(_wavePatternParameters) {
  addAndMakeVisible(_enableSwitch);
  addAndMakeVisible(_loopSwitch);
  addAndMakeVisible(_rangeSliders);
  addAndMakeVisible(_stepTimeSlider);

  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    _waveTypeSelectors[i].removeLabel();
    addAndMakeVisible(_waveTypeSelectors[i]);
  }
}

void WavePatternsComponent::paint(Graphics& g) {
  paintHeader(g, getLocalBounds(), "WavePatterns");
}

void WavePatternsComponent::resized() {
  Rectangle<int> bounds = getLocalBounds();
  bounds.removeFromTop(HEADER_HEIGHT);
  {
    auto area = bounds.removeFromTop(bounds.getHeight() / 4.0f);
    auto width = area.getWidth() / 4.0f; 
    _enableSwitch.setBounds(area.removeFromLeft(width));
    _loopSwitch.setBounds(area.removeFromLeft(width));
    _stepTimeSlider.setBounds(area);

  }
  {
    auto area = bounds.removeFromLeft(200);
    auto compHeight = area.getHeight() / (float)WAVEPATTERN_TYPES;
    for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
      _waveTypeSelectors[i].setBounds(area.removeFromTop(compHeight));
    }
  }

  _rangeSliders.setBounds(bounds);
}

void WavePatternsComponent::timerCallback() {
  _enableSwitch.setToggleState(_wavePatternParameters->PatternEnabled->get());
  _loopSwitch.setToggleState(_wavePatternParameters->LoopEnabled->get());
  _stepTimeSlider.setValue(_wavePatternParameters->StepTime->get());

  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    _waveTypeSelectors[i].setSelectedItemIndex(_wavePatternParameters->WaveTypes[i]->getIndex());
  }
}

void WavePatternsComponent::comboBoxChanged(ComboBox* comboBoxThatHasChanged) {
  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    if (comboBoxThatHasChanged == &_waveTypeSelectors[i].selector) {
      sana_gui::setParameter(_wavePatternParameters->WaveTypes[i], _waveTypeSelectors[i].getSelectedItemIndex());
    }
  }

  resized();
}

void WavePatternsComponent::buttonClicked(Button* button) {
  if (button == &_enableSwitch.button) {
    sana_gui::setParameter(_wavePatternParameters->PatternEnabled, _enableSwitch.getToggleState());
  } else if (button == &_loopSwitch.button) {
    sana_gui::setParameter(_wavePatternParameters->LoopEnabled, _loopSwitch.getToggleState());
  }
  resized();
}

void WavePatternsComponent::sliderValueChanged(Slider* slider) {
  if (slider == &_stepTimeSlider.slider) {
    sana_gui::setParameter(_wavePatternParameters->StepTime, (float)_stepTimeSlider.getValue(), _stepTimeSlider.isDragging());
  }
}