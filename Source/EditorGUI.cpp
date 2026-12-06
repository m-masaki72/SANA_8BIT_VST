#include "EditorGUI.h"

#include "PluginProcessor.h"

namespace {
const float KEY_WIDTH = 32.0f;
const float KEY_SCROLL_WIDTH = 32.0f;
const std::int32_t PANEL_MARGIN = 3;
const std::int32_t PAGE_BUTTON_HEIGHT = 40;
const std::int32_t PAGE_BUTTON_WIDTH = 100;
const std::int32_t TOOL_BUTTON_WIDTH = 64;
const std::int32_t SCOPE_HEIGHT = 110;
const std::int32_t AI_BAR_HEIGHT = 60;
const std::int32_t CHARACTER_WIDTH = 300;

// 表示メニューの項目 ID
const int SCALE_PERCENTS[] = {75, 100, 125, 150, 175, 200};
const int MENU_SCALE_BASE = 1;
const int MENU_THEME_BASE = 100;
const int MENU_SHOW_SCOPE = 200;
const int MENU_SHOW_KEYBOARD = 201;
const int MENU_SHOW_CHARACTER = 202;
const int MENU_CHARACTER_VOICE = 203;
}  // namespace

EditorGUI::EditorGUI(PluginProcessor& p, File settingsFile)
    : AudioProcessorEditor(&p),
      _settingsFile(std::move(settingsFile)),
      _settings(sana_gui::EditorSettings::load(_settingsFile)),
      _keyboard(p.getKeyboardState(), MidiKeyboardComponent::Orientation::horizontalKeyboard),
      _oscillatorButton("Oscillator", this),
      _effectsButton("Effects", this),
      _layerButton("Layer", this),
      _presetBar(p),
      _aiBar(p),
      _scope(p.getAudioBufferQueue()),
      _character(p.getPlayMonitor(), sana_gui::CharacterLines::builtIn()),
      _oscillatorPage(p),
      _effectsPage(p),
      _layerPage(p) {
  addAndMakeVisible(_content);

  _keyboard.setKeyWidth(KEY_WIDTH);
  _keyboard.setScrollButtonWidth((int)KEY_SCROLL_WIDTH);
  _viewButton.onClick = [this] { showViewMenu(); };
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
  _aiBar.setInstallIdFile(_settingsFile.getSiblingFile("ai.settings"));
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
  _aiBar.onScopeChanged = [this](int scope) {
    auto settings = _settings;
    settings.aiScope = scope;
    applySettings(settings);
  };

  for (auto* c : std::initializer_list<Component*>{&_keyboard, &_oscillatorButton, &_effectsButton, &_layerButton,
                                                   &_viewButton, &_undoButton, &_redoButton, &_presetBar, &_aiBar, &_scope, &_character,
                                                   &_oscillatorPage, &_effectsPage, &_layerPage}) {
    _content.addAndMakeVisible(c);
  }

  _lookAndFeel.applyTheme(_settings.theme);
  setLookAndFeel(&_lookAndFeel);

  showPage(Page::Oscillator);
  applySettings(_settings);
}

EditorGUI::~EditorGUI() { setLookAndFeel(nullptr); }

Rectangle<int> EditorGUI::baseBounds(const sana_gui::EditorSettings& settings) {
  return {BASE_WIDTH, BASE_HEIGHT + (settings.showKeyboard ? KEY_HEIGHT : 0)};
}

void EditorGUI::applySettings(const sana_gui::EditorSettings& settings) {
  // 範囲外の値はファイルから読んだときと同じ扱いにする
  const auto checked = sana_gui::EditorSettings::fromXml(settings.toXml().get());
  const bool changed = checked != _settings;
  _settings = checked;

  if (_lookAndFeel.currentTheme() != _settings.theme) {
    _lookAndFeel.applyTheme(_settings.theme);
    sendLookAndFeelChange();
  }
  _scope.setVisible(_settings.showScope);
  _character.setVisible(_settings.showCharacter);
  _aiBar.setScope(_settings.aiScope);
  _keyboard.setVisible(_settings.showKeyboard);

  const auto base = baseBounds(_settings);
  setSize(roundToInt((float)base.getWidth() * _settings.scale), roundToInt((float)base.getHeight() * _settings.scale));
  resized();  // 大きさが同じでも並べ直す（表示の切り替えだけのとき）
  repaint();

  if (changed) {
    _settings.save(_settingsFile);
  }
}

void EditorGUI::showPage(Page page) {
  _page = page;
  _oscillatorButton.setToggleState(page == Page::Oscillator);
  _effectsButton.setToggleState(page == Page::Effects);
  _layerButton.setToggleState(page == Page::Layer);
  _oscillatorPage.setVisible(page == Page::Oscillator);
  _effectsPage.setVisible(page == Page::Effects);
  _layerPage.setVisible(page == Page::Layer);
}

void EditorGUI::paint(Graphics& g) { g.fillAll(sana_gui::colourOf(*this, sana_gui::backgroundColourId)); }

void EditorGUI::Content::paint(Graphics& g) {
  g.fillAll(sana_gui::colourOf(*this, sana_gui::backgroundColourId));
  g.setColour(sana_gui::colourOf(*this, sana_gui::versionTextColourId));
  g.setFont(Font(FontOptions(32.0f, Font::bold)));
  g.drawFittedText(String("Version ") + JucePlugin_VersionString, getLocalBounds(), Justification::topRight, 1);
}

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
    auto area = bounds.removeFromTop(PAGE_BUTTON_HEIGHT);
    _oscillatorButton.setBounds(area.removeFromLeft(PAGE_BUTTON_WIDTH));
    _effectsButton.setBounds(area.removeFromLeft(PAGE_BUTTON_WIDTH));
    _layerButton.setBounds(area.removeFromLeft(PAGE_BUTTON_WIDTH));
    _viewButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(2));
    _undoButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(2));
    _redoButton.setBounds(area.removeFromLeft(TOOL_BUTTON_WIDTH).reduced(2));
    _presetBar.setBounds(area.reduced(4, 4));
  }
  _aiBar.setBounds(bounds.removeFromTop(AI_BAR_HEIGHT).reduced(PANEL_MARGIN, 0));
  // 下の帯: スコープと、その右にキャラクター（どちらかがあれば帯を取る）
  if (_settings.showScope || _settings.showCharacter) {
    auto strip = bounds.removeFromBottom(SCOPE_HEIGHT);
    if (_settings.showCharacter) {
      _character.setBounds(_settings.showScope ? strip.removeFromRight(CHARACTER_WIDTH)
                                               : strip.removeFromLeft(CHARACTER_WIDTH));
    }
    if (_settings.showScope) {
      _scope.setBounds(strip.reduced(PANEL_MARGIN));
    }
  }
  for (auto* page : std::initializer_list<Component*>{&_oscillatorPage, &_effectsPage, &_layerPage}) {
    page->setBounds(bounds);
  }
}

void EditorGUI::buttonClicked(Button* button) {
  if (button == &_oscillatorButton.button) {
    showPage(Page::Oscillator);
  } else if (button == &_effectsButton.button) {
    showPage(Page::Effects);
  } else if (button == &_layerButton.button) {
    showPage(Page::Layer);
  }
}

void EditorGUI::showViewMenu() {
  PopupMenu scaleMenu;
  for (int i = 0; i < (int)std::size(SCALE_PERCENTS); ++i) {
    const int percent = SCALE_PERCENTS[i];
    scaleMenu.addItem(MENU_SCALE_BASE + i, String(percent) + " %", true,
                      roundToInt(_settings.scale * 100.0f) == percent);
  }
  PopupMenu themeMenu;
  for (int i = 0; i < sana_gui::THEME_COUNT; ++i) {
    const auto id = (sana_gui::ThemeId)i;
    themeMenu.addItem(MENU_THEME_BASE + i, sana_gui::themeName(id), true, _settings.theme == id);
  }
  PopupMenu menu;
  menu.addSubMenu("Size", scaleMenu);
  menu.addSubMenu("Theme", themeMenu);
  menu.addItem(MENU_SHOW_SCOPE, "Show scope", true, _settings.showScope);
  menu.addItem(MENU_SHOW_KEYBOARD, "Show keyboard", true, _settings.showKeyboard);
  menu.addItem(MENU_SHOW_CHARACTER, "Show character", true, _settings.showCharacter);
  if (_voiceAvailable) {
    menu.addItem(MENU_CHARACTER_VOICE, "Character voice", _settings.showCharacter, _settings.characterVoice);
  }

  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&_viewButton),
                     [safe = Component::SafePointer<EditorGUI>(this)](int result) {
                       if (safe == nullptr || result == 0) {
                         return;
                       }
                       auto s = safe->settings();
                       if (result >= MENU_SCALE_BASE && result < MENU_SCALE_BASE + (int)std::size(SCALE_PERCENTS)) {
                         s.scale = (float)SCALE_PERCENTS[result - MENU_SCALE_BASE] / 100.0f;
                       } else if (result >= MENU_THEME_BASE && result < MENU_THEME_BASE + sana_gui::THEME_COUNT) {
                         s.theme = (sana_gui::ThemeId)(result - MENU_THEME_BASE);
                       } else if (result == MENU_SHOW_SCOPE) {
                         s.showScope = !s.showScope;
                       } else if (result == MENU_SHOW_KEYBOARD) {
                         s.showKeyboard = !s.showKeyboard;
                       } else if (result == MENU_SHOW_CHARACTER) {
                         s.showCharacter = !s.showCharacter;
                       } else if (result == MENU_CHARACTER_VOICE) {
                         s.characterVoice = !s.characterVoice;
                       }
                       safe->applySettings(s);
                     });
}
