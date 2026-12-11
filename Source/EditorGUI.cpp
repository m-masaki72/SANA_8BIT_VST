#include "EditorGUI.h"

#include "PluginProcessor.h"
#include <utility>

namespace {
const float KEY_WIDTH = 32.0f;
const float KEY_SCROLL_WIDTH = 32.0f;
// E4 の寸法（960x540）: 上の帯 52、本体は左 156・真ん中 516・右 232（間 12）、下の帯 26
const int TOP_BAR_HEIGHT = 52;
const int TOOL_KEY_HEIGHT = 30;
const int TOOL_KEY_TOP = 11;
const int MENU_WIDTH = 34;
const int TAB_HEIGHT = 34;
const int TAB_GAP = 8;
const int BADGE_COLUMN = 22;  // タブの左の「2」の札
const int FOOTER_HEIGHT = 26;
const int FLOW_WIDTH = 156;
const int AI_PANEL_WIDTH = 232;
const int BODY_PAD = 16;      // 筐体の左右の縁から部品まで
const int BODY_TOP = 12;      // 上の帯から本体まで
const int BODY_BOTTOM = 8;    // 本体から下の帯まで
const int BODY_GAP = 12;      // くぼみ・画面・チャットの間
const int SCREEN_HEADER = 25; // 画面の枠の上の見出し（6 + 14 + 5）
const int SCREEN_SIDE = 12;   // 画面の枠の左右
const int SCREEN_BOTTOM = 14;
const int NUB_TOP = 18;       // 突起の既定の高さ（枠の上から）
const int STATUS_MIN_WIDTH = 120;
const int STATUS_MAX_WIDTH = 300;
const int CHARACTER_HEIGHT = 110;
const int STATUS_HZ = 10;
const int TAB_RADIO_GROUP = 0x5A4E;

// ⚙ メニューの項目 ID
const int SCALE_PERCENTS[] = {75, 100, 125, 150, 175, 200};
const int MENU_SCALE_BASE = 1;
const int MENU_SHOW_KEYBOARD = 201;
const int MENU_CHARACTER_VOICE = 202;
const int MENU_COPY_PROMPT = 203;
const int MENU_PASTE_JSON = 204;
const int MENU_CLICK_SOUND = 205;
const int MENU_THEME_BASE = 301;

// ≡ メニューに出すテーマの名前
String themeLabel(sana_gui::ThemeId id) {
  using sana_gui::ThemeId;
  switch (id) {
    case ThemeId::Handheld: return sana_gui::L("紫（標準）", "Purple (default)");
    case ThemeId::Charcoal: return sana_gui::L("チャコール（夜）", "Charcoal (night)");
    case ThemeId::Ivory: return sana_gui::L("アイボリー（昼）", "Ivory (day)");
    case ThemeId::Skeleton: return sana_gui::L("スケルトン", "Skeleton");
    case ThemeId::Forest: return sana_gui::L("森の緑（琥珀の液晶）", "Forest (amber screen)");
    case ThemeId::Night:
    case ThemeId::Purple:
    case ThemeId::NES:
    case ThemeId::GameBoy:
    case ThemeId::Dark:
    case ThemeId::Count:
      break;
  }
  return sana_gui::themeName(id);
}

using sana_gui::L;
}  // namespace

EditorGUI::EditorGUI(PluginProcessor& p, File settingsFile)
    : AudioProcessorEditor(&p),
      _processor(p),
      _settingsFile(std::move(settingsFile)),
      _settings(sana_gui::EditorSettings::load(_settingsFile)),
      _keyboard(p.getKeyboardState()),
      _presetBar(p),
      _flowMap(p),
      _wavePage(p, _places),
      _layerPage(p, _places),
      _effectsPage(p, _places),
      _settingsPage(p, _places),
      _aiBar(p),
      _character(p.getPlayMonitor(), sana_gui::CharacterLines::builtIn()) {
  addAndMakeVisible(_content);
  // プリセットの番号はプリセットの帯から触る
  _places.add(p.presetsParameters.ProgramIndex, {Screen::Count, Box::Count, -1, L("プリセット", "Preset"), ""});

  _keyboard.setKeyWidth(KEY_WIDTH);
  _keyboard.setScrollButtonWidth((int)KEY_SCROLL_WIDTH);
  _menuButton.onClick = [this] { showMenu(); };
  // ステップ表・パレットの編集と、パッチ経由のつまみの変更を取り消す
  // AI の案を聴き比べている間の Undo は、聴き比べをやめて元の音色に戻すだけにする
  _undoButton.onClick = [this, &p] {
    if (_aiBar.session().active()) {
      _aiBar.discardAll();
    } else {
      p.getPatch().undo();
    }
  };
  _redoButton.onClick = [this, &p] {
    _aiBar.discardAll();
    p.getPatch().redo();
  };

  for (int i = 0; i < sana_gui::TAB_COUNT; ++i) {
    auto& tab = _tabs[(size_t)i];
    tab.setButtonText(sana_gui::screenTitle((Screen)i));
    tab.setClickingTogglesState(false);
    tab.setRadioGroupId(TAB_RADIO_GROUP);
    sana_gui::setButtonRole(tab, sana_gui::ButtonRole::Tab);
    static const char* const icons[] = {"wave", "layers", "effects", "settings"};
    static_assert(std::size(icons) == (size_t)sana_gui::TAB_COUNT);
    tab.getProperties().set(sana_gui::PIXEL_ICON_PROPERTY, icons[i]);
    tab.onClick = [this, i] { showScreen((Screen)i); };
  }

  _flowMap.onSelect = [this](Box box) { showBox(box); };
  _flowMap.onFocusChanged = [this] { _content.repaint(); };
  _wavePage.onLayerChanged = [this](int layer) {
    _flowMap.setFocus(layer == 0 ? Box::Layer1 : Box::Layer2);
    updateAiTarget();
  };
  _wavePage.onRowChanged = [this] { _content.repaint(_pageScreen); };
  _wavePage.onStatus = [this](const String& text) {
    setStatus(text, _wavePage.currentLayer() == 0 ? Box::Layer1 : Box::Layer2);
  };
  _layerPage.onStatus = [this](const String& text) { setStatus(text, Box::Count); };
  _effectsPage.onBoxChanged = [this](Box box) { _flowMap.setFocus(box); };
  _settingsPage.onClose = [this] { showScreen(_lastTab); };

  _statusLine.setFont(sana_gui::dotFont(11.0f));
  _statusLine.setJustificationType(Justification::centredLeft);
  _statusLine.setBorderSize({});
  _statusLine.setText(L("—", "-"), dontSendNotification);

  _aiBar.setInstallIdFile(_settingsFile.getSiblingFile("ai.settings"));
  _aiBar.onShowPlace = [this](const sana_gui::Help::Answer& answer) { showPlace(answer); };
  _voiceAvailable = p.voiceEnabled();
  _character.onSpeak = [this, &p](const String& text) {
    if (_voiceAvailable && _settings.characterVoice) {
      p.getCharacterVoice().say(CharacterVoice::syllablesFor(text), (std::uint32_t)Random::getSystemRandom().nextInt());
    }
  };
  _aiBar.onAiEvent = [this](sana_gui::AiBar::Event event, const String& text) {
    const double now = _character.now();
    auto& brain = _character.brain();
    switch (event) {
      case sana_gui::AiBar::Event::Started: brain.aiStarted(now); break;
      case sana_gui::AiBar::Event::Selected: brain.explain(now, text); break;
      case sana_gui::AiBar::Event::Failed: brain.aiFailed(now, text == "limit"); break;
    }
    _character.repaint();
  };
  _aiBar.onAllChanged = [this](bool all) {
    auto settings = _settings;
    settings.aiAll = all;
    applySettings(settings);
  };

  for (auto* c : std::initializer_list<Component*>{&_keyboard, &_menuButton, &_undoButton, &_redoButton, &_presetBar,
                                                   &_flowMap, &_statusLine, &_aiBar, &_character}) {
    _content.addAndMakeVisible(c);
  }
  for (auto& tab : _tabs) {
    _content.addAndMakeVisible(tab);
  }
  for (auto* page : std::initializer_list<Component*>{&_wavePage, &_layerPage, &_effectsPage, &_settingsPage}) {
    _content.addChildComponent(page);
  }
  // 液晶のガラスは中身の上（押しても下に届く）
  _content.addAndMakeVisible(_pageGlass);
  _content.addAndMakeVisible(_aiGlass);
  _content.onPaint = [this](Graphics& g) { paintShell(g); };
  _aiBar.setCharacterHeight(CHARACTER_HEIGHT);
  _aiBar.onLayout = [this] {
    const auto origin = _aiBar.getPosition();
    _aiGlass.setBounds(_aiBar.screenLcd() + origin);
    _character.setBounds(_aiBar.characterBounds() + origin);
  };

  // 液晶の中の部品は液晶の色
  for (auto* c : std::initializer_list<Component*>{&_wavePage, &_layerPage, &_effectsPage, &_settingsPage, &_statusLine,
                                                   &_character}) {
    c->setLookAndFeel(&_screenLookAndFeel);
  }
  _aiBar.setScreenLookAndFeel(&_screenLookAndFeel);
  _effectsPage.setShellLookAndFeel(&_lookAndFeel);

  for (auto* param : p.getParameters()) {
    param->addListener(this);
  }

  _content.addMouseListener(this, true);
  setLookAndFeel(&_lookAndFeel);
  showScreen(Screen::Wave);
  applySettings(_settings);
  startTimerHz(STATUS_HZ);
}

EditorGUI::~EditorGUI() {
  stopTimer();
  _content.removeMouseListener(this);
  for (auto* param : _processor.getParameters()) {
    param->removeListener(this);
  }
  for (auto* c : std::initializer_list<Component*>{&_wavePage, &_layerPage, &_effectsPage, &_settingsPage, &_statusLine,
                                                   &_character}) {
    c->setLookAndFeel(nullptr);
  }
  _aiBar.setScreenLookAndFeel(nullptr);
  _effectsPage.setShellLookAndFeel(nullptr);
  setLookAndFeel(nullptr);
}

Rectangle<int> EditorGUI::baseBounds(const sana_gui::EditorSettings& settings) {
  return {BASE_WIDTH, BASE_HEIGHT + (settings.showKeyboard ? KEY_HEIGHT : 0)};
}

void EditorGUI::applySettings(const sana_gui::EditorSettings& settings) {
  // 範囲外の値はファイルから読んだときと同じ扱いにする
  const auto checked = sana_gui::EditorSettings::fromXml(settings.toXml().get());
  const bool changed = checked != _settings;
  _settings = checked;

  _aiBar.setAll(_settings.aiAll);
  _keyboard.setVisible(_settings.showKeyboard);
  if (_lookAndFeel.currentTheme() != _settings.theme) {
    _lookAndFeel.applyTheme(_settings.theme);
    _screenLookAndFeel.applyTheme(_settings.theme);
    sendLookAndFeelChange();  // 子の部品も色を引き直す
  }

  const auto base = baseBounds(_settings);
  setSize(roundToInt((float)base.getWidth() * _settings.scale), roundToInt((float)base.getHeight() * _settings.scale));
  resized();  // 大きさが同じでも並べ直す（表示の切り替えだけのとき）
  repaint();

  if (changed) {
    _settings.save(_settingsFile);
  }
}

void EditorGUI::showScreen(Screen screen) {
  if (screen == Screen::Count) {
    return;
  }
  _screen = screen;
  if (screen != Screen::Settings) {
    _lastTab = screen;
  }
  for (int i = 0; i < sana_gui::TAB_COUNT; ++i) {
    _tabs[(size_t)i].setToggleState(i == (int)screen, dontSendNotification);
  }
  _wavePage.setVisible(screen == Screen::Wave);
  _layerPage.setVisible(screen == Screen::Layer);
  _effectsPage.setVisible(screen == Screen::Effects);
  resized();  // エフェクトだけ液晶の高さが違う
  _settingsPage.setVisible(screen == Screen::Settings);
  _flowMap.setScreen(screen);
  if (screen == Screen::Wave) {
    _flowMap.setFocus(_wavePage.currentLayer() == 0 ? Box::Layer1 : Box::Layer2);
  } else if (screen == Screen::Effects) {
    _flowMap.setFocus(_effectsPage.currentBox());
  } else {
    _flowMap.setFocus(Box::Count);  // レイヤー・詳しい設定は 1 つの箱ではないので、前の箱の枠を消す
  }
  updateAiTarget();
}

void EditorGUI::showBox(Box box) {
  if (box == Box::Count) {
    return;
  }
  const auto screen = sana_gui::screenOf(box);
  if (screen == Screen::Wave) {
    _wavePage.showLayer(box == Box::Layer1 ? 0 : 1);
  } else if (screen == Screen::Effects) {
    _effectsPage.selectBox(box);
  }
  showScreen(screen);
  _flowMap.setFocus(box);
}

void EditorGUI::showPlace(const sana_gui::Help::Answer& answer) {
  if (!answer.hasPlace()) {
    return;
  }
  if (answer.screen == Screen::Wave && answer.layer >= 0) {
    _wavePage.showLayer(answer.layer);
  }
  if (answer.screen == Screen::Effects && answer.box != Box::Count) {
    _effectsPage.selectBox(answer.box);
  }
  showScreen(answer.screen);
  if (answer.box != Box::Count) {
    _flowMap.setFocus(answer.box);
  }
}

void EditorGUI::updateAiTarget() {
  const int layer = _wavePage.currentLayer();
  _aiBar.setTarget(sana_gui::aiScopeOf(_screen, layer), sana_gui::aiTargetName(_screen, layer));
  _content.repaint(_pageScreen);  // 枠の見出し
}

String EditorGUI::screenCaption() const {
  String target;
  switch (_screen) {
    case Screen::Wave: target = "L" + String(_wavePage.currentLayer() + 1) + " " + _wavePage.currentRowTitle(); break;
    case Screen::Effects: target = sana_gui::boxTitle(_flowMap.focus()); break;
    case Screen::Layer:
    case Screen::Settings:
    case Screen::Count: target = sana_gui::screenTitle(_screen); break;
  }
  return String::fromUTF8("DOT MATRIX \xe3\x83\xbb ") + target;
}

void EditorGUI::setStatus(const String& text, Box focus) {
  _statusLine.setText(text, dontSendNotification);
  layoutStatus();
  if (focus != Box::Count) {
    _flowMap.setFocus(focus);
  }
}

void EditorGUI::parameterGestureChanged(int parameterIndex, bool starting) {
  if (starting) {
    _touched.store(parameterIndex);
  }
}

void EditorGUI::updateStatus() {
  _aiBar.dropIfOvertaken();
  const int index = _touched.load();
  const auto& params = _processor.getParameters();
  if (index < 0 || index >= params.size()) {
    return;
  }
  const auto* param = params[index];
  const String value = param->getCurrentValueAsText();
  if (index == _shownTouched && value == _shownValue) {
    return;
  }
  const bool newParam = index != _shownTouched;
  _shownTouched = index;
  _shownValue = value;
  const auto* place = _places.find(param);
  const String where = place != nullptr ? sana_gui::Places::describe(*place) : param->getName(64);
  setStatus(where + " = " + value + param->getLabel(), Box::Count);
  if (newParam && place != nullptr) {
    if (place->box != Box::Count) {
      _flowMap.setFocus(place->box);
    } else if (place->screen == Screen::Wave && place->layer >= 0) {
      _flowMap.setFocus(place->layer == 0 ? Box::Layer1 : Box::Layer2);
    }
  }
}

void EditorGUI::paint(Graphics& g) { g.fillAll(sana_gui::colourOf(*this, sana_gui::backgroundColourId)); }

void EditorGUI::Content::paint(Graphics& g) {
  g.fillAll(sana_gui::colourOf(*this, sana_gui::backgroundColourId));
  if (onPaint) {
    onPaint(g);
  }
}

void EditorGUI::paintShell(Graphics& g) {
  namespace console = sana_gui::console;
  using sana_gui::colourOf;
  const auto& c = _content;
  auto body = c.getLocalBounds().toFloat();
  console::drawShell(g, body, c, 0.0f);
  if (_settings.showKeyboard) {
    body = body.withTrimmedBottom((float)KEY_HEIGHT);
    // 鍵盤が沈む台（キーの奥の影）
    console::drawTray(g, _keyboard.getBounds().toFloat().expanded(3.0f), c, 5.0f);
  }
  const auto green = colourOf(c, sana_gui::lightColourId);
  const auto orange = colourOf(c, sana_gui::primaryColourId);

  // 上の帯の下: 濃い線 2px と橙の帯 3px（端から端まで）
  {
    const float y = (float)_header.getBottom();
    g.setColour(colourOf(c, sana_gui::bezelColourId));
    g.fillRect(body.getX(), y - 5.0f, body.getWidth(), 2.0f);
    g.setColour(orange);
    g.fillRect(body.getX(), y - 3.0f, body.getWidth(), 3.0f);
  }

  // きらめき
  console::drawSparkle(g, {4.0f, 62.0f}, Colours::white);
  console::drawSparkle(g, {4.0f, 78.0f}, orange);
  console::drawSparkle(g, {body.getRight() - 13.0f, 66.0f}, colourOf(c, sana_gui::keyTopColourId).interpolatedWith(colourOf(c, sana_gui::keyBottomColourId), 0.4f));
  console::drawSparkle(g, {body.getRight() - 13.0f, 300.0f}, Colours::white);

  // 左: 流れの図の台
  console::drawTray(g, _flowTray.toFloat(), c, 12.0f);
  // タブの左の「2」
  console::drawNumberTag(g, _tabBadge.toFloat(), "2", c);

  // 真ん中: 光る枠の画面。左の突起は流れの図で選んでいる箱の高さ
  {
    const auto frame = _pageScreen.toFloat();
    float nubY = frame.getY() + (float)NUB_TOP;
    const int connector = _flowMap.connectorY();
    if (connector >= 0) {
      const float y = (float)(_flowMap.getY() + connector);
      nubY = jlimit(frame.getY() + 8.0f, frame.getBottom() - 40.0f, y - 7.0f);
      // 流れの図から突起までの線と橙の粒
      g.setColour(green);
      g.fillRect((float)_flowMap.getRight(), y - 1.0f, frame.getX() - (float)_flowMap.getRight(), 2.0f);
      if (std::abs(y - 7.0f - nubY) > 0.5f) {
        g.fillRect(frame.getX() - 11.0f, jmin(y, nubY + 7.0f) - 1.0f, 2.0f, std::abs(y - nubY - 7.0f) + 2.0f);
      }
      g.setColour(orange);
      g.fillRect((float)_flowMap.getRight() + 1.0f, y - 2.0f, 4.0f, 4.0f);
    }
    console::drawGlowBezel(g, frame, c, nubY);
    // 見出し: 「4」、緑の線、DOT MATRIX ・ 対象、薄い線
    auto header = Rectangle<float>(frame.getX() + (float)SCREEN_SIDE, frame.getY() + 6.0f,
                                   frame.getWidth() - (float)SCREEN_SIDE * 2.0f, 14.0f);
    console::drawNumberTag(g, header.removeFromLeft(14.0f), "4", c);
    header.removeFromLeft(8.0f);
    g.setColour(colourOf(c, sana_gui::edgeColourId).brighter(0.3f));
    g.fillRect(header.getRight() - 40.0f, header.getCentreY() - 1.0f, 40.0f, 2.0f);
    header.removeFromRight(48.0f);
    const auto caption = screenCaption();
    const auto font = sana_gui::shellFont(9.5f).withExtraKerningFactor(0.12f);
    const float captionWidth = GlyphArrangement::getStringWidth(font, caption) + 4.0f;
    g.setColour(colourOf(c, sana_gui::silkColourId));
    g.setFont(font);
    g.drawText(caption, header.removeFromRight(captionWidth), Justification::centredRight, false);
    header.removeFromRight(8.0f);
    g.setColour(green);
    g.fillRect(header.getX(), header.getCentreY() - 1.0f, header.getWidth(), 2.0f);
    console::drawLcd(g, _pageLcd.toFloat(), c, 5.0f);
  }

  // 下の帯: 濃い台、上の縁の光、ねじ、いま触っている、差し込み口、橙のステッカー
  {
    const auto footer = _footer.toFloat();
    g.setColour(colourOf(c, sana_gui::trayColourId));
    g.fillRect(footer);
    g.setColour(colourOf(c, sana_gui::edgeColourId));
    g.fillRect(footer.getX(), footer.getY(), footer.getWidth(), 1.0f);
    console::drawScrew(g, {footer.getX() + 17.0f, footer.getCentreY()}, 5.0f, c);
    console::drawScrew(g, {footer.getRight() - 17.0f, footer.getCentreY()}, 5.0f, c);
    g.setColour(colourOf(c, sana_gui::silkColourId));
    g.setFont(sana_gui::shellFont(11.0f));
    g.drawText(L("いま触っている：", "NOW TOUCHING:"), _statusCaption.toFloat(), Justification::centredLeft, false);
    console::drawBezel(g, _statusLcd.toFloat(), c, 5.0f);
    console::drawLcd(g, _statusLcd.toFloat().reduced(2.0f), c, 3.0f);
    const auto slot = _slot.toFloat();
    console::drawSilk(g, String::fromUTF8("\xe2\x96\xb2 CARTRIDGE"), slot.withWidth(78.0f), Justification::centredRight, c, 8.0f);
    const auto hole = Rectangle<float>(slot.getX() + 86.0f, slot.getCentreY() - 3.5f, 150.0f, 7.0f);
    g.setColour(colourOf(c, sana_gui::bezelColourId).darker(0.3f));
    g.fillRoundedRectangle(hole, 3.0f);
    g.setColour(Colours::white.withAlpha(0.15f));
    g.fillRect(hole.getX() + 3.0f, hole.getBottom(), hole.getWidth() - 6.0f, 1.0f);
    console::drawSticker(g, _brand.toFloat(), String::fromUTF8("\xe2\x98\x85 SANA 8BIT \xe3\x83\xbb SV-98"), orange,
                         colourOf(c, sana_gui::inkColourId), -2.0f, false);
  }
}

void EditorGUI::resized() {
  _content.setBounds(baseBounds(_settings));
  _content.setTransform(AffineTransform::scale(_settings.scale));
  layoutContent();
}

void EditorGUI::layoutContent() {
  auto bounds = _content.getLocalBounds();
  if (_settings.showKeyboard) {
    _keyboard.setBounds(bounds.removeFromBottom(KEY_HEIGHT).reduced(8, 0).withTrimmedTop(6).withTrimmedBottom(8));
  }
  {
    // 上の帯: ≡・戻す・やり直す、真ん中にプリセット、右に保存・開く
    _header = bounds.removeFromTop(TOP_BAR_HEIGHT);
    auto area = _header.withTrimmedBottom(5).reduced(BODY_PAD, 0);
    auto key = [&](Button& b, int width) {
      b.setBounds(area.removeFromLeft(width).withY(TOOL_KEY_TOP).withHeight(TOOL_KEY_HEIGHT));
      area.removeFromLeft(8);
    };
    auto textWidth = [](const TextButton& b) {
      return roundToInt(GlyphArrangement::getStringWidth(sana_gui::shellFont(12.0f), b.getButtonText())) + 24;
    };
    key(_menuButton, MENU_WIDTH);
    key(_undoButton, textWidth(_undoButton));
    key(_redoButton, textWidth(_redoButton));
    _presetBar.setBounds(area.withTop(_header.getY()));
  }
  // 下の帯
  _footer = bounds.removeFromBottom(FOOTER_HEIGHT);
  {
    auto inner = _footer.reduced(34, 0);
    _statusCaption = inner.removeFromLeft(roundToInt(GlyphArrangement::getStringWidth(
                                              sana_gui::shellFont(11.0f), L("いま触っている：", "NOW TOUCHING:"))) + 6);
    _brand = Rectangle<int>(inner.getRight() - 128, inner.getY() + 4, 128, 17);
    _slot = Rectangle<int>(_footer.getCentreX() - 64, inner.getY(), 240, inner.getHeight());
    layoutStatus();
  }
  bounds = bounds.reduced(BODY_PAD, 0).withTrimmedTop(BODY_TOP).withTrimmedBottom(BODY_BOTTOM);
  // 右: チャット
  _aiBar.setBounds(bounds.removeFromRight(AI_PANEL_WIDTH));
  bounds.removeFromRight(BODY_GAP);
  // 左: 音の流れ（くぼみの中）
  _flowTray = bounds.removeFromLeft(FLOW_WIDTH);
  _flowMap.setBounds(_flowTray.reduced(8));
  bounds.removeFromLeft(BODY_GAP);
  {
    auto tabs = bounds.removeFromTop(TAB_HEIGHT);
    _tabBadge = tabs.removeFromLeft(BADGE_COLUMN).withSizeKeepingCentre(14, 14).withX(tabs.getX() - BADGE_COLUMN + 2);
    const int width = (tabs.getWidth() - TAB_GAP * (sana_gui::TAB_COUNT - 1)) / sana_gui::TAB_COUNT;
    for (auto& tab : _tabs) {
      tab.setBounds(tabs.removeFromLeft(width));
      tabs.removeFromLeft(TAB_GAP);
    }
  }
  bounds.removeFromTop(10);
  // 真ん中: ページは光る枠の液晶の中
  _pageScreen = bounds;
  if (_screen == Screen::Effects) {
    // E4: エフェクトは短い液晶。下の型キーとつまみは筐体の上
    _pageScreen = bounds.withHeight(std::min(bounds.getHeight(), SCREEN_HEADER + sana_gui::EffectsPage::LCD_HEIGHT + SCREEN_BOTTOM));
  }
  _pageLcd = _pageScreen.withTrimmedTop(SCREEN_HEADER).reduced(SCREEN_SIDE, 0).withTrimmedBottom(SCREEN_BOTTOM);
  _pageGlass.setBounds(_pageLcd);
  for (auto* page : std::initializer_list<Component*>{&_wavePage, &_layerPage, &_settingsPage}) {
    page->setBounds(_pageLcd.reduced(3));
  }
  {
    const auto page = bounds.withTop(_pageLcd.getY() + 3);
    _effectsPage.setBounds(page);
    _effectsPage.setScreenArea(_pageLcd.reduced(3) - page.getPosition(), _pageScreen.getBottom() + 8 - page.getY());
  }
  _content.repaint();
}

void EditorGUI::layoutStatus() {
  const int text = roundToInt(GlyphArrangement::getStringWidth(_statusLine.getFont(), _statusLine.getText()));
  const int width = jlimit(STATUS_MIN_WIDTH, STATUS_MAX_WIDTH, text + 20);
  const auto old = _statusLcd;
  _statusLcd = Rectangle<int>(_statusCaption.getRight() + 4, _footer.getY() + 4, width, FOOTER_HEIGHT - 8);
  _statusLine.setBounds(_statusLcd.reduced(8, 2));
  if (old != _statusLcd) {
    _content.repaint(old.getUnion(_statusLcd).expanded(2));
  }
}

bool EditorGUI::makesClickSound(const Component& component) {
  if (auto* button = dynamic_cast<const Button*>(&component)) {
    return button->isEnabled();
  }
  return dynamic_cast<const sana_gui::FlowMap*>(&component) != nullptr;
}

void EditorGUI::mouseDown(const MouseEvent& e) {
  if (_voiceAvailable && _settings.clickSound && e.eventComponent != nullptr && makesClickSound(*e.eventComponent)) {
    _processor.getClickSound().press();
    _clickPressed = true;
  }
}

void EditorGUI::mouseUp(const MouseEvent&) {
  // ボタンの onClick は先に動くので、押した結果ボタンが無効になっても、押す音を鳴らしたなら離す音も鳴らす
  if (std::exchange(_clickPressed, false)) {
    _processor.getClickSound().release();
  }
}

void EditorGUI::showMenu() {
  PopupMenu scaleMenu;
  for (int i = 0; i < (int)std::size(SCALE_PERCENTS); ++i) {
    const int percent = SCALE_PERCENTS[i];
    scaleMenu.addItem(MENU_SCALE_BASE + i, String(percent) + " %", true,
                      roundToInt(_settings.scale * 100.0f) == percent);
  }
  PopupMenu menu;
  menu.addSubMenu(L("大きさ", "Size"), scaleMenu);
  PopupMenu themeMenu;
  for (int i = 0; i < (int)std::size(sana_gui::CONSOLE_THEMES); ++i) {
    const auto id = sana_gui::CONSOLE_THEMES[i];
    themeMenu.addItem(MENU_THEME_BASE + i, themeLabel(id), true, _settings.theme == id);
  }
  menu.addSubMenu(L("テーマ", "Theme"), themeMenu);
  menu.addItem(MENU_SHOW_KEYBOARD, L("鍵盤を出す", "Show keyboard"), true, _settings.showKeyboard);
  if (_voiceAvailable) {
    menu.addItem(MENU_CHARACTER_VOICE, L("SANA の声", "Character voice"), true, _settings.characterVoice);
    menu.addItem(MENU_CLICK_SOUND, L("キーを押す音", "Key click sound"), true, _settings.clickSound);
  }
  menu.addSeparator();
  menu.addItem(MENU_COPY_PROMPT, L("AI に渡す文をコピー", "Copy prompt"));
  menu.addItem(MENU_PASTE_JSON, L("AI の答え（JSON）を貼る", "Paste JSON"));
  menu.addSeparator();
  menu.addItem(-1, String("Version ") + JucePlugin_VersionString, false);

  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&_menuButton),
                     [safe = Component::SafePointer<EditorGUI>(this)](int result) {
                       if (safe == nullptr || result <= 0) {
                         return;
                       }
                       if (result == MENU_COPY_PROMPT) {
                         SystemClipboard::copyTextToClipboard(safe->_aiBar.promptText());
                         safe->_aiBar.say(L("AI に渡す文をコピーしましたわ。", "Copied the prompt."));
                         return;
                       }
                       if (result == MENU_PASTE_JSON) {
                         const auto problem = safe->_aiBar.pasteText(SystemClipboard::getTextFromClipboard());
                         if (problem.isNotEmpty()) {
                           safe->_aiBar.say(problem);
                         }
                         return;
                       }
                       auto s = safe->settings();
                       if (result >= MENU_SCALE_BASE && result < MENU_SCALE_BASE + (int)std::size(SCALE_PERCENTS)) {
                         s.scale = (float)SCALE_PERCENTS[result - MENU_SCALE_BASE] / 100.0f;
                       } else if (result == MENU_SHOW_KEYBOARD) {
                         s.showKeyboard = !s.showKeyboard;
                       } else if (result == MENU_CHARACTER_VOICE) {
                         s.characterVoice = !s.characterVoice;
                       } else if (result >= MENU_THEME_BASE &&
                                  result < MENU_THEME_BASE + (int)std::size(sana_gui::CONSOLE_THEMES)) {
                         s.theme = sana_gui::CONSOLE_THEMES[result - MENU_THEME_BASE];
                       } else if (result == MENU_CLICK_SOUND) {
                         s.clickSound = !s.clickSound;
                       }
                       safe->applySettings(s);
                     });
}
