#include "SignalFlowBar.h"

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

void SignalFlowBar::mouseDown(const MouseEvent& e) {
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

void SignalFlowBar::paint(Graphics& g) {
  const auto line = colourOf(*this, panelOutlineColourId);
  const auto text = findColour(Label::textColourId);
  const auto accent = colourOf(*this, accentColourId);

  // 線: L1・L2 → MIXER と、箱から次の箱へ
  g.setColour(line);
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
      // レイヤーは横長: 左に名前、右に一言
      auto inner = r.reduced(8.0f, 0.0f);
      g.setFont(Font(FontOptions(15.0f, Font::bold)));
      g.drawText(boxTitle(box), inner.removeFromLeft(26.0f), Justification::centredLeft, false);
      g.setFont(Font(FontOptions(12.0f)));
      g.drawFittedText(status.summary, inner.toNearestInt(), Justification::centredLeft, 1);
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
