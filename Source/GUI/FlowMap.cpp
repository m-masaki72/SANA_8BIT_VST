#include "FlowMap.h"

#include <atomic>

#include "../DSP/PresetFormat.h"
#include "../DSP/SimpleSteps.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int PAD = SP_S;
constexpr int CAPTION_HEIGHT = 20;
constexpr int ARROW_HEIGHT = 12;

std::atomic<int> forcedJapanese{-1};

String percent(float value) { return String(roundToInt(value)) + "%"; }

// 「L1 100% · L2 —」: 鳴っているレイヤーの音量（切ったレイヤーは —）
BoxStatus mixerStatus(PluginProcessor& p) {
  String text;
  bool any = false;
  for (int i = 0; i < 2; ++i) {
    const auto& params = *p.layerParameters()[(size_t)i];
    const bool on = params.Enable->get();
    any = any || on;
    text << (i > 0 ? String::fromUTF8(" · ") : String()) << "L" << (i + 1) << " "
         << (on ? percent(params.Level->get()) : String::fromUTF8("—"));
  }
  return {text, any};
}

BoxStatus layerStatus(PluginProcessor& p, int layer) {
  const auto& params = *p.layerParameters()[(size_t)layer];
  if (!params.Enable->get()) {
    return {L("オフ", "OFF"), false};
  }
  const auto data = p.getPatch().snapshot().layers[(size_t)layer];
  const int tile = SimpleSteps::matchWaveTile(data);
  String wave;
  if (tile >= 0) {
    const auto& t = SimpleSteps::waveTiles()[(size_t)tile];
    wave = L(t.ja, t.en);
  } else {
    wave = L("いろいろ", "Mixed");
  }
  return {wave + " " + percent(params.Level->get()), params.Level->get() > 0.0f};
}

bool circuitActive(const CircuitParameters& c) {
  const bool shaping = c.Model->getIndex() != 0 || c.Drive->get() > 0.0f || c.Bits->get() < 16 ||
                       c.Rate->get() < 48000.0f || c.LowCut->get() > 0.0f || c.HiCut->get() < 20000.0f;
  return shaping && c.Mix->get() > 0.0f;
}
}  // namespace

bool japanese() {
  const int forced = forcedJapanese.load();
  if (forced >= 0) {
    return forced == 1;
  }
  static const bool os = SystemStats::getUserLanguage().startsWithIgnoreCase("ja");
  return os;
}

void forceJapanese(int value) { forcedJapanese.store(value < 0 ? -1 : (value != 0 ? 1 : 0)); }

String boxTitle(Box box) {
  switch (box) {
    case Box::Layer1: return "L1";
    case Box::Layer2: return "L2";
    case Box::Mixer: return L("重ねる", "Mix");
    case Box::Circuit: return L("回路", "Circuit");
    case Box::Chorus: return L("コーラス", "Chorus");
    case Box::Echo: return L("エコー", "Echo");
    case Box::Reverb: return L("リバーブ", "Reverb");
    case Box::Out: return L("出口", "Out");
    case Box::Count: break;
  }
  return {};
}

String screenTitle(Screen screen) {
  switch (screen) {
    case Screen::Wave: return L("波形をつくる", "Wave");
    case Screen::Layer: return L("レイヤー", "Layers");
    case Screen::Effects: return L("エフェクト", "Effects");
    case Screen::Settings: return L("設定", "Settings");
    case Screen::Count: break;
  }
  return {};
}

Screen screenOf(Box box) {
  switch (box) {
    case Box::Layer1:
    case Box::Layer2: return Screen::Wave;
    case Box::Mixer: return Screen::Layer;
    case Box::Circuit:
    case Box::Chorus:
    case Box::Echo:
    case Box::Reverb:
    case Box::Out:
    case Box::Count: break;
  }
  return Screen::Effects;
}

bool boxOnScreen(Box box, Screen screen) {
  if (box == Box::Layer1 || box == Box::Layer2) {
    return screen == Screen::Wave || screen == Screen::Layer;
  }
  return screenOf(box) == screen;
}

int aiScopeOf(Screen screen, int layer) {
  switch (screen) {
    case Screen::Wave: return layer == 0 ? PresetFormat::SCOPE_LAYER1 : PresetFormat::SCOPE_LAYER2;
    case Screen::Layer: return PresetFormat::SCOPE_LAYER1 | PresetFormat::SCOPE_LAYER2 | PresetFormat::SCOPE_LAYERS;
    case Screen::Effects: return PresetFormat::SCOPE_EFFECTS;
    case Screen::Settings: return PresetFormat::SCOPE_LAYERS;
    case Screen::Count: break;
  }
  return PresetFormat::SCOPE_ALL;
}

String aiTargetName(Screen screen, int layer) {
  if (screen == Screen::Wave) {
    return screenTitle(screen) + " L" + String(layer + 1);
  }
  return screenTitle(screen);
}

BoxStatus boxStatus(PluginProcessor& p, Box box) {
  switch (box) {
    case Box::Layer1: return layerStatus(p, 0);
    case Box::Layer2: return layerStatus(p, 1);
    case Box::Mixer: return mixerStatus(p);
    case Box::Circuit: {
      const auto& c = p.circuitParameters;
      return {c.Model->getCurrentChoiceName(), circuitActive(c)};
    }
    case Box::Chorus: {
      const float mix = p.chorusParameters.Mix->get();
      return mix > 0.0f ? BoxStatus{L("ミックス ", "Mix ") + percent(mix), true} : BoxStatus{L("オフ", "OFF"), false};
    }
    case Box::Echo: {
      const auto& e = p.midiEchoParameters;
      return e.IsEchoEnable->get() ? BoxStatus{String(e.EchoRepeat->get()) + L(" 回", "x"), true} : BoxStatus{L("オフ", "OFF"), false};
    }
    case Box::Reverb: {
      const float mix = p.reverbParameters.Mix->get();
      return mix > 0.0f ? BoxStatus{L("ミックス ", "Mix ") + percent(mix), true} : BoxStatus{L("オフ", "OFF"), false};
    }
    case Box::Out: return {String(p.chipOscParameters.VolumeLevel->get(), 1) + " dB", true};
    case Box::Count: break;
  }
  return {};
}

//==============================================================================
FlowMap::FlowMap(PluginProcessor& p) : _processor(p) {
  setName("FlowMap");
  refresh();
  startTimerHz(5);
}

void FlowMap::setScreen(Screen screen) {
  if (screen != _screen) {
    _screen = screen;
    repaint();
  }
}

void FlowMap::setFocus(Box box) {
  if (box != _focus) {  // Box::Count = どれも選んでいない
    _focus = box;
    repaint();
  }
}

void FlowMap::refresh() {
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

void FlowMap::visibilityChanged() {
  if (isVisible()) {
    refresh();
    startTimerHz(5);
  } else {
    stopTimer();
  }
}

void FlowMap::resized() {
  auto area = getLocalBounds().reduced(PAD);
  _caption = area.removeFromTop(CAPTION_HEIGHT);
  // L1・L2 を 1 段に並べ、残りの 6 箱を縦に。段の間に矢印
  constexpr int ROWS = 7;
  const int rowHeight = (area.getHeight() - ARROW_HEIGHT * (ROWS - 1)) / ROWS;
  auto first = area.removeFromTop(rowHeight);
  _bounds[(size_t)Box::Layer1] = first.removeFromLeft(first.getWidth() / 2).withTrimmedRight(2);
  _bounds[(size_t)Box::Layer2] = first.withTrimmedLeft(2);
  for (int i = (int)Box::Mixer; i < BOX_COUNT; ++i) {
    area.removeFromTop(ARROW_HEIGHT);
    _bounds[(size_t)i] = area.removeFromTop(rowHeight);
  }
}

void FlowMap::paint(Graphics& g) {
  const auto text = findColour(Label::textColourId);
  const auto line = colourOf(*this, flowLineColourId);
  g.setColour(colourOf(*this, panelTitleColourId));
  g.setFont(dotFont(FONT_DOT));
  g.drawText(L("いまの音の流れ", "Signal flow"), _caption, Justification::centredLeft, false);

  // 矢印（L1・L2 は両方から「重ねる」へ）
  g.setColour(line);
  for (int i = (int)Box::Mixer; i < BOX_COUNT; ++i) {
    const auto b = _bounds[(size_t)i];
    const float x = (float)b.getCentreX();
    const float top = (float)(b.getY() - ARROW_HEIGHT + 1);
    g.drawArrow({x, top, x, (float)b.getY() - 1.0f}, 1.0f, 6.0f, 5.0f);
  }

  for (int i = 0; i < BOX_COUNT; ++i) {
    const auto box = (Box)i;
    const auto b = _bounds[(size_t)i].toFloat();
    const bool lit = boxOnScreen(box, _screen);
    const auto& status = _status[(size_t)i];
    Colour accent = box == Box::Layer1 || box == Box::Layer2 ? colourOf(*this, layerColourId(i)) : line;
    g.setColour(colourOf(*this, lit ? pageButtonColourId : backgroundColourId));
    g.fillRect(b.reduced(SanaLookAndFeel::PIXEL));
    if (!status.active) {
      Path outline;
      outline.addRectangle(b.reduced(0.5f));
      Path dashed;
      const float dashes[] = {3.0f, 3.0f};
      PathStrokeType(1.0f).createDashedStroke(dashed, outline, dashes, 2);
      g.setColour(line.withAlpha(0.6f));
      g.fillPath(dashed);
    } else {
      drawPixelFrame(g, b, lit ? accent : line.withAlpha(0.5f));
    }
    if (box == _focus) {
      // 選んでいる箱は太い枠と角の三角（エフェクト画面のカードと同じ。色だけに頼らない）
      drawSelection(g, b, colourOf(*this, focusColourId));
    }
    // オフの箱は点線で分かるので、字は読める濃さに（見出し 0.7・要約 0.6）
    const float alpha = !status.active ? 0.7f : (lit ? 1.0f : 0.85f);
    auto inner = _bounds[(size_t)i].reduced(SP_S + SP_XS, SP_XS);
    g.setColour((box == Box::Layer1 || box == Box::Layer2 ? accent : text).withAlpha(alpha));
    g.setFont(dotFont(FONT_DOT));
    g.drawText(boxTitle(box), inner.removeFromTop(inner.getHeight() / 2), Justification::bottomLeft, true);
    g.setColour(text.withAlpha(alpha * 0.85f));
    g.setFont(smallFont(FONT_SMALL));
    g.drawFittedText(status.summary, inner, Justification::topLeft, 1, 0.8f);
  }
}

void FlowMap::mouseDown(const MouseEvent& e) {
  for (int i = 0; i < BOX_COUNT; ++i) {
    if (_bounds[(size_t)i].contains(e.getPosition())) {
      if (onSelect) {
        onSelect((Box)i);
      }
      return;
    }
  }
}

}  // namespace sana_gui
