#include "EditorGUI.h"

#include "PluginProcessor.h"
#include <utility>

namespace {
const float KEY_WIDTH = 32.0f;
const float KEY_SCROLL_WIDTH = 32.0f;
const int PANEL_MARGIN = sana_gui::SP_S;
const int TOP_BAR_HEIGHT = 46;
const int TOOL_BUTTON_WIDTH = 56;
const int TAB_HEIGHT = 30;
const int STATUS_HEIGHT = 24;
const int FOOTER_BRAND_WIDTH = 150;   // 下の帯の左: POWER と型番
const int FOOTER_SPEAKER_WIDTH = 96;  // 下の帯の右: スピーカー
const int FLOW_WIDTH = 132;
const int AI_PANEL_WIDTH = 232;
const int BODY_PAD = 8;      // 筐体の縁から部品まで
const int BODY_GAP = 8;      // くぼみ・画面・チャットの間
const int SCREEN_BEZEL = 6;  // ベゼルの幅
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
  _wavePage.onLayerChanged = [this](int layer) {
    _flowMap.setFocus(layer == 0 ? Box::Layer1 : Box::Layer2);
    updateAiTarget();
  };
  _wavePage.onStatus = [this](const String& text) {
    setStatus(text, _wavePage.currentLayer() == 0 ? Box::Layer1 : Box::Layer2);
  };
  _layerPage.onStatus = [this](const String& text) { setStatus(text, Box::Count); };
  _effectsPage.onBoxChanged = [this](Box box) { _flowMap.setFocus(box); };
  _settingsPage.onClose = [this] { showScreen(_lastTab); };

  _statusLine.setFont(sana_gui::smallFont(13.0f));
  _statusLine.setJustificationType(Justification::centredLeft);
  _statusLine.setText(L("いま触っている: —", "Now touching: -"), dontSendNotification);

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
}

void EditorGUI::setStatus(const String& text, Box focus) {
  _statusLine.setText(L("いま触っている: ", "Now touching: ") + text, dontSendNotification);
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
  const auto& c = _content;
  auto body = c.getLocalBounds().toFloat();
  console::drawShell(g, body, c, 0.0f);
  if (_settings.showKeyboard) {
    body = body.withTrimmedBottom((float)KEY_HEIGHT);
    // 本体と鍵盤の境の溝と、鍵盤が沈む台（キーの奥の影）
    console::drawGroove(g, body.getBottom() - 1.0f, body.getX() + BODY_PAD, body.getRight() - BODY_PAD, c);
    console::drawTray(g, _keyboard.getBounds().toFloat().expanded(3.0f), c, 5.0f);
  }

  // 上の段の下の溝と、橙の細い帯（ここから下が本体）
  const float grooveY = (float)_header.getBottom() - 2.0f;
  console::drawGroove(g, grooveY, body.getX() + BODY_PAD, body.getRight() - BODY_PAD, c);
  g.setColour(sana_gui::colourOf(c, sana_gui::primaryColourId));
  g.fillRect(body.getX() + BODY_PAD, grooveY + 2.0f, 36.0f, 3.0f);

  console::drawTray(g, _flowTray.toFloat(), c, 8.0f);
  console::drawScreen(g, _pageScreen.toFloat(), c, (float)SCREEN_BEZEL);

  // 下の帯: くぼみにねじ 2 本と、小さな液晶
  console::drawTray(g, _footer.toFloat(), c, 6.0f);
  const float screwY = (float)_footer.getCentreY();
  console::drawScrew(g, {(float)_footer.getX() + 12.0f, screwY}, 4.0f, c);
  console::drawScrew(g, {(float)_footer.getRight() - 12.0f, screwY}, 4.0f, c);
  // 電源のランプと型番の印刷
  {
    const auto brand = _brand.toFloat();
    console::drawLed(g, {brand.getX() + 11.0f, brand.getCentreY() - 3.0f}, 3.0f,
                     sana_gui::colourOf(c, sana_gui::flowLineColourId), true);
    console::drawSilk(g, "POWER", {brand.getX() - 4.0f, brand.getCentreY() + 2.0f, 30.0f, 9.0f},
                      Justification::centred, c, 6.0f);
    auto text = brand.withTrimmedLeft(30.0f);
    console::drawSilk(g, "SANA-8", text.removeFromLeft(56.0f), Justification::centredLeft, c, 13.0f);
    console::drawSilk(g, "CHIPTUNE", text.withTrimmedBottom(text.getHeight() * 0.5f), Justification::bottomLeft, c, 7.0f);
    console::drawSilk(g, "SYNTHESIZER", text.withTrimmedTop(text.getHeight() * 0.5f), Justification::topLeft, c, 7.0f);
  }
  console::drawSpeaker(g, _speaker.toFloat(), c);
  console::drawBezel(g, _statusLcd.toFloat(), c, 5.0f);
  console::drawLcd(g, _statusLcd.toFloat().reduced(2.0f), c, 3.0f);
}

void EditorGUI::resized() {
  _content.setBounds(baseBounds(_settings));
  _content.setTransform(AffineTransform::scale(_settings.scale));
  layoutContent();
}

void EditorGUI::layoutContent() {
  auto bounds = _content.getLocalBounds();
  if (_settings.showKeyboard) {
    _keyboard.setBounds(bounds.removeFromBottom(KEY_HEIGHT).reduced(BODY_PAD, 0).withTrimmedTop(6).withTrimmedBottom(8));
  }
  {
    _header = bounds.removeFromTop(TOP_BAR_HEIGHT);
    auto area = _header.reduced(BODY_PAD - sana_gui::SP_XS, 0).withTrimmedBottom(6);
    // 上の段のボタンはどれも高さ 32（プリセットの中のボタンは自分で 2 ずつ縮める）
    _menuButton.setBounds(area.removeFromLeft(TOP_BAR_HEIGHT - 6).reduced(sana_gui::SP_XS, sana_gui::SP_XS));
    _undoButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(sana_gui::SP_XS, sana_gui::SP_XS));
    _redoButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(sana_gui::SP_XS, sana_gui::SP_XS));
    _presetBar.setBounds(area.reduced(sana_gui::SP_S, 0));
  }
  bounds = bounds.reduced(BODY_PAD, 0).withTrimmedTop(BODY_PAD).withTrimmedBottom(BODY_PAD - 2);
  // 下の帯: いま触っているもの（小さな液晶）
  _footer = bounds.removeFromBottom(STATUS_HEIGHT + 4);
  {
    // [ねじ][POWER と型番][小さな液晶][スピーカー][ねじ]
    auto inner = _footer.reduced(24, 2);
    _brand = inner.removeFromLeft(FOOTER_BRAND_WIDTH);
    _speaker = inner.removeFromRight(FOOTER_SPEAKER_WIDTH).reduced(0, 1);
    inner.removeFromRight(sana_gui::SP_M);
    _statusLcd = inner;
  }
  _statusLine.setBounds(_statusLcd.reduced(6, 2));
  bounds.removeFromBottom(BODY_GAP);
  // 右: チャット（液晶の中、下にキャラクター）
  _aiBar.setBounds(bounds.removeFromRight(AI_PANEL_WIDTH));
  bounds.removeFromRight(BODY_GAP);
  // 左: 音の流れ（くぼみの中）
  _flowTray = bounds.removeFromLeft(FLOW_WIDTH);
  _flowMap.setBounds(_flowTray.reduced(PANEL_MARGIN));
  bounds.removeFromLeft(BODY_GAP);
  {
    auto tabs = bounds.removeFromTop(TAB_HEIGHT);
    const int width = tabs.getWidth() / sana_gui::TAB_COUNT;
    for (auto& tab : _tabs) {
      tab.setBounds(tabs.removeFromLeft(width).reduced(2, 0));
    }
  }
  bounds.removeFromTop(6);
  // 真ん中: ページは大きな液晶の中
  _pageScreen = bounds;
  const auto lcd = _pageScreen.reduced(SCREEN_BEZEL);
  _pageGlass.setBounds(lcd);
  for (auto* page : std::initializer_list<Component*>{&_wavePage, &_layerPage, &_effectsPage, &_settingsPage}) {
    page->setBounds(lcd.reduced(3));
  }
  _content.repaint();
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
