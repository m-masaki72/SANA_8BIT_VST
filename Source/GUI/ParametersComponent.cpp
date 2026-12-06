#include "ParametersComponent.h"

namespace {
const float MIN_DELTA = 0.0001f;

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
    : BaseComponent("OSCILLATOR"),
      waveTypeSelector("Wave", oscParams->OscWaveType),
      volumeLevelSlider("Volume", "dB", oscParams->VolumeLevel, 0.01f),
      attackSlider("Attack", "sec", oscParams->Attack, MIN_DELTA, 1.0f),
      decaySlider("Decay", "sec", oscParams->Decay, MIN_DELTA, 1.0f),
      sustainSlider("Sustain", "", oscParams->Sustain, MIN_DELTA),
      releaseSlider("Release", "sec", oscParams->Release, MIN_DELTA, 1.0f),
      colorTypeSelector("Color", oscParams->ColorType),
      colorDurationSlider("Duration", "sec", oscParams->ColorDuration, MIN_DELTA, 0.2f) {
  addParameterWidget(waveTypeSelector);
  addParameterWidget(volumeLevelSlider);
  addParameterWidget(attackSlider);
  addParameterWidget(decaySlider);
  addParameterWidget(sustainSlider);
  addParameterWidget(releaseSlider);
  addParameterWidget(colorTypeSelector);
  addParameterWidget(colorDurationSlider);

  colorDurationSlider.LABEL_WIDTH = 0;
}

void ChipOscillatorComponent::resized() {
  // 7行は割り切れないので float のまま各行で切り捨てる（従来どおり）
  const auto compHeight = ((float)getHeight() - sana_gui::HEADER_HEIGHT) / 7.0f;
  auto bounds = contentBounds();

  waveTypeSelector.setBounds(bounds.removeFromTop((int)compHeight));
  volumeLevelSlider.setBounds(bounds.removeFromTop((int)compHeight));
  attackSlider.setBounds(bounds.removeFromTop((int)compHeight));
  decaySlider.setBounds(bounds.removeFromTop((int)compHeight));
  sustainSlider.setBounds(bounds.removeFromTop((int)compHeight));
  releaseSlider.setBounds(bounds.removeFromTop((int)compHeight));
  {
    auto area = bounds.removeFromTop((int)compHeight);
    auto width = (float)area.getWidth() / 2.0f;
    colorTypeSelector.setBounds(area.removeFromLeft((int)width));
    colorDurationSlider.setBounds(area);
  }
}

SweepParametersComponent::SweepParametersComponent(SweepParameters* sweepParams)
    : BaseComponent("PITCH SWEEP"),
      _sweepParamsPtr(sweepParams),
      sweepSwitchSelector("SweepType", sweepParams->SweepSwitch),
      timeSlider("Speed", "sec", sweepParams->SweepTime, 0.01f, 1.0f) {
  addParameterWidget(sweepSwitchSelector);
  addParameterWidget(timeSlider);
  sweepSwitchSelector.onUserChange = [this] { resized(); };
}

void SweepParametersComponent::resized() {
  const auto compHeight = rowHeight(2);
  auto bounds = contentBounds();

  updateState();
  sweepSwitchSelector.setBounds(bounds.removeFromTop((int)((float)compHeight * 0.6f)));
  timeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void SweepParametersComponent::updateState() {
  timeSlider.setAlpha(sana_gui::enabledAlpha(_sweepParamsPtr->SweepSwitch->getIndex() >= 1));
}

VibratoParametersComponent::VibratoParametersComponent(VibratoParameters* vibratoParams)
    : BaseComponent("VIBRATO"),
      _vibratoParamsPtr(vibratoParams),
      enableSwitch("On", vibratoParams->VibratoEnable),
      attackDeleySwitch("Attack-Deley-Switch", vibratoParams->VibratoAttackDeleySwitch),
      amountSlider("Depth", "HarfTone", vibratoParams->VibratoAmount, MIN_DELTA, 2.0f),
      speedSlider("Speed", "hz", vibratoParams->VibratoSpeed, MIN_DELTA, 10.0f),
      attackDeleyTimeSlider("Attack", "sec", vibratoParams->VibratoAttackTime, 0.001f, 2.0f) {
  addParameterWidget(enableSwitch);
  addParameterWidget(attackDeleySwitch);
  addParameterWidget(amountSlider);
  addParameterWidget(speedSlider);
  addParameterWidget(attackDeleyTimeSlider);
  enableSwitch.onUserChange = [this] { resized(); };
  attackDeleySwitch.onUserChange = [this] { resized(); };

  // 切り替えSwitchのカスタマイズ
  attackDeleySwitch.button.setButtonText("Attack / Deley");
}

void VibratoParametersComponent::resized() {
  const auto compHeight = rowHeight(4);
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
  const auto labelText = _vibratoParamsPtr->VibratoAttackDeleySwitch->get() ? "Attack" : "Deley";
  attackDeleyTimeSlider.label.setText(labelText, dontSendNotification);
}

VoicingParametersComponent::VoicingParametersComponent(VoicingParameters* voicingParams)
    : BaseComponent("VOICING"),
      _voicingParamsPtr(voicingParams),
      voicingTypeSelector("Type", voicingParams->VoicingSwitch),
      stepTimeSlider("StepTime", "sec", voicingParams->StepTime, 0.001f, 0.5f) {
  addParameterWidget(voicingTypeSelector);
  addParameterWidget(stepTimeSlider);
  voicingTypeSelector.onUserChange = [this] { resized(); };
}

void VoicingParametersComponent::resized() {
  const auto compHeight = rowHeight(2);
  auto bounds = contentBounds();

  updateState();
  voicingTypeSelector.setBounds(bounds.removeFromTop(compHeight));
  stepTimeSlider.setBounds(bounds.removeFromTop(compHeight));
}

void VoicingParametersComponent::updateState() {
  // StepTime はポルタメント（VOICING_SWITCH の index 2）でのみ有効
  stepTimeSlider.setAlpha(sana_gui::enabledAlpha(_voicingParamsPtr->VoicingSwitch->getIndex() == 2));
}

OptionsParametersComponent::OptionsParametersComponent(OptionsParameters* optionsParams)
    : BaseComponent("OPTIONS"),
      pitchStandardSlider("Tunes", "", optionsParams->PitchStandard),
      pitchBendRangeSlider("PB Range", "", optionsParams->PitchBendRange) {
  addParameterWidget(pitchStandardSlider);
  addParameterWidget(pitchBendRangeSlider);
}

void OptionsParametersComponent::resized() {
  const auto compHeight = rowHeight(2);
  auto bounds = contentBounds();

  pitchStandardSlider.setBounds(bounds.removeFromTop(compHeight));
  pitchBendRangeSlider.setBounds(bounds.removeFromTop(compHeight));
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
  const auto compHeight = rowHeight(4);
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
  sana_gui::paintPanelHeader(g, *this, "WAVEFORM MEMORY");
}

void WaveformMemoryParametersComponent::resized() {
  Rectangle<int> bounds = getLocalBounds();
  bounds.removeFromTop((int)sana_gui::HEADER_HEIGHT);

  {
    Rectangle<int> area = bounds.removeFromBottom(BUTTON_HEIGHT);
    const auto width = (float)area.getWidth() / 3.f;
    fileBrowserButton.setBounds(area.removeFromLeft((int)width).reduced(LOCAL_MARGIN));
    saveButton.setBounds(area.removeFromLeft((int)width).reduced(LOCAL_MARGIN));
    loadButton.setBounds(area.removeFromLeft((int)width).reduced(LOCAL_MARGIN));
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
                                                     int /*x*/, int /*y*/) {
  for (const auto& path : files) {
    if (loadWaveformFile(File(path), *_waveformMemoryParamsPtr)) {
      return;
    }
  }
}

void WaveformMemoryParametersComponent::fileClicked(const File& file, const MouseEvent& /*event*/) {
  loadWaveformFile(file, *_waveformMemoryParamsPtr);
}

void WaveformMemoryParametersComponent::browserRootChanged(const File &file) {
  preFilePath = file.getFullPathName();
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
  const auto compHeight = rowHeight(4);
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

WavePatternsComponent::WavePatternsComponent(WavePatternParameters* wavePatternParameters)
    : BaseComponent("WavePatterns"),
      _enableSwitch("On", wavePatternParameters->PatternEnabled),
      _loopSwitch("Loop", wavePatternParameters->LoopEnabled),
      _stepTimeSlider("Duration", "sec", wavePatternParameters->StepTime, MIN_DELTA, 0.25f),
      _waveTypeSelectors{
        {"", wavePatternParameters->WaveTypes[0]},
        {"", wavePatternParameters->WaveTypes[1]},
        {"", wavePatternParameters->WaveTypes[2]},
        {"", wavePatternParameters->WaveTypes[3]}},
      _rangeSliders(wavePatternParameters) {
  addParameterWidget(_enableSwitch);
  addParameterWidget(_loopSwitch);
  addAndMakeVisible(_rangeSliders);
  addParameterWidget(_stepTimeSlider);
  _enableSwitch.onUserChange = [this] { resized(); };
  _loopSwitch.onUserChange = [this] { resized(); };

  for (auto& selector : _waveTypeSelectors) {
    selector.removeLabel();
    addParameterWidget(selector);
    selector.onUserChange = [this] { resized(); };
  }
}

void WavePatternsComponent::resized() {
  auto bounds = contentBounds();
  {
    auto area = bounds.removeFromTop((int)((float)bounds.getHeight() / 4.0f));
    auto width = (float)area.getWidth() / 4.0f;
    _enableSwitch.setBounds(area.removeFromLeft((int)width));
    _loopSwitch.setBounds(area.removeFromLeft((int)width));
    _stepTimeSlider.setBounds(area);
  }
  {
    auto area = bounds.removeFromLeft(200);
    auto compHeight = (float)area.getHeight() / (float)WAVEPATTERN_TYPES;
    for (auto& selector : _waveTypeSelectors) {
      selector.setBounds(area.removeFromTop((int)compHeight));
    }
  }

  _rangeSliders.setBounds(bounds);
}

ParameterListPanel::ParameterListPanel(String title, const std::vector<Item>& items, int rows)
    : BaseComponent(std::move(title)), _rows(rows > 0 ? rows : (int)items.size()) {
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
}

void ParameterListPanel::resized() {
  const auto compHeight = rowHeight((float)std::max(_rows, 1));
  auto bounds = contentBounds();
  for (auto& widget : _items) {
    widget->setBounds(bounds.removeFromTop(compHeight));
  }
}
