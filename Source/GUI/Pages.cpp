#include "Pages.h"

#include "../PluginProcessor.h"

namespace sana_gui {

namespace {
constexpr int PANEL_MARGIN = 3;
}  // namespace

WavePage::WavePage(PluginProcessor& p)
    : _waveformMemory(&p.waveformMemoryParameters), _wavePatterns(&p.wavePatternParameters) {
  addAndMakeVisible(_waveformMemory);
  addAndMakeVisible(_wavePatterns);
}

void WavePage::resized() {
  auto area = getLocalBounds();
  const auto height = area.getHeight();
  _waveformMemory.setBounds(area.removeFromTop((int)((float)height * 0.6f)).reduced(PANEL_MARGIN));
  _wavePatterns.setBounds(area);
}

EffectsPage::EffectsPage(PluginProcessor& p)
    : _vibrato(&p.vibratoParameters),
      _sweep(&p.sweepParameters),
      _echo(&p.midiEchoParameters),
      _filter(&p.filterParameters),
      _voicing(&p.voicingParameters),
      _options(&p.optionsParameters) {
  for (auto* c : std::initializer_list<Component*>{&_vibrato, &_sweep, &_echo, &_filter, &_voicing, &_options}) {
    addAndMakeVisible(c);
  }
}

void EffectsPage::resized() {
  auto area = getLocalBounds();
  const auto rowHeight = (float)area.getHeight() / 3.f;
  const auto columnWidth = (float)area.getWidth() / 2.f;
  const std::pair<Component*, Component*> rows[] = {{&_vibrato, &_sweep}, {&_echo, &_filter}, {&_voicing, &_options}};
  for (const auto& [left, right] : rows) {
    auto row = area.removeFromTop((int)rowHeight);
    left->setBounds(row.removeFromLeft((int)columnWidth));
    right->setBounds(row);
  }
}

}  // namespace sana_gui
