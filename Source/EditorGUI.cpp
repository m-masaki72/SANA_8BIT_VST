#include "EditorGUI.h"

#include "PluginProcessor.h"

namespace {
const float KEY_WIDTH = 32.0f;
const float KEY_SCROLL_WIDTH = 32.0f;
const std::int32_t PANEL_MARGIN = 3;
const std::int32_t PAGE_BUTTON_HEIGHT = 40;
const std::int32_t PAGE_BUTTON_WIDTH = 80;

// 表示メニューの項目 ID
const int SCALE_PERCENTS[] = {75, 100, 125, 150, 175, 200};
const int MENU_SCALE_BASE = 1;
const int MENU_THEME_BASE = 100;
const int MENU_SHOW_SCOPE = 200;
const int MENU_SHOW_KEYBOARD = 201;
}  // namespace

EditorGUI::EditorGUI(PluginProcessor& p, File settingsFile)
    : AudioProcessorEditor(&p),
      _settingsFile(std::move(settingsFile)),
      _settings(sana_gui::EditorSettings::load(_settingsFile)),
      _keyboard(p.getKeyboardState(), MidiKeyboardComponent::Orientation::horizontalKeyboard),
      _waveButton("Wave", this),
      _effectsButton("Effects", this),
      _scope(p.getAudioBufferQueue()),
      _chipOsc(&p.chipOscParameters),
      _wavePage(p),
      _effectsPage(p) {
  addAndMakeVisible(_content);

  _keyboard.setKeyWidth(KEY_WIDTH);
  _keyboard.setScrollButtonWidth((int)KEY_SCROLL_WIDTH);
  _viewButton.onClick = [this] { showViewMenu(); };

  for (auto* c : std::initializer_list<Component*>{&_keyboard, &_waveButton, &_effectsButton, &_viewButton, &_chipOsc,
                                                   &_scope, &_wavePage, &_effectsPage}) {
    _content.addAndMakeVisible(c);
  }

  _lookAndFeel.applyTheme(_settings.theme);
  setLookAndFeel(&_lookAndFeel);

  showPage(Page::Wave);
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
  _waveButton.setToggleState(page == Page::Wave);
  _effectsButton.setToggleState(page == Page::Effects);
  _wavePage.setVisible(page == Page::Wave);
  _effectsPage.setVisible(page == Page::Effects);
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
    _waveButton.setBounds(area.removeFromLeft(PAGE_BUTTON_WIDTH));
    _effectsButton.setBounds(area.removeFromLeft(PAGE_BUTTON_WIDTH));
    _viewButton.setBounds(area.removeFromLeft(PAGE_BUTTON_WIDTH).reduced(2));
  }
  {
    auto left = bounds.removeFromLeft((int)((float)bounds.getWidth() * 0.45f));
    if (_settings.showScope) {
      _chipOsc.setBounds(left.removeFromTop((int)((float)left.getHeight() * 0.6f)).reduced(PANEL_MARGIN));
      _scope.setBounds(left.reduced(PANEL_MARGIN));
    } else {
      _chipOsc.setBounds(left.reduced(PANEL_MARGIN));
    }
  }
  _wavePage.setBounds(bounds);
  _effectsPage.setBounds(bounds);
}

void EditorGUI::buttonClicked(Button* button) {
  if (button == &_waveButton.button) {
    showPage(Page::Wave);
  } else if (button == &_effectsButton.button) {
    showPage(Page::Effects);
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
                       }
                       safe->applySettings(s);
                     });
}
