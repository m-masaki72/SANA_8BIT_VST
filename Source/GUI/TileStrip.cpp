#include "TileStrip.h"

#include <cmath>

#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int POLL_HZ = 10;
constexpr int GAP = SP_S;
constexpr int MAX_TILE_WIDTH = 140;
constexpr int KEY_GAP = 8;  // 筐体の型キーの間（E4）
constexpr float MATCH_TOLERANCE = 1.0e-3f;

RangedAudioParameter* findParameter(AudioProcessor& p, const String& id) {
  for (auto* param : p.getParameters()) {
    if (auto* ranged = dynamic_cast<RangedAudioParameter*>(param); ranged != nullptr && ranged->getParameterID() == id) {
      return ranged;
    }
  }
  return nullptr;
}
}  // namespace

TileStrip::TileStrip(String title) : _title(std::move(title)) {}

TileStrip::~TileStrip() { stopTimer(); }

void TileStrip::setTitle(const String& title) {
  _title = title;
  repaint();
}

void TileStrip::setTiles(const StringArray& names, const StringArray& tooltips) {
  _tiles.clear();
  for (int i = 0; i < names.size(); ++i) {
    auto tile = std::make_unique<TextButton>(names[i]);
    setButtonRole(*tile, ButtonRole::Tile);
    if (i < tooltips.size()) {
      tile->setTooltip(tooltips[i]);
    }
    tile->onClick = [this, i] {
      if (onPick) {
        onPick(i);
      }
      poll();
    };
    tile->getProperties().set(TYPE_KEY_PROPERTY, _keys);
    addAndMakeVisible(*tile);
    _tiles.push_back(std::move(tile));
  }
  _current = -1;
  resized();
  repaint();
}

void TileStrip::setCurrent(int index) {
  index = index >= 0 && index < tileCount() ? index : -1;
  if (index != _current) {
    _current = index;
    updateToggles();
    repaint();
  }
}

void TileStrip::updateToggles() {
  // 横は今の型を点灯（E4）。縦（エフェクト）は枠で囲む
  for (int i = 0; i < tileCount(); ++i) {
    _tiles[(size_t)i]->setToggleState(!_vertical && i == _current, dontSendNotification);
  }
}

void TileStrip::setKeys(bool keys) {
  _keys = keys;
  for (auto& tile : _tiles) {
    tile->getProperties().set(TYPE_KEY_PROPERTY, keys);
  }
  resized();
  repaint();
}

void TileStrip::setVertical(bool vertical) {
  _vertical = vertical;
  updateToggles();
  resized();
  repaint();
}

String TileStrip::caption() const {
  if (_tiles.empty()) {
    return _title;
  }
  if (_off) {
    return _title + ": " + L("オフ", "Off");
  }
  return _title + ": " + (_current >= 0 ? _tiles[(size_t)_current]->getButtonText() : L("自作", "Custom"));
}

void TileStrip::poll() {
  if (currentProvider) {
    setCurrent(currentProvider());
  }
  if (offProvider) {
    const bool off = offProvider();
    if (off != _off) {
      _off = off;
      repaint();
    }
  }
}

void TileStrip::updateTimer() {
  if (currentProvider && isShowing()) {
    poll();
    startTimerHz(POLL_HZ);
  } else {
    stopTimer();
  }
}

void TileStrip::visibilityChanged() { updateTimer(); }
void TileStrip::parentHierarchyChanged() { updateTimer(); }

int TileStrip::titleWidth() const {
  if (_keys) {
    return 0;
  }
  // 横: 見出し「型：ポン」を左に並べる（いちばん長い型の名前で幅を決め、型を変えても動かない）
  const auto font = dotFont(TITLE_FONT);
  float widest = GlyphArrangement::getStringWidth(font, caption());
  for (const auto& tile : _tiles) {
    widest = std::max(widest, GlyphArrangement::getStringWidth(font, _title + ": " + tile->getButtonText()));
  }
  return std::min((int)std::ceil(widest) + SP_M, getWidth() / 3);
}

Rectangle<int> TileStrip::titleBounds() const {
  auto area = getLocalBounds();
  return vertical() ? area.removeFromTop(TILE_HEIGHT) : area.removeFromLeft(titleWidth());
}

void TileStrip::paint(Graphics& g) {
  if (vertical()) {
    drawPixelFrame(g, getLocalBounds().toFloat(), colourOf(*this, panelOutlineColourId));
    g.setColour(colourOf(*this, panelTitleColourId));
    g.setFont(smallFont(FONT_SMALL));
    g.drawFittedText(caption(), titleBounds().reduced(SP_M, 0), Justification::centredLeft, 1);
    return;
  }
  if (_keys) {
    return;
  }
  // 見出しは薄く、今の型の名前は明るく
  const auto area = titleBounds();
  const auto text = caption();
  const int colon = text.indexOf(": ");
  const auto head = colon >= 0 ? text.substring(0, colon + 2) : text;
  const auto value = colon >= 0 ? text.substring(colon + 2) : String();
  const auto font = dotFont(TITLE_FONT);
  AttributedString line;
  line.setJustification(Justification::centredLeft);
  line.setWordWrap(AttributedString::none);
  line.append(head, font, colourOf(*this, lightColourId).withMultipliedAlpha(0.75f));
  line.append(value, font, colourOf(*this, lightTextColourId));
  line.draw(g, area.toFloat());
}

int TileStrip::preferredHeight() const {
  if (!vertical()) {
    return STRIP_HEIGHT;
  }
  return ROW_H + (int)_tiles.size() * (TILE_HEIGHT + GAP) + GAP;
}

void TileStrip::paintOverChildren(Graphics& g) {
  if (_current < 0 || !vertical()) {
    return;
  }
  drawPixelFrame(g, _tiles[(size_t)_current]->getBounds().toFloat(), colourOf(*this, accentColourId), 2);
}

void TileStrip::resized() {
  if (_tiles.empty()) {
    return;
  }
  auto area = getLocalBounds();
  const int count = (int)_tiles.size();
  if (vertical()) {
    area.removeFromTop(ROW_H);
    area = area.reduced(GAP, 0);
    for (auto& tile : _tiles) {
      tile->setBounds(area.removeFromTop(TILE_HEIGHT));
      area.removeFromTop(GAP);
    }
    return;
  }
  // 横は幅いっぱいに等分（広すぎると押す場所が遠くなるので上限あり）
  area.removeFromLeft(titleWidth());
  const int gap = _keys ? KEY_GAP : GAP;
  const int share = (area.getWidth() - gap * (count - 1)) / count;
  const int width = _keys ? share : std::min(MAX_TILE_WIDTH, share);
  for (auto& tile : _tiles) {
    tile->setBounds(area.removeFromLeft(width));
    area.removeFromLeft(gap);
  }
}

//==============================================================================
std::vector<EffectType> effectTypes(Box box) {
  switch (box) {
    case Box::Circuit: {
      // 機種は選ぶだけ。ビット・レート・ドライブは素の値に戻す（Lo-Fi だけ下げる）
      const auto model = [](const String& name, const String& description, int index, const String& chip) {
        return EffectType{name, description,
                          {{"CIRCUIT_TYPE", (float)index},
                           {"CIRCUIT_BITS", 16.0f},
                           {"CIRCUIT_RATE", 48000.0f},
                           {"CIRCUIT_DRIVE", 0.0f},
                           {"CIRCUIT_MIX", 100.0f}},
                          chip};
      };
      return {model(L("素のまま", "Clean"), L("機種の色を付けない", "No chip colouring"), 0, "CLEAN"),
              model("NES", L("NES 風の DAC とフィルター", "NES-style DAC and filters"), 1, "2A03"),
              model("GameBoy", L("ゲームボーイ風の DAC とフィルター", "Game Boy-style DAC and filters"), 2, "DMG"),
              model("PSG", L("PSG 風の DAC とフィルター", "PSG-style DAC and filters"), 3, "AY"),
              model("C64", L("C64 風の DAC とフィルター", "C64-style DAC and filters"), 4, "SID"),
              {L("ローファイ", "Lo-Fi"),
               L("ビットを減らしてレートを下げる", "Fewer bits and a low sample rate"),
               {{"CIRCUIT_TYPE", 0.0f},
                {"CIRCUIT_BITS", 6.0f},
                {"CIRCUIT_RATE", 8000.0f},
                {"CIRCUIT_DRIVE", 20.0f},
                {"CIRCUIT_MIX", 100.0f}},
               "LO-FI"}};
    }
    case Box::Chorus:
      return {{L("オフ", "Off"), L("コーラスなし", "No chorus"), {{"CHORUS_MIX", 0.0f}}, {}},
              {L("ひかえめ", "Subtle"),
               L("少しだけ揺らす", "A little movement"),
               {{"CHORUS_RATE", 0.8f}, {"CHORUS_DEPTH", 30.0f}, {"CHORUS_DETUNE", 0.0f}, {"CHORUS_WIDTH", 70.0f}, {"CHORUS_MIX", 30.0f}}, {}},
              {L("広い", "Wide"),
               L("左右に広がる", "Wide stereo chorus"),
               {{"CHORUS_RATE", 0.4f}, {"CHORUS_DEPTH", 50.0f}, {"CHORUS_DETUNE", 8.0f}, {"CHORUS_WIDTH", 100.0f}, {"CHORUS_MIX", 50.0f}}, {}},
              {L("ずらし", "Detune"),
               L("少し音程をずらした 2 つ", "Two slightly detuned copies"),
               {{"CHORUS_RATE", 0.1f}, {"CHORUS_DEPTH", 5.0f}, {"CHORUS_DETUNE", 15.0f}, {"CHORUS_WIDTH", 100.0f}, {"CHORUS_MIX", 50.0f}}, {}}};
    case Box::Echo:
      // オン・オフはパネルのスイッチ（ここに Off を置くと、切るたびに設定が型で上書きされる）
      return {{L("短く 1 回", "Slap"),
               L("短く 1 回だけ返る", "One short repeat"),
               {{"ECHO_ENABLE", 1.0f}, {"ECHO_DURATION", 0.08f}, {"ECHO_REPEAT", 1.0f}, {"ECHO_VOLUMEOFFSET", 50.0f}, {"ECHO_PINGPONG", 0.0f}}, {}},
              {L("こだま", "Echo"),
               L("何回か返る", "A few repeats"),
               {{"ECHO_ENABLE", 1.0f}, {"ECHO_DURATION", 0.25f}, {"ECHO_REPEAT", 3.0f}, {"ECHO_VOLUMEOFFSET", 60.0f}, {"ECHO_PINGPONG", 0.0f}}, {}},
              {L("左右", "Ping-pong"),
               L("左右に跳ねて返る", "Repeats bounce left and right"),
               {{"ECHO_ENABLE", 1.0f}, {"ECHO_DURATION", 0.2f}, {"ECHO_REPEAT", 4.0f}, {"ECHO_VOLUMEOFFSET", 70.0f}, {"ECHO_PINGPONG", 1.0f}}, {}}};
    case Box::Reverb:
      return {{L("オフ", "Off"), L("響きなし", "No reverb"), {{"REVERB_MIX", 0.0f}}, {}},
              {L("部屋", "Room"), L("小さな部屋", "A small room"), {{"REVERB_SIZE", 30.0f}, {"REVERB_DAMPING", 50.0f}, {"REVERB_MIX", 20.0f}}, {}},
              {L("ホール", "Hall"), L("大きなホール", "A large hall"), {{"REVERB_SIZE", 80.0f}, {"REVERB_DAMPING", 30.0f}, {"REVERB_MIX", 30.0f}}, {}},
              {L("宇宙", "Space"), L("長く明るい響き", "Long and bright"), {{"REVERB_SIZE", 100.0f}, {"REVERB_DAMPING", 10.0f}, {"REVERB_MIX", 45.0f}}, {}}};
    case Box::Layer1:
    case Box::Layer2:
    case Box::Mixer:
    case Box::Out:
    case Box::Count: break;
  }
  return {};
}

int matchEffectType(PluginProcessor& p, const std::vector<EffectType>& types) {
  for (size_t i = 0; i < types.size(); ++i) {
    bool same = true;
    for (const auto& [id, value] : types[i].values) {
      auto* param = findParameter(p, id);
      if (param == nullptr || std::abs(param->getValue() - param->convertTo0to1(value)) > MATCH_TOLERANCE) {
        same = false;
        break;
      }
    }
    if (same) {
      return (int)i;
    }
  }
  return -1;
}

void applyEffectType(PluginProcessor& p, Box box, const EffectType& type) {
  auto& patch = p.getPatch();
  patch.beginTransaction(boxTitle(box) + " type: " + type.name);
  for (const auto& [id, value] : type.values) {
    if (auto* param = findParameter(p, id)) {
      const float normalised = param->convertTo0to1(value);
      if (!juce::exactlyEqual(param->getValue(), normalised)) {
        patch.setParameter(*param, normalised);
      }
    }
  }
}

std::unique_ptr<TileStrip> makeEffectTypeStrip(PluginProcessor& p, Box box) {
  const auto types = effectTypes(box);
  if (types.empty()) {
    return nullptr;
  }
  auto strip = std::make_unique<TileStrip>(L("型", "Type"));
  strip->setKeys(true);
  StringArray names, tooltips;
  for (const auto& type : types) {
    names.add(type.name);
    tooltips.add(type.description);
  }
  strip->setTiles(names, tooltips);
  for (int i = 0; i < strip->tileCount(); ++i) {
    strip->tile(i).getProperties().set(SUBLABEL_PROPERTY, types[(size_t)i].sub);
  }
  strip->onPick = [&p, box, types](int index) {
    if (index >= 0 && index < (int)types.size()) {
      applyEffectType(p, box, types[(size_t)index]);
    }
  };
  strip->currentProvider = [&p, types] { return matchEffectType(p, types); };
  if (box == Box::Echo) {
    strip->offProvider = [&p] { return !p.midiEchoParameters.IsEchoEnable->get(); };
  }
  strip->poll();
  return strip;
}

}  // namespace sana_gui
