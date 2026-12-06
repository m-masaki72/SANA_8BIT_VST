#include "SignalFlowBar.h"

#include "../DSP/PresetFormat.h"
#include "../DSP/Waveforms.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int PAD = 6;
constexpr int LAYER_WIDTH = 150;
constexpr int MERGE_WIDTH = 20;
constexpr int MIXER_WIDTH = 78;
constexpr int OUT_WIDTH = 70;
constexpr int ARROW_WIDTH = 16;
constexpr int LAYER_GAP = 4;
constexpr float CORNER = 5.0f;
constexpr int POWER_WIDTH = 18;
constexpr int CARD_TITLE_WIDTH = 22;
constexpr int CARD_WAVE_WIDTH = 34;
constexpr int WAVE_POINTS = 48;

std::vector<float> wavePoints(const Wave::Slot& slot) {
  Waveforms waves;
  waves.setSampleRate(48000.0);
  std::vector<float> points((size_t)WAVE_POINTS);
  const float delta = MathConstants<float>::twoPi / (float)WAVE_POINTS;
  for (int i = 0; i < WAVE_POINTS; ++i) {
    points[(size_t)i] = jlimit(-1.0f, 1.0f, waves.render(slot, delta * (float)i, delta));
  }
  return points;
}

String percent(float value) { return String(roundToInt(value)) + "%"; }

BoxStatus layerStatus(PluginProcessor& p, int layer) {
  const auto& params = *p.layerParameters()[(size_t)layer];
  if (!params.Enable->get()) {
    return {"OFF", false};
  }
  const auto shape = p.getPatch().snapshot().layers[(size_t)layer].palette.slots[0].shape;
  return {Wave::shapeName(shape) + "  " + percent(params.Level->get()), params.Level->get() > 0.0f};
}

bool circuitActive(const CircuitParameters& c) {
  const bool shaping = c.Model->getIndex() != 0 || c.Drive->get() > 0.0f || c.Bits->get() < 16 ||
                       c.Rate->get() < 48000.0f || c.LowCut->get() > 0.0f || c.HiCut->get() < 20000.0f;
  return shaping && c.Mix->get() > 0.0f;
}
}  // namespace

String boxTitle(Box box) {
  switch (box) {
    case Box::Layer1: return "L1";
    case Box::Layer2: return "L2";
    case Box::Mixer: return "MIXER";
    case Box::Circuit: return "CIRCUIT";
    case Box::Chorus: return "CHORUS";
    case Box::Echo: return "ECHO";
    case Box::Reverb: return "REVERB";
    case Box::Out: return "OUT";
    case Box::Count: break;
  }
  return {};
}

int aiScopeOf(Box box) {
  switch (box) {
    case Box::Layer1: return PresetFormat::SCOPE_LAYER1;
    case Box::Layer2: return PresetFormat::SCOPE_LAYER2;
    case Box::Mixer:
    case Box::Out: return PresetFormat::SCOPE_LAYERS;
    case Box::Circuit:
    case Box::Chorus:
    case Box::Echo:
    case Box::Reverb: return PresetFormat::SCOPE_EFFECTS;
    case Box::Count: break;
  }
  return PresetFormat::SCOPE_ALL;
}

String aiTargetName(Box box) {
  switch (box) {
    case Box::Layer1: return "Layer 1";
    case Box::Layer2: return "Layer 2";
    case Box::Mixer:
    case Box::Out: return "Mixer & Out";
    case Box::Circuit:
    case Box::Chorus:
    case Box::Echo:
    case Box::Reverb: return "Effects";
    case Box::Count: break;
  }
  return "Everything";
}

BoxStatus boxStatus(PluginProcessor& p, Box box) {
  switch (box) {
    case Box::Layer1: return layerStatus(p, 0);
    case Box::Layer2: return layerStatus(p, 1);
    case Box::Mixer: return {p.voicingParameters.VoicingSwitch->getCurrentChoiceName(), true};
    case Box::Circuit: {
      const auto& c = p.circuitParameters;
      return {c.Model->getCurrentChoiceName(), circuitActive(c)};
    }
    case Box::Chorus: {
      const float mix = p.chorusParameters.Mix->get();
      return mix > 0.0f ? BoxStatus{"Mix " + percent(mix), true} : BoxStatus{"OFF", false};
    }
    case Box::Echo: {
      const auto& e = p.midiEchoParameters;
      return e.IsEchoEnable->get() ? BoxStatus{String(e.EchoRepeat->get()) + "x", true} : BoxStatus{"OFF", false};
    }
    case Box::Reverb: {
      const float mix = p.reverbParameters.Mix->get();
      return mix > 0.0f ? BoxStatus{"Mix " + percent(mix), true} : BoxStatus{"OFF", false};
    }
    case Box::Out: return {String(p.chipOscParameters.VolumeLevel->get(), 1) + " dB", true};
    case Box::Count: break;
  }
  return {};
}

//==============================================================================
SignalFlowBar::SignalFlowBar(PluginProcessor& p) : _processor(p) {
  setName("SignalFlowBar");
  refresh();
  startTimerHz(5);
}

void SignalFlowBar::setSelected(Box box) {
  if (box == Box::Count || box == _selected) {
    return;
  }
  _selected = box;
  repaint();
}

void SignalFlowBar::refresh() {
  bool changed = false;
  const auto patch = _processor.getPatch().snapshot();
  for (int layer = 0; layer < 2; ++layer) {
    const auto& slot = patch.layers[(size_t)layer].palette.slots[0];
    if (_wavePoints[(size_t)layer].empty() || !(slot == _slots[(size_t)layer])) {
      _slots[(size_t)layer] = slot;
      _wavePoints[(size_t)layer] = wavePoints(slot);
      changed = true;
    }
    const float level = _processor.layerParameters()[(size_t)layer]->Level->get();
    if (!exactlyEqual(level, _levels[(size_t)layer])) {
      _levels[(size_t)layer] = level;
      changed = true;
    }
  }
  for (int i = 0; i < BOX_COUNT; ++i) {
    auto next = boxStatus(_processor, (Box)i);
    if (next != _status[(size_t)i]) {
      _status[(size_t)i] = std::move(next);
      changed = true;
    }
  }
  if (changed) {
    repaint();
  }
}

void SignalFlowBar::visibilityChanged() {
  if (isVisible()) {
    refresh();
    startTimerHz(5);
  } else {
    stopTimer();
  }
}

void SignalFlowBar::resized() {
  auto area = getLocalBounds().reduced(PAD);
  {
    auto column = area.removeFromLeft(LAYER_WIDTH);
    const int height = (column.getHeight() - LAYER_GAP) / 2;
    _bounds[(size_t)Box::Layer1] = column.removeFromTop(height);
    _bounds[(size_t)Box::Layer2] = column.removeFromBottom(height);
    for (int layer = 0; layer < 2; ++layer) {
      auto card = _bounds[(size_t)layer];
      _power[(size_t)layer] = card.removeFromLeft(POWER_WIDTH);
      card.removeFromLeft(CARD_TITLE_WIDTH);
      _wave[(size_t)layer] = card.removeFromLeft(CARD_WAVE_WIDTH).reduced(2, 4);
      _level[(size_t)layer] = card.reduced(4, 5);
    }
  }
  area.removeFromLeft(MERGE_WIDTH);
  _bounds[(size_t)Box::Mixer] = area.removeFromLeft(MIXER_WIDTH);
  _bounds[(size_t)Box::Out] = area.removeFromRight(OUT_WIDTH);
  area.removeFromRight(ARROW_WIDTH);

  const Box effects[] = {Box::Circuit, Box::Chorus, Box::Echo, Box::Reverb};
  constexpr int count = (int)std::size(effects);
  const int width = (area.getWidth() - ARROW_WIDTH * count) / count;
  for (auto box : effects) {
    area.removeFromLeft(ARROW_WIDTH);
    _bounds[(size_t)box] = area.removeFromLeft(width);
  }
}

float SignalFlowBar::levelAt(int layer, int x) const {
  const auto bar = _level[(size_t)layer];
  if (bar.getWidth() <= 0) {
    return 0.0f;
  }
  return jlimit(0.0f, 100.0f, 100.0f * (float)(x - bar.getX()) / (float)bar.getWidth());
}

void SignalFlowBar::setLevel(int layer, float percent) {
  auto& level = *_processor.layerParameters()[(size_t)layer]->Level;
  level.setValueNotifyingHost(level.convertTo0to1(percent));
  refresh();
}

void SignalFlowBar::mouseDown(const MouseEvent& e) {
  const auto pos = e.getPosition();
  for (int layer = 0; layer < 2; ++layer) {
    auto& params = *_processor.layerParameters()[(size_t)layer];
    if (_power[(size_t)layer].contains(pos)) {
      // オン／オフは選択を変えない
      params.Enable->beginChangeGesture();
      *params.Enable = !params.Enable->get();
      params.Enable->endChangeGesture();
      refresh();
      return;
    }
    if (_level[(size_t)layer].expanded(0, 4).contains(pos)) {
      _dragLayer = layer;
      params.Level->beginChangeGesture();
      setLevel(layer, levelAt(layer, pos.x));
      return;
    }
  }
  for (int i = 0; i < BOX_COUNT; ++i) {
    if (_bounds[(size_t)i].contains(e.getPosition())) {
      setSelected((Box)i);
      if (onSelect) {
        onSelect((Box)i);
      }
      return;
    }
  }
}

void SignalFlowBar::mouseDrag(const MouseEvent& e) {
  if (_dragLayer >= 0) {
    setLevel(_dragLayer, levelAt(_dragLayer, e.getPosition().x));
  }
}

void SignalFlowBar::mouseUp(const MouseEvent&) {
  if (_dragLayer >= 0) {
    _processor.layerParameters()[(size_t)_dragLayer]->Level->endChangeGesture();
    _dragLayer = -1;
  }
}

void SignalFlowBar::paintLayerCard(Graphics& g, int layer) {
  const auto box = layer == 0 ? Box::Layer1 : Box::Layer2;
  const bool on = _processor.layerParameters()[(size_t)layer]->Enable->get();
  const auto text = findColour(Label::textColourId);
  const auto accent = colourOf(*this, layerColourId(layer));
  const auto line = colourOf(*this, panelOutlineColourId);
  const float alpha = _status[(size_t)box].active ? 1.0f : 0.55f;

  // オン／オフの丸（電源の印）
  {
    const auto r = _power[(size_t)layer].toFloat().withSizeKeepingCentre(11.0f, 11.0f).translated(3.0f, 0.0f);
    g.setColour(on ? accent : line);
    if (on) {
      g.fillEllipse(r);
    } else {
      g.drawEllipse(r, 1.5f);
    }
  }
  g.setColour(text.withMultipliedAlpha(alpha));
  g.setFont(Font(FontOptions(14.0f, Font::bold)));
  g.drawText(boxTitle(box), _power[(size_t)layer].getRight(), _bounds[(size_t)box].getY(), CARD_TITLE_WIDTH,
             _bounds[(size_t)box].getHeight(), Justification::centredLeft, false);

  // 小さな波形
  const auto& points = _wavePoints[(size_t)layer];
  const auto w = _wave[(size_t)layer].toFloat();
  if (points.size() > 1 && !w.isEmpty()) {
    Path p;
    for (size_t i = 0; i < points.size(); ++i) {
      const float x = w.getX() + w.getWidth() * (float)i / (float)(points.size() - 1);
      const float y = w.getCentreY() - points[i] * w.getHeight() * 0.5f;
      if (i == 0) {
        p.startNewSubPath(x, y);
      } else {
        p.lineTo(x, y);
      }
    }
    g.setColour(colourOf(*this, scopeLineColourId).withMultipliedAlpha(alpha));
    g.strokePath(p, PathStrokeType(1.2f));
  }

  // 音量の帯
  const auto bar = _level[(size_t)layer].toFloat();
  g.setColour(line.withMultipliedAlpha(0.6f));
  g.fillRoundedRectangle(bar, 2.0f);
  g.setColour(accent.withMultipliedAlpha(on ? 0.85f : 0.35f));
  g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * _levels[(size_t)layer] / 100.0f), 2.0f);
  g.setColour(text.withMultipliedAlpha(alpha));
  g.setFont(Font(FontOptions(11.0f, Font::bold)));
  g.drawText(on ? String(roundToInt(_levels[(size_t)layer])) + "%" : String("OFF"), bar, Justification::centred, false);
}

void SignalFlowBar::paint(Graphics& g) {
  const auto line = colourOf(*this, panelOutlineColourId);
  const auto text = findColour(Label::textColourId);
  const auto accent = colourOf(*this, accentColourId);

  // 線: L1・L2 → MIXER と、箱から次の箱へ
  g.setColour(colourOf(*this, flowLineColourId));
  {
    const auto mixer = _bounds[(size_t)Box::Mixer].toFloat();
    for (auto box : {Box::Layer1, Box::Layer2}) {
      const auto from = _bounds[(size_t)box].toFloat();
      Path p;
      p.startNewSubPath(from.getRight(), from.getCentreY());
      p.cubicTo(from.getRight() + MERGE_WIDTH * 0.6f, from.getCentreY(), mixer.getX() - MERGE_WIDTH * 0.6f,
                mixer.getCentreY(), mixer.getX(), mixer.getCentreY());
      g.strokePath(p, PathStrokeType(2.0f));
    }
  }
  for (int i = (int)Box::Mixer; i < (int)Box::Out; ++i) {
    const auto from = _bounds[(size_t)i].toFloat();
    const auto to = _bounds[(size_t)i + 1].toFloat();
    const float y = from.getCentreY();
    g.drawArrow({from.getRight() + 2.0f, y, to.getX() - 1.0f, y}, 2.0f, 7.0f, 7.0f);
  }

  for (int i = 0; i < BOX_COUNT; ++i) {
    const auto box = (Box)i;
    const auto r = _bounds[(size_t)i].toFloat();
    const auto& status = _status[(size_t)i];
    const bool selected = box == _selected;

    g.setColour(colourOf(*this, selected ? pageButtonOnColourId : pageButtonColourId).withMultipliedAlpha(status.active ? 1.0f : 0.5f));
    g.fillRoundedRectangle(r, CORNER);
    if (selected) {
      g.setColour(accent);
      g.drawRoundedRectangle(r.reduced(1.0f), CORNER, 2.0f);
    } else if (!status.active) {
      Path outline;
      outline.addRoundedRectangle(r.reduced(0.5f), CORNER);
      const float dashes[] = {4.0f, 3.0f};
      PathStrokeType(1.0f).createDashedStroke(outline, outline, dashes, 2);
      g.setColour(line);
      g.fillPath(outline);
    } else {
      g.setColour(line);
      g.drawRoundedRectangle(r.reduced(0.5f), CORNER, 1.0f);
    }

    g.setColour(text.withMultipliedAlpha(status.active ? 1.0f : 0.55f));
    const bool layer = box == Box::Layer1 || box == Box::Layer2;
    if (layer) {
      paintLayerCard(g, box == Box::Layer1 ? 0 : 1);
    } else {
      auto inner = r.reduced(4.0f, 6.0f);
      g.setFont(Font(FontOptions(14.0f, Font::bold)));
      g.drawFittedText(boxTitle(box), inner.removeFromTop(inner.getHeight() * 0.55f).toNearestInt(),
                       Justification::centredBottom, 1);
      g.setFont(Font(FontOptions(11.0f)));
      g.drawFittedText(status.summary, inner.toNearestInt(), Justification::centredTop, 1);
    }
  }
}

}  // namespace sana_gui
