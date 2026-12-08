#include "EditorGUI.h"

#include "PluginProcessor.h"

namespace {
const float KEY_WIDTH = 32.0f;
const float KEY_SCROLL_WIDTH = 32.0f;
const int PANEL_MARGIN = sana_gui::SP_S;
const int TOP_BAR_HEIGHT = 40;
const int TOOL_BUTTON_WIDTH = 56;
const int TAB_HEIGHT = 30;
const int STATUS_HEIGHT = 24;
const int FLOW_WIDTH = 130;
const int AI_PANEL_WIDTH = 260;
const int CHARACTER_HEIGHT = 120;
const int STATUS_HZ = 10;
const int TAB_RADIO_GROUP = 0x5A4E;

// ⚙ メニューの項目 ID
const int SCALE_PERCENTS[] = {75, 100, 125, 150, 175, 200};
const int MENU_SCALE_BASE = 1;
const int MENU_SHOW_KEYBOARD = 201;
const int MENU_CHARACTER_VOICE = 202;
const int MENU_COPY_PROMPT = 203;
const int MENU_PASTE_JSON = 204;
const int MENU_SETTINGS = 205;

using sana_gui::L;
}  // namespace

EditorGUI::EditorGUI(PluginProcessor& p, File settingsFile)
    : AudioProcessorEditor(&p),
      _processor(p),
      _settingsFile(std::move(settingsFile)),
      _settings(sana_gui::EditorSettings::load(_settingsFile)),
      _keyboard(p.getKeyboardState(), MidiKeyboardComponent::Orientation::horizontalKeyboard),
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

  for (auto* param : p.getParameters()) {
    param->addListener(this);
  }

  setLookAndFeel(&_lookAndFeel);
  showScreen(Screen::Wave);
  applySettings(_settings);
  startTimerHz(STATUS_HZ);
}

EditorGUI::~EditorGUI() {
  stopTimer();
  for (auto* param : _processor.getParameters()) {
    param->removeListener(this);
  }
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

void EditorGUI::Content::paint(Graphics& g) { g.fillAll(sana_gui::colourOf(*this, sana_gui::backgroundColourId)); }

void EditorGUI::resized() {
  _content.setBounds(baseBounds(_settings));
  _content.setTransform(AffineTransform::scale(_settings.scale));
  layoutContent();
}

void EditorGUI::layoutContent() {
  auto bounds = _content.getLocalBounds();
  if (_settings.showKeyboard) {
    _keyboard.setBounds(bounds.removeFromBottom(KEY_HEIGHT));
  }
  {
    auto area = bounds.removeFromTop(TOP_BAR_HEIGHT);
    // 上の段のボタンはどれも高さ 32（プリセットの中のボタンは自分で 2 ずつ縮める）
    _menuButton.setBounds(area.removeFromLeft(TOP_BAR_HEIGHT).reduced(sana_gui::SP_S));
    _undoButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(sana_gui::SP_XS, sana_gui::SP_S));
    _redoButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(sana_gui::SP_XS, sana_gui::SP_S));
    _presetBar.setBounds(area.reduced(sana_gui::SP_S, sana_gui::SP_XS));
  }
  // 右: チャット（下にキャラクター）
  {
    auto right = bounds.removeFromRight(AI_PANEL_WIDTH).reduced(PANEL_MARGIN);
    _character.setBounds(right.removeFromBottom(CHARACTER_HEIGHT));
    right.removeFromBottom(PANEL_MARGIN);
    _aiBar.setBounds(right);
  }
  _flowMap.setBounds(bounds.removeFromLeft(FLOW_WIDTH).reduced(PANEL_MARGIN));
  _statusLine.setBounds(bounds.removeFromBottom(STATUS_HEIGHT).reduced(PANEL_MARGIN, 0));
  {
    auto tabs = bounds.removeFromTop(TAB_HEIGHT).reduced(PANEL_MARGIN, 2);
    const int width = tabs.getWidth() / sana_gui::TAB_COUNT;
    for (auto& tab : _tabs) {
      tab.setBounds(tabs.removeFromLeft(width).reduced(2, 0));
    }
  }
  for (auto* page : std::initializer_list<Component*>{&_wavePage, &_layerPage, &_effectsPage, &_settingsPage}) {
    page->setBounds(bounds);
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
  menu.addItem(MENU_SHOW_KEYBOARD, L("鍵盤を出す", "Show keyboard"), true, _settings.showKeyboard);
  if (_voiceAvailable) {
    menu.addItem(MENU_CHARACTER_VOICE, L("SANA の声", "Character voice"), true, _settings.characterVoice);
  }
  menu.addSeparator();
  menu.addItem(MENU_COPY_PROMPT, L("AI に渡す文をコピー", "Copy prompt"));
  menu.addItem(MENU_PASTE_JSON, L("AI の答え（JSON）を貼る", "Paste JSON"));
  menu.addSeparator();
  menu.addItem(MENU_SETTINGS, L("詳しい設定", "More settings"));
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
                       if (result == MENU_SETTINGS) {
                         safe->showScreen(Screen::Settings);
                         return;
                       }
                       auto s = safe->settings();
                       if (result >= MENU_SCALE_BASE && result < MENU_SCALE_BASE + (int)std::size(SCALE_PERCENTS)) {
                         s.scale = (float)SCALE_PERCENTS[result - MENU_SCALE_BASE] / 100.0f;
                       } else if (result == MENU_SHOW_KEYBOARD) {
                         s.showKeyboard = !s.showKeyboard;
                       } else if (result == MENU_CHARACTER_VOICE) {
                         s.characterVoice = !s.characterVoice;
                       }
                       safe->applySettings(s);
                     });
}
