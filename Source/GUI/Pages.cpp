#include "Pages.h"

#include "../DSP/RowPresets.h"
#include "../PluginProcessor.h"

namespace sana_gui {

namespace {
constexpr int PANEL_MARGIN = 3;
constexpr int SEQUENCE_WIDTH = 150;
constexpr int PALETTE_LABEL_WIDTH = 20;
constexpr int PALETTE_ROW_HEIGHT = 24;
constexpr int KNOBS_WIDTH = 230;
constexpr int KNOB_ROWS = 7;

const char* const SLOT_NAMES[Wave::PALETTE_SIZE] = {"A", "B", "C", "D"};
}  // namespace

//==============================================================================
PaletteSelector::PaletteSelector() {
  for (int slot = 0; slot < Wave::PALETTE_SIZE; ++slot) {
    auto box = std::make_unique<ComboBox>(String("Wave ") + SLOT_NAMES[slot]);
    for (int s = 0; s < Wave::SHAPE_COUNT; ++s) {
      box->addItem(Wave::shapeName((Wave::Shape)s), s + 1);
    }
    box->onChange = [this, slot, b = box.get()] {
      const int index = b->getSelectedItemIndex();
      if (index >= 0) {
        selectShape(slot, (Wave::Shape)index);
      }
    };
    addAndMakeVisible(*box);
    _selectors[(size_t)slot] = std::move(box);
  }
  setPalette(_palette);
}

void PaletteSelector::setPalette(const Wave::Palette& palette) {
  _palette = palette;
  for (int slot = 0; slot < Wave::PALETTE_SIZE; ++slot) {
    _selectors[(size_t)slot]->setSelectedItemIndex((int)_palette.slots[(size_t)slot].shape, dontSendNotification);
  }
}

void PaletteSelector::selectShape(int slot, Wave::Shape shape) {
  if (slot < 0 || slot >= Wave::PALETTE_SIZE) {
    return;
  }
  auto& current = _palette.slots[(size_t)slot];
  if (current.shape == shape) {
    return;
  }
  current = shape == Wave::Shape::Custom ? Wave::Slot::customOf(Wave::roughSineTemplate()) : Wave::Slot::builtin(shape);
  _selectors[(size_t)slot]->setSelectedItemIndex((int)shape, dontSendNotification);
  if (onChange) {
    onChange(_palette);
  }
}

void PaletteSelector::paint(Graphics& g) {
  g.setColour(findColour(Label::textColourId));
  g.setFont(Font(FontOptions(14.0f, Font::bold)));
  for (int slot = 0; slot < Wave::PALETTE_SIZE; ++slot) {
    const auto box = _selectors[(size_t)slot]->getBounds();
    g.drawText(SLOT_NAMES[slot], 0, box.getY(), PALETTE_LABEL_WIDTH, box.getHeight(), Justification::centred);
  }
}

void PaletteSelector::resized() {
  auto area = getLocalBounds();
  const int rowHeight = std::min(PALETTE_ROW_HEIGHT, area.getHeight() / Wave::PALETTE_SIZE);
  area = area.withSizeKeepingCentre(area.getWidth(), rowHeight * Wave::PALETTE_SIZE);
  for (auto& box : _selectors) {
    box->setBounds(area.removeFromTop(rowHeight).withTrimmedLeft(PALETTE_LABEL_WIDTH).reduced(1));
  }
}

//==============================================================================
MoreButton::MoreButton() {
  setExpanded(false);
  setTooltip("Show or hide the less common controls");
  onClick = [this] {
    setExpanded(!_expanded);
    if (onExpandedChanged) {
      onExpandedChanged(_expanded);
    }
  };
}

void MoreButton::setExpanded(bool expanded) {
  _expanded = expanded;
  setButtonText(String::fromUTF8(expanded ? "\xe2\x96\xbe Less" : "\xe2\x96\xb8 More"));
}

//==============================================================================
OscillatorPage::OscillatorPage(PluginProcessor& p)
    : _patch(p.getPatch()), _tree(p.getPatch().tree()), _sequence(p.getPlayMonitor()) {
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    auto& params = *p.layerParameters()[(size_t)layer];
    _knobs[(size_t)layer] = std::make_unique<ParameterListPanel>(
        "OSC L" + String(layer + 1),
        std::vector<ParameterListPanel::Item>{{params.FilterType, "Filter", ""},
                                              {params.Resonance, "Reso", "%"},
                                              {params.CutoffKeytrack, "Key", "%"},
                                              {params.CutoffDepth, "Cut Dep", "%"},
                                              {params.ArpeggioDepth, "Arp Dep", "%"},
                                              {params.PitchDepth, "Pit Dep", "%"},
                                              {params.VelocitySense, "Velocity", "%"}},
        KNOB_ROWS);
    _vibrato[(size_t)layer] =
        std::make_unique<VibratoParametersComponent>(layer == 0 ? &p.vibratoParameters : &p.vibrato2Parameters);
    addChildComponent(*_knobs[(size_t)layer]);
    addChildComponent(*_vibrato[(size_t)layer]);
  }

  // 表の編集はパッチへ書く。マウスを押した最初の変更で Undo の 1 操作を始める
  _table.onChange = [this](const StepTable::Table& table, bool newGesture) {
    if (newGesture) {
      _patch.beginTransaction("Edit steps");
    }
    _patch.setLayerTable(_layer, table);
  };
  _palette.onChange = [this](const Wave::Palette& palette) {
    _patch.beginTransaction("Edit palette");
    _patch.setLayerPalette(_layer, palette);
  };
  _sequence.onSelect = [this](int layer, StepTable::RowKind kind) { selectRow(layer, kind); };

  // 線エディタの変更もパッチへ。ドラッグの最初の変更で Undo の 1 操作を始める
  _line.onChange = [this](const StepTable::Row& row, bool newGesture) {
    if (newGesture) {
      _patch.beginTransaction("Edit " + SequenceList::rowName(_line.kind()));
    }
    auto table = _patch.snapshot().layers[(size_t)_layer].table;
    table.rows[(size_t)_line.kind()] = row;
    _patch.setLayerTable(_layer, table);
  };
  _line.onMenu = [this](Component& target) { _table.showRowMenu(_line.kind(), &target); };
  _line.onShowTable = [this] { showTable(true); };
  _backToLine.setTooltip("Back to the line editor");
  _backToLine.onClick = [this] { showTable(false); };

  addAndMakeVisible(_sequence);
  addAndMakeVisible(_line);
  _presets.onPick = [this](int index) { pickPreset(index); };
  addAndMakeVisible(_presets);
  addChildComponent(_table);
  addChildComponent(_backToLine);
  addChildComponent(_palette);
  _more.onExpandedChanged = [this](bool expanded) {
    setExpanded(expanded);
    if (onExpandedChanged) {
      onExpandedChanged(expanded);
    }
  };
  addAndMakeVisible(_more);

  _tree.addListener(this);
  showLayer(0);
}

void OscillatorPage::setExpanded(bool expanded) {
  _more.setExpanded(expanded);
  for (int i = 0; i < Patch::LAYER_COUNT; ++i) {
    _knobs[(size_t)i]->setVisible(expanded && i == _layer);
  }
  _palette.setVisible(expanded);
  resized();
}

OscillatorPage::~OscillatorPage() {
  _tree.removeListener(this);
  cancelPendingUpdate();
}

void OscillatorPage::showLayer(int layer) {
  _layer = jlimit(0, Patch::LAYER_COUNT - 1, layer);
  for (int i = 0; i < Patch::LAYER_COUNT; ++i) {
    _knobs[(size_t)i]->setVisible(expanded() && i == _layer);
    _vibrato[(size_t)i]->setVisible(i == _layer);
  }
  _sequence.setSelected(_layer, _sequence.selectedRow());
  refreshFromPatch();
}

void OscillatorPage::showTable(bool table) {
  _tableShown = table;
  _table.setVisible(table);
  _backToLine.setVisible(table);
  _line.setVisible(!table);
}

void OscillatorPage::selectRow(int layer, StepTable::RowKind kind) {
  _sequence.setSelected(layer, kind);
  showTable(false);
  if (layer != _layer) {
    if (onLayerSelected) {
      onLayerSelected(layer);  // エディタが箱を切り替え、showLayer が呼ばれる
    } else {
      showLayer(layer);
    }
    return;
  }
  refreshFromPatch();
}

void OscillatorPage::refreshFromPatch() {
  const auto data = _patch.snapshot();
  const auto& layer = data.layers[(size_t)_layer];
  for (int i = 0; i < Patch::LAYER_COUNT; ++i) {
    _sequence.setTable(i, data.layers[(size_t)i].table);
  }
  _table.setTable(layer.table);
  _palette.setPalette(layer.palette);
  const auto kind = _sequence.selectedRow();
  _line.setRow(_layer, kind, layer.table.row(kind));
  refreshPresets(layer);
}

namespace {
// Wave の行で出す波形のタイル（パレットの A を替える）
struct WaveTile {
  const char* name;
  const char* description;
  Wave::Shape shape;
};
constexpr WaveTile WAVE_TILES[] = {{"Square", "Square wave (50 %)", Wave::Shape::Square50},
                                   {"Pulse", "Pulse wave (25 %)", Wave::Shape::Square25},
                                   {"Thin", "Thin pulse (12.5 %)", Wave::Shape::Square12},
                                   {"Tri", "Triangle wave", Wave::Shape::Triangle},
                                   {"Saw", "Saw wave", Wave::Shape::Saw},
                                   {"Noise", "Noise", Wave::Shape::NoiseLong}};
}  // namespace

void OscillatorPage::refreshPresets(const Patch::Layer& layer) {
  const auto kind = _sequence.selectedRow();
  if ((int)kind != _presetKind) {
    _presetKind = (int)kind;
    StringArray names, tooltips;
    if (kind == StepTable::RowKind::Wave) {
      for (const auto& tile : WAVE_TILES) {
        names.add(tile.name);
        tooltips.add(String(tile.description) + " in palette slot A");
      }
      _presets.setTitle("Wave A");
    } else {
      for (const auto& preset : RowPresets::presetsFor(kind)) {
        names.add(preset.name);
        tooltips.add(preset.description);
      }
      _presets.setTitle("Preset");
    }
    _presets.setTiles(names, tooltips);
  }
  if (kind == StepTable::RowKind::Wave) {
    int current = -1;
    for (int i = 0; i < (int)std::size(WAVE_TILES); ++i) {
      if (layer.palette.slots[0] == Wave::Slot::builtin(WAVE_TILES[i].shape)) {
        current = i;
      }
    }
    _presets.setCurrent(current);
  } else {
    _presets.setCurrent(RowPresets::match(kind, layer.table.row(kind)));
  }
}

void OscillatorPage::pickPreset(int index) {
  const auto kind = _sequence.selectedRow();
  auto data = _patch.snapshot().layers[(size_t)_layer];
  if (kind == StepTable::RowKind::Wave) {
    if (index < 0 || index >= (int)std::size(WAVE_TILES)) {
      return;
    }
    data.palette.slots[0] = Wave::Slot::builtin(WAVE_TILES[index].shape);
    _patch.beginTransaction(String("Wave: ") + WAVE_TILES[index].name);
    _patch.setLayerPalette(_layer, data.palette);
  } else {
    const auto presets = RowPresets::presetsFor(kind);
    if (index < 0 || index >= (int)presets.size()) {
      return;
    }
    data.table.rows[(size_t)kind] = RowPresets::make(kind, presets[(size_t)index], data.table.row(kind));
    _patch.beginTransaction(String("Preset: ") + presets[(size_t)index].name);
    _patch.setLayerTable(_layer, data.table);
  }
  refreshFromPatch();
}

void OscillatorPage::resized() {
  auto area = getLocalBounds();
  {
    // 右の列: 開いていれば上に音源のつまみ、下にビブラート。閉じていればビブラートだけ。いちばん下に ▸ More
    auto right = area.removeFromRight(KNOBS_WIDTH);
    _more.setBounds(right.removeFromBottom(MoreButton::HEIGHT + PANEL_MARGIN)
                        .removeFromRight(MoreButton::WIDTH + PANEL_MARGIN)
                        .withTrimmedRight(PANEL_MARGIN)
                        .withTrimmedBottom(PANEL_MARGIN));
    const auto knobsHeight = expanded() ? (int)((float)right.getHeight() * 0.6f) : 0;
    for (int i = 0; i < Patch::LAYER_COUNT; ++i) {
      _knobs[(size_t)i]->setBounds(right.withHeight(knobsHeight).reduced(PANEL_MARGIN));
      _vibrato[(size_t)i]->setBounds(right.withTrimmedTop(knobsHeight).reduced(PANEL_MARGIN));
    }
  }
  // 左の列: 上に SEQUENCE の一覧、下に波形パレット（開いているときだけ）
  auto left = area.removeFromLeft(SEQUENCE_WIDTH);
  if (expanded()) {
    _palette.setBounds(left.removeFromBottom(PALETTE_ROW_HEIGHT * Wave::PALETTE_SIZE + PANEL_MARGIN * 2).reduced(PANEL_MARGIN));
  }
  _backToLine.setBounds(left.removeFromBottom(PALETTE_ROW_HEIGHT).reduced(PANEL_MARGIN, 1));
  _sequence.setBounds(left.reduced(PANEL_MARGIN));
  _presets.setBounds(area.removeFromTop(TileStrip::STRIP_HEIGHT + PANEL_MARGIN).withTrimmedTop(PANEL_MARGIN).reduced(PANEL_MARGIN, 0));
  _table.setBounds(area.reduced(PANEL_MARGIN));
  _line.setBounds(area.reduced(PANEL_MARGIN));
}


//==============================================================================
PanelPage::PanelPage(std::vector<std::unique_ptr<Component>> panels, std::vector<bool> advanced)
    : _panels(std::move(panels)), _advanced(std::move(advanced)) {
  _advanced.resize(_panels.size(), false);
  for (auto& panel : _panels) {
    addAndMakeVisible(*panel);
  }
  _more.onExpandedChanged = [this](bool expanded) {
    setExpanded(expanded);
    if (onExpandedChanged) {
      onExpandedChanged(expanded);
    }
  };
  addChildComponent(_more);
  setExpanded(false);
}

bool PanelPage::hasMore() const {
  for (size_t i = 0; i < _panels.size(); ++i) {
    if (_advanced[i]) {
      return true;
    }
    if (auto* list = dynamic_cast<ParameterListPanel*>(_panels[i].get()); list != nullptr && list->hasMore()) {
      return true;
    }
  }
  return false;
}

void PanelPage::setExpanded(bool expanded) {
  _more.setExpanded(expanded);
  _more.setVisible(hasMore());
  for (size_t i = 0; i < _panels.size(); ++i) {
    _panels[i]->setVisible(expanded || !_advanced[i]);
    if (auto* list = dynamic_cast<ParameterListPanel*>(_panels[i].get())) {
      list->setExpanded(expanded);
    }
  }
  resized();
}

void PanelPage::resized() {
  auto area = getLocalBounds();
  _more.setBounds(area.getRight() - MoreButton::WIDTH - PANEL_MARGIN * 2, area.getBottom() - MoreButton::HEIGHT - PANEL_MARGIN * 2,
                  MoreButton::WIDTH, MoreButton::HEIGHT);
  int shown = 0;
  for (auto& panel : _panels) {
    shown += panel->isVisible() ? 1 : 0;
  }
  if (shown == 0) {
    return;
  }
  const int width = std::min(COLUMN_MAX, area.getWidth() / shown);
  for (auto& panel : _panels) {
    if (panel->isVisible()) {
      panel->setBounds(area.removeFromLeft(width).reduced(PANEL_MARGIN));
    }
  }
}

std::unique_ptr<PanelPage> makeBoxPage(PluginProcessor& p, Box box) {
  using Items = std::vector<ParameterListPanel::Item>;
  std::vector<std::unique_ptr<Component>> panels;
  std::vector<bool> advanced;
  if (auto types = makeEffectTypeStrip(p, box)) {
    panels.push_back(std::move(types));
  }
  // 先頭の basic 個のつまみだけいつも出すリスト
  auto list = [](String title, const Items& items, int basic) {
    auto panel = std::make_unique<ParameterListPanel>(std::move(title), items, KNOB_ROWS);
    panel->setBasicCount(basic);
    return panel;
  };
  switch (box) {
    case Box::Layer1:
    case Box::Layer2:
    case Box::Count: return nullptr;
    case Box::Mixer:
      for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
        auto& params = *p.layerParameters()[(size_t)layer];
        panels.push_back(std::make_unique<ParameterListPanel>(
            "LAYER " + String(layer + 1), Items{{params.Enable, "On", ""},
                                                {params.Level, "Level", "%"},
                                                {params.DetuneSemi, "Semi", ""},
                                                {params.DetuneCent, "Cent", "ct"},
                                                {params.Pan, "Pan", ""}},
            KNOB_ROWS));
      }
      panels.push_back(std::make_unique<ParameterListPanel>("VOICING",
                                                            Items{{p.voicingParameters.VoicingSwitch, "Type", ""},
                                                                  {p.voicingParameters.StepTime, "Porta", "sec"},
                                                                  {p.voicingParameters.StepSpeed, "Speed", "%"}},
                                                            KNOB_ROWS));
      advanced.resize(panels.size() - 1, false);
      advanced.push_back(true);  // VOICING は ▸ More で
      break;
    case Box::Circuit:
      panels.push_back(list("CIRCUIT",
                            Items{{p.circuitParameters.Model, "Model", ""},
                                  {p.circuitParameters.Drive, "Drive", "%"},
                                  {p.circuitParameters.Mix, "Mix", "%"},
                                  {p.circuitParameters.LowCut, "LowCut", "Hz"},
                                  {p.circuitParameters.HiCut, "HiCut", "Hz"},
                                  {p.circuitParameters.Bits, "Bits", "bit"},
                                  {p.circuitParameters.Rate, "Rate", "Hz"}},
                            3));
      break;
    case Box::Chorus:
      panels.push_back(list("CHORUS",
                            Items{{p.chorusParameters.Depth, "Depth", "%"},
                                  {p.chorusParameters.Mix, "Mix", "%"},
                                  {p.chorusParameters.Rate, "Rate", "Hz"},
                                  {p.chorusParameters.Detune, "Detune", "ct"},
                                  {p.chorusParameters.Width, "Width", "%"}},
                            2));
      break;
    case Box::Echo: panels.push_back(std::make_unique<MidiEchoParametersComponent>(&p.midiEchoParameters)); break;
    case Box::Reverb:
      panels.push_back(list("REVERB",
                            Items{{p.reverbParameters.Size, "Size", "%"},
                                  {p.reverbParameters.Mix, "Mix", "%"},
                                  {p.reverbParameters.Damping, "Damping", "%"}},
                            2));
      break;
    case Box::Out:
      panels.push_back(list("MASTER",
                            Items{{p.chipOscParameters.VolumeLevel, "Volume", "dB"},
                                  {p.optionsParameters.PitchStandard, "Tunes", "Hz"},
                                  {p.optionsParameters.PitchBendRange, "PB Range", ""}},
                            1));
      panels.push_back(std::make_unique<FilterParametersComponent>(&p.filterParameters));
      break;
  }
  return std::make_unique<PanelPage>(std::move(panels), std::move(advanced));
}

}  // namespace sana_gui
