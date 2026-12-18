#include "FlowMap.h"

#include <atomic>

#include "../DSP/PresetFormat.h"
#include "../DSP/SimpleSteps.h"
#include "../PluginProcessor.h"
#include "Console.h"
#include "Theme.h"

namespace sana_gui {

namespace {
// E4 の寸法: 見出し 14、L1・L2 の段 38、MIX のつなぎ 16、箱 32 を 20 おき、下に出口の目盛りとロゴ
constexpr int CAPTION_HEIGHT = 14;
constexpr int CAPTION_GAP = 6;
constexpr int LAYER_ROW_HEIGHT = 38;
constexpr int MIX_HEIGHT = 16;
constexpr int BOX_HEIGHT = 32;
constexpr int BOX_STEP = 20;  // 箱と箱の間（6 + 矢印 8 + 6）
constexpr int METER_HEIGHT = 14;
constexpr int LOGO_HEIGHT = 18;
constexpr int METER_CELLS = 11;

std::atomic<int> forcedJapanese{-1};

String percent(float value) { return String(roundToInt(value)) + "%"; }

// 「L1 100% L2 50%」: 鳴っているレイヤーの音量（切ったレイヤーは出さない）
BoxStatus mixerStatus(PluginProcessor& p) {
  String text;
  bool any = false;
  for (int i = 0; i < 2; ++i) {
    const auto& params = *p.layerParameters()[(size_t)i];
    const bool on = params.Enable->get();
    any = any || on;
    if (on) {
      text << (text.isEmpty() ? String() : String(" ")) << "L" << (i + 1) << " " << percent(params.Level->get());
    }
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
    if (onFocusChanged) {
      onFocusChanged();
    }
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

int FlowMap::connectorY() const {
  if (_focus == Box::Count) {
    return -1;
  }
  const auto b = _bounds[(size_t)_focus];
  // L1・L2 は段の下をくぐって右へ
  return _focus == Box::Layer1 || _focus == Box::Layer2 ? b.getBottom() + 4 : b.getCentreY();
}

void FlowMap::resized() {
  auto area = getLocalBounds();
  _caption = area.removeFromTop(CAPTION_HEIGHT);
  area.removeFromTop(CAPTION_GAP);
  auto first = area.removeFromTop(LAYER_ROW_HEIGHT);
  _bounds[(size_t)Box::Layer1] = first.removeFromLeft((first.getWidth() - 6) / 2);
  _bounds[(size_t)Box::Layer2] = first.withTrimmedLeft(6);
  _mixRow = area.removeFromTop(MIX_HEIGHT);
  area.removeFromTop(6);
  for (int i = (int)Box::Mixer; i < BOX_COUNT; ++i) {
    if (i > (int)Box::Mixer) {
      area.removeFromTop(BOX_STEP);
    }
    _bounds[(size_t)i] = area.removeFromTop(BOX_HEIGHT);
  }
  _logo = area.removeFromBottom(LOGO_HEIGHT);
  _meter = area.removeFromBottom(METER_HEIGHT + 6).withTrimmedBottom(6);
}

namespace {
// 箱の中に描く 9x9 のアイコン
const char* boxIcon(Box box) {
  switch (box) {
    case Box::Mixer: return "mixer";
    case Box::Circuit: return "circuit";
    case Box::Chorus: return "chorus";
    case Box::Echo: return "echo";
    case Box::Reverb: return "reverb";
    case Box::Out: return "out";
    case Box::Layer1:
    case Box::Layer2:
    case Box::Count: break;
  }
  return "";
}

void dashedOutline(Graphics& g, Rectangle<float> r, float radius, Colour colour) {
  Path outline;
  outline.addRoundedRectangle(r, radius);
  Path dashed;
  const float dashes[] = {3.0f, 2.0f};
  PathStrokeType(1.0f).createDashedStroke(dashed, outline, dashes, 2);
  g.setColour(colour);
  g.fillPath(dashed);
}
}  // namespace

void FlowMap::paint(Graphics& g) {
  const auto& c = *this;
  const auto green = colourOf(c, flowLineColourId);
  const auto orange = colourOf(c, primaryColourId);
  const auto silk = colourOf(c, silkColourId);
  const auto keyText = colourOf(c, keyTextColourId);
  const auto keySide = colourOf(c, keySideColourId);
  const auto keyOn = colourOf(c, keyOnColourId);
  const auto keyOff = colourOf(c, keyOffColourId);
  const auto offText = colourOf(c, keyOffTextColourId);
  const auto dotted = offText.withAlpha(0.6f);
  const auto mark = colourOf(c, markColourId);

  // 見出し: 3 の札、「音の流れ」、右に IN ▼ OUT
  {
    const auto caption = _caption.toFloat();
    console::drawNumberTag(g, caption.withWidth(14.0f), "3", c);
    g.setColour(silk);
    g.setFont(shellFont(11.0f));
    g.drawText(L("音の流れ", "SIGNAL FLOW"), caption.withTrimmedLeft(20.0f), Justification::centredLeft, false);
    console::drawSilk(g, String::fromUTF8("IN \xe2\x96\xbc OUT"), caption, Justification::centredRight, c, 8.0f);
  }

  // L1・L2 → MIX のつなぎ（切ったレイヤーは点線）
  {
    const auto row = _mixRow.toFloat();
    const float midY = row.getY() + 4.0f;
    for (int i = 0; i < 2; ++i) {
      const auto b = _bounds[(size_t)i].toFloat();
      const bool on = _status[(size_t)i].active;
      g.setColour(on ? green : dotted);
      if (on) {
        g.fillRect(b.getCentreX() - 1.0f, row.getY(), 2.0f, 5.0f);
      } else {
        for (float y = row.getY(); y < midY; y += 2.0f) {
          g.fillRect(b.getCentreX() - 1.0f, y, 2.0f, 1.0f);
        }
      }
      const float from = jmin(b.getCentreX(), row.getCentreX()), to = jmax(b.getCentreX(), row.getCentreX());
      if (on) {
        g.fillRect(from - 1.0f, midY, to - from + 2.0f, 2.0f);
      } else {
        for (float x = from; x < to; x += 3.0f) {
          g.fillRect(x, midY, 2.0f, 2.0f);
        }
      }
    }
    const bool any = _status[(size_t)Box::Mixer].active;
    console::fillSvg(g, "M69 0h2v3h-2zM66 3h8v1h-8zM67 4h6v1h-6zM68 5h4v1h-4zM69 6h2v1h-2z",
                     {row.getCentreX() - 70.0f, midY + 2.0f, 140.0f, 8.0f}, 140.0f, 8.0f, any ? green : dotted);
    console::drawSilk(g, "MIX", row.withX(row.getCentreX() + 7.0f).withWidth(30.0f).withTrimmedTop(6.0f),
                      Justification::centredLeft, c, 7.0f);
    // 音が流れている印（橙の粒）
    g.setColour(orange);
    g.fillRect(row.getCentreX() + 30.0f, midY - 1.0f, 4.0f, 4.0f);
  }

  // 箱と箱の間の矢印（次の箱が効いていれば緑、効いていなければ点線、出口の前は橙）
  for (int i = (int)Box::Circuit; i < BOX_COUNT; ++i) {
    const auto b = _bounds[(size_t)i].toFloat();
    const auto r = Rectangle<float>(b.getCentreX() - 70.0f, b.getY() - 14.0f, 140.0f, 8.0f);
    const bool active = _status[(size_t)i].active;
    const bool last = i == BOX_COUNT - 1;
    if (active) {
      console::fillSvg(g, "M69 0h2v3h-2zM66 3h8v1h-8zM67 4h6v1h-6zM68 5h4v1h-4zM69 6h2v1h-2z", r, 140.0f, 8.0f,
                       last ? orange : green);
    } else {
      console::fillSvg(g, "M69 0h2v1h-2zM69 2h2v1h-2zM67 4h6v1h-6zM69 6h2v1h-2z", r, 140.0f, 8.0f, dotted);
    }
  }

  // いま触っている箱から画面の枠へ伸びる緑の線（続きは EditorGUI が描く）
  if (_focus != Box::Count) {
    const auto b = _bounds[(size_t)_focus].toFloat();
    const float y = (float)connectorY();
    g.setColour(green);
    if (_focus == Box::Layer1 || _focus == Box::Layer2) {
      g.fillRect(b.getCentreX() - 1.0f, b.getBottom(), 2.0f, y - b.getBottom() + 1.0f);
      g.fillRect(b.getCentreX() - 1.0f, y - 1.0f, (float)getWidth() - b.getCentreX() + 1.0f, 2.0f);
    } else {
      g.fillRect(b.getRight(), y - 1.0f, (float)getWidth() - b.getRight(), 2.0f);
    }
  }

  constexpr float RADIUS = 7.0f;
  constexpr float SIDE = 3.0f;
  for (int i = 0; i < BOX_COUNT; ++i) {
    const auto box = (Box)i;
    const auto b = _bounds[(size_t)i].toFloat();
    const auto& status = _status[(size_t)i];
    const bool focused = box == _focus;
    const bool layer = box == Box::Layer1 || box == Box::Layer2;
    const bool lit = _focus == Box::Count && boxOnScreen(box, _screen);

    Colour text = keyText, sub = keyText.withAlpha(0.8f), icon = keyText;
    Rectangle<float> face = b;
    if (focused) {
      // 選んでいる箱: 濃い紫で沈み、白い角のかっこ（E4 の .on）
      face = b.withTrimmedTop(2.0f).withTrimmedBottom(SIDE - 2.0f);
      g.setColour(keySide);
      g.fillRoundedRectangle(b, RADIUS);
      g.setGradientFill(ColourGradient(keyOn, 0.0f, face.getY(), keyOn.brighter(0.15f), 0.0f, face.getBottom(), false));
      g.fillRoundedRectangle(face, RADIUS);
      g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, face.getY(), Colours::transparentBlack, 0.0f,
                                       face.getY() + 5.0f, false));
      g.fillRoundedRectangle(face, RADIUS);
      console::drawCornerBrackets(g, face.reduced(2.0f), Colours::white, 6.0f, 2.0f);
      text = icon = Colours::white;
      sub = colourOf(c, keyOnTextColourId).withAlpha(0.85f);
    } else if (status.active) {
      // 鳴っている箱: 出ているラベンダーのキー
      face = b.withTrimmedBottom(SIDE);
      g.setColour(Colours::black.withAlpha(0.2f));
      g.fillRoundedRectangle(b.translated(0.0f, 1.5f), RADIUS);
      g.setColour(keySide);
      g.fillRoundedRectangle(b, RADIUS);
      const auto top = colourOf(c, keyTopColourId), bottom = colourOf(c, keyBottomColourId);
      ColourGradient grad(top, 0.0f, face.getY(), bottom, 0.0f, face.getBottom(), false);
      grad.addColour(0.4, top.interpolatedWith(bottom, 0.4f));
      grad.addColour(0.55, top.interpolatedWith(bottom, 0.72f));
      g.setGradientFill(grad);
      g.fillRoundedRectangle(face, RADIUS);
      g.setColour(Colours::white.withAlpha(0.75f));
      g.fillRect(face.getX() + RADIUS, face.getY(), face.getWidth() - RADIUS * 2.0f, 1.0f);
    } else {
      // 効いていない箱: 平らで点線の縁（E4 の .off）
      face = b.withTrimmedBottom(SIDE);
      g.setColour(keyOff);
      g.fillRoundedRectangle(face, RADIUS);
      dashedOutline(g, face.reduced(1.5f), RADIUS - 1.5f, colourOf(c, keyBottomColourId));
      text = offText;
      sub = offText.withAlpha(0.85f);
      icon = colourOf(c, keyBottomColourId);
    }
    if (lit) {
      g.setColour(mark);
      g.drawRoundedRectangle(face.reduced(0.5f), RADIUS, 1.5f);
    }

    // ランプ、アイコン、名前、右に今の設定
    auto inner = face.reduced(8.0f, 0.0f);
    const float lineY = layer ? face.getY() + 12.0f : face.getCentreY();
    console::drawLed(g, {inner.getX() + 3.5f, lineY}, 3.5f, green, status.active);
    float x = inner.getX() + 12.0f;
    const String iconName = boxIcon(box);
    if (iconName.isNotEmpty()) {
      console::drawPixelIcon(g, iconName, {x, std::round(lineY - 4.5f)}, 9.0f, icon);
      x += 14.0f;
    }
    String title = boxTitle(box);
    if (focused) {
      title = String::fromUTF8("\xe2\x96\xb8") + title;
    }
    g.setColour(text);
    g.setFont(shellFont(12.0f));
    const float titleWidth = GlyphArrangement::getStringWidth(g.getCurrentFont(), title);
    g.drawText(title, Rectangle<float>(x, lineY - 8.0f, titleWidth + 2.0f, 16.0f), Justification::centredLeft, false);
    g.setColour(sub);
    g.setFont(dotFont(10.0f));
    if (layer) {
      g.drawFittedText(status.summary, Rectangle<float>(inner.getX(), face.getY() + 20.0f, inner.getWidth(), 14.0f).toNearestInt(),
                       Justification::centredLeft, 1, 0.7f);
    } else {
      const float left = x + titleWidth + 6.0f;
      g.drawFittedText(status.summary, Rectangle<float>(left, lineY - 7.0f, inner.getRight() - left, 14.0f).toNearestInt(),
                       Justification::centredRight, 1, 0.7f);
    }
  }

  // 出口の目盛り（主音量から。音の大きさで揺らすとキャラクターの読みとぶつかるので静か）
  {
    const auto meter = _meter.toFloat();
    console::drawSilk(g, "OUT", meter.withWidth(26.0f), Justification::centredLeft, c, 8.0f);
    const float volume = _processor.chipOscParameters.VolumeLevel->get();
    const int lit = jlimit(0, METER_CELLS, roundToInt((volume + 60.0f) / 60.0f * (float)METER_CELLS));
    float x = meter.getX() + 26.0f;
    for (int i = 0; i < METER_CELLS; ++i) {
      Colour cell = colourOf(c, keyOffColourId).brighter(0.15f);
      if (i < lit) {
        cell = i < 7 ? colourOf(c, lightDimColourId) : orange;
      }
      g.setColour(cell);
      g.fillRect(x, meter.getCentreY() - 4.0f, 6.0f, 8.0f);
      x += 8.0f;
    }
    g.setColour(silk);
    g.setFont(dotFont(10.0f));
    g.drawText(String(roundToInt(volume)), meter.withTrimmedLeft(x - meter.getX() + 2.0f), Justification::centredLeft, false);
  }

  // ロゴ・電池・電源のランプ
  {
    auto logo = _logo.toFloat();
    const auto shadow = colourOf(c, bezelColourId);
    auto drawShadowed = [&](const String& t, Rectangle<float> r, const Font& font, Colour colour) {
      g.setFont(font);
      g.setColour(shadow);
      g.drawText(t, r.translated(0.0f, 2.0f), Justification::centredLeft, false);
      g.setColour(colour);
      g.drawText(t, r, Justification::centredLeft, false);
      return GlyphArrangement::getStringWidth(font, t);
    };
    float x = logo.getX();
    x += drawShadowed("SANA", logo.withX(x).withWidth(60.0f), shellFont(15.0f).italicised(), orange) + 1.0f;
    x += drawShadowed("8BIT", logo.withX(x).withWidth(40.0f).withTrimmedTop(3.0f), shellFont(9.5f).italicised(), orange);
    // 電池
    const auto battery = Rectangle<float>(x + 8.0f, logo.getCentreY() - 4.0f, 16.0f, 8.0f);
    g.setColour(silk);
    g.drawRect(battery, 1.0f);
    g.fillRect(battery.getRight(), battery.getCentreY() - 2.0f, 2.0f, 4.0f);
    for (int i = 0; i < 3; ++i) {
      g.fillRect(battery.getX() + 2.0f + 4.0f * (float)i, battery.getY() + 2.0f, 3.0f, 4.0f);
    }
    console::drawSilk(g, "POWER", logo, Justification::centredRight, c, 8.0f);
    const float powerWidth = GlyphArrangement::getStringWidth(shellFont(8.0f), "POWER") * 1.1f + 2.0f;
    console::drawLed(g, {logo.getRight() - powerWidth - 6.0f, logo.getCentreY()}, 3.5f, orange, true);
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
