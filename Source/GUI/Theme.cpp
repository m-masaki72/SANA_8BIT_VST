#include "Theme.h"

#include "BinaryData.h"
#include "Console.h"

namespace sana_gui {

namespace {
const char* const THEME_NAMES[] = {
#define SANA_THEME_NAME(id, name) name,
    SANA_THEMES(SANA_THEME_NAME)
#undef SANA_THEME_NAME
};
}  // namespace

String themeName(ThemeId id) {
  const int index = (int)id;
  return index >= 0 && index < THEME_COUNT ? String(THEME_NAMES[index]) : String();
}

ThemeId themeFromName(const String& name) {
  for (int i = 0; i < THEME_COUNT; ++i) {
    if (name == THEME_NAMES[i]) {
      return (ThemeId)i;
    }
  }
  return DEFAULT_THEME;
}

namespace {
// 筐体の色から残りの色を作る（携帯ゲーム機のテーマで共通）
Theme consoleTheme(Theme t) {
  t.background = t.shell;
  t.panelOutline = t.edge;
  t.text = t.silk;
  t.grid = t.tray;
  t.accent = t.light;
  t.scopeLine = t.light;
  t.scopeAxis = t.lightFaint;
  t.pageButton = t.keyBottom;
  t.pageButtonOn = t.keyOn;
  t.widgetBackground = t.lcd;
  t.widgetOutline = t.edge;
  t.sliderTrack = t.light;
  t.sliderThumb = t.keyTop;
  t.sliderBackground = t.tray;
  t.layer1 = t.light;
  t.ok = t.light;
  t.focus = t.mark;
  return t;
}

// 液晶は緑（E4 と同じ）
void greenLcd(Theme& t) {
  t.lcd = Colour(0xff0c1a10);
  t.light = Colour(0xff45f05b);
  t.lightDim = Colour(0xff36ad48);
  t.lightFaint = Colour(0xff244a2c);
  t.lightText = Colour(0xffe2ffe6);
}

// 橙のキー・紫の淡いキー（E4 と同じ）
void orangePrimary(Theme& t) {
  t.primary = Colour(0xfff59a23);
  t.primarySide = Colour(0xff8f4300);
}

void lilacKeys(Theme& t) {
  t.keyTop = Colour(0xffd3ccfa);
  t.keyBottom = Colour(0xffa59be8);
  t.keySide = Colour(0xff3a2f86);
  t.keyText = Colour(0xff1e1846);
  t.keyOn = Colour(0xff5045b4);
  t.keyOnText = Colours::white;
}

// 夜: 墨色の筐体（design_canvas の R4）
Theme charcoalTheme() {
  Theme t;
  t.shell = Colour(0xff2a2a30);
  t.tray = Colour(0xff1a1a1f);
  t.edge = Colour(0xff4a4a55);
  t.silk = Colour(0xffe6e5ee);
  t.keyTop = Colour(0xff5a5966);
  t.keyBottom = Colour(0xff44434c);
  t.keySide = Colour(0xff17171b);
  t.keyText = Colour(0xffeeedf3);
  t.keyOn = Colour(0xff5e52c2);
  t.keyOnText = Colours::white;
  t.keyOff = Colour(0xff323238);
  t.keyOffText = Colour(0xffa9a8b3);
  orangePrimary(t);
  t.mark = Colour(0xfffff3dc);
  t.bezel = Colour(0xff111114);
  t.cartridge = Colour(0xff55545c);  // 夜は濃い灰色のカートリッジ
  greenLcd(t);
  t = consoleTheme(t);
  t.panelTitle = Colour(0xffc8c7d2);
  t.layer2 = t.primary;
  t.ai = Colour(0xffffe066);
  t.flowLine = t.light;
  return t;
}

// 昼: 象牙色の筐体に紫のキー（R5）。字と流れの線は濃い紫
Theme ivoryTheme() {
  Theme t;
  t.shell = Colour(0xfff3ebd8);
  t.tray = Colour(0xffdccfb0);
  t.edge = Colour(0xffc4b48e);
  t.silk = Colour(0xff2e2670);
  t.keyTop = Colour(0xff7066d2);
  t.keyBottom = Colour(0xff574cba);
  t.keySide = Colour(0xff2e2670);
  t.keyText = Colours::white;
  t.keyOn = Colour(0xff2e2670);
  t.keyOnText = Colours::white;
  t.keyOff = Colour(0xffe2d7bc);
  t.keyOffText = Colour(0xff8a7f63);
  orangePrimary(t);
  t.mark = Colour(0xff2e2670);
  t.bezel = Colour(0xff2a2363);
  greenLcd(t);
  t = consoleTheme(t);
  t.panelTitle = Colour(0xff574cba);
  t.layer2 = t.primary;
  t.ai = Colour(0xffffe066);
  t.flowLine = Colour(0xff574cba);
  return t;
}

// 遊び: 透けた紫の筐体の中に配線が見える（R3）
Theme skeletonTheme() {
  Theme t;
  t.shell = Colour(0xff3a3078);
  t.tray = Colour(0xff1e1756);
  t.edge = Colour(0xff6a5fc0);
  t.silk = Colour(0xffeceaf7);
  lilacKeys(t);
  t.keyOff = Colour(0xff2f2770);
  t.keyOffText = Colour(0xffcfc8f5);
  orangePrimary(t);
  t.mark = Colour(0xfffff3dc);
  t.bezel = Colour(0xff140f38);
  greenLcd(t);
  t.trace = Colour(0xff3ccf6a).withAlpha(0.45f);
  t = consoleTheme(t);
  t.panelTitle = Colour(0xffdad8ea);
  t.layer2 = t.primary;
  t.ai = Colour(0xffffe066);
  t.flowLine = t.light;
  return t;
}

// 予備: 緑の筐体に琥珀の液晶（R1）。琥珀と混ざらないよう、レイヤー 2 は藤色・AI は水色
Theme forestTheme() {
  Theme t;
  t.shell = Colour(0xff1f5236);
  t.tray = Colour(0xff123522);
  t.edge = Colour(0xff3f7a58);
  t.silk = Colour(0xffe8f2ea);
  lilacKeys(t);
  t.keyTop = Colour(0xffd8d2fb);
  t.keyBottom = Colour(0xffb0a6ef);
  t.keyOn = Colour(0xff5e52c2);
  t.keyOff = Colour(0xff2a5e40);
  t.keyOffText = Colour(0xffc4dccb);
  orangePrimary(t);
  t.mark = Colour(0xfffff3dc);
  t.bezel = Colour(0xff0b2214);
  t.lcd = Colour(0xff1a1006);
  t.light = Colour(0xffffb347);
  t.lightDim = Colour(0xffc0802e);
  t.lightFaint = Colour(0xff4f3516);
  t.lightText = Colour(0xfffff0d8);
  t = consoleTheme(t);
  t.panelTitle = Colour(0xffd0e4d6);
  t.layer2 = Colour(0xffb0a6ef);
  t.ai = Colour(0xff7fe3ff);
  t.flowLine = t.light;
  return t;
}

// 紫の携帯ゲーム機（G21。design_canvas の E4）
Theme handheldTheme() {
  Theme t;
  t.shell = Colour(0xff463c96);
  t.tray = Colour(0xff2a2363);
  t.edge = Colour(0xff6a5fc0);
  t.silk = Colour(0xffeceaf7);
  t.keyTop = Colour(0xffd3ccfa);
  t.keyBottom = Colour(0xffa59be8);
  t.keySide = Colour(0xff3a2f86);
  t.keyText = Colour(0xff1e1846);
  t.keyOn = Colour(0xff5045b4);
  t.keyOnText = Colours::white;
  t.keyOff = Colour(0xff3d3488);
  t.keyOffText = Colour(0xffcfc8f5);
  t.primary = Colour(0xfff59a23);
  t.primarySide = Colour(0xff8f4300);
  t.mark = Colour(0xfffff3dc);
  t.bezel = Colour(0xff1b1642);
  t.lcd = Colour(0xff0c1a10);
  t.light = Colour(0xff45f05b);
  t.lightDim = Colour(0xff36ad48);
  t.lightFaint = Colour(0xff244a2c);
  t.lightText = Colour(0xffe2ffe6);
  t = consoleTheme(t);
  t.panelTitle = Colour(0xffdad8ea);
  t.layer2 = t.primary;
  t.ai = Colour(0xffffe066);
  t.flowLine = t.light;
  return t;
}

// 筐体の色を持たない昔のテーマは、今の色から筐体を作る
Theme withConsole(Theme t) {
  t.shell = t.background;
  t.tray = t.background.darker(0.3f);
  t.edge = t.panelOutline;
  t.silk = t.text;
  t.keyBottom = t.pageButton;
  t.keyTop = t.pageButton.brighter(0.25f);
  t.keySide = t.pageButton.darker(0.6f);
  t.keyText = t.text;
  t.keyOn = t.pageButtonOn;
  t.keyOnText = t.text;
  t.keyOff = t.background;
  t.keyOffText = t.panelTitle;
  t.primary = t.layer2;
  t.primarySide = t.layer2.darker(0.6f);
  t.mark = t.focus;
  t.bezel = t.background.darker(0.5f);
  t.lcd = t.widgetBackground;
  t.light = t.accent;
  t.lightDim = t.accent.darker(0.4f);
  t.lightFaint = t.grid;
  t.lightText = t.text;
  return t;
}

Theme legacyTheme(ThemeId id) {
  Theme t;
  switch (id) {
    case ThemeId::NES:
      t.background = Colour(0xff1c1c1c);
      t.panelOutline = Colour(0xfff83800);
      t.panelTitle = Colour(0xfffca044);
      t.text = Colours::white;
      t.grid = Colour(0xff7c7c7c);
      t.accent = Colour(0xfff83800);
      t.scopeLine = Colour(0xff3cbcfc);
      t.scopeAxis = Colour(0xff7c7c7c);
      t.pageButton = Colour(0xffa80020);
      t.pageButtonOn = Colour(0xff580010);
      t.widgetBackground = Colours::black;
      t.widgetOutline = Colour(0xffbcbcbc);
      t.sliderTrack = Colour(0xfff87858);
      t.sliderThumb = Colour(0xfffca044);
      t.sliderBackground = Colour(0xff3c3c3c);
      t.layer1 = Colour(0xff3cbcfc);
      t.layer2 = Colour(0xfffca044);
      t.ai = Colour(0xfff8d878);
      t.ok = Colour(0xffb8f818);
      t.flowLine = Colour(0xffbcbcbc);
      t.focus = Colours::white;
      return t;
    case ThemeId::GameBoy:
      t.background = Colour(0xff0f380f);
      t.panelOutline = Colour(0xff8bac0f);
      t.panelTitle = Colour(0xff9bbc0f);
      t.text = Colour(0xff9bbc0f);
      t.grid = Colour(0xff306230);
      t.accent = Colour(0xff8bac0f);
      t.scopeLine = Colour(0xff9bbc0f);
      t.scopeAxis = Colour(0xff306230);
      t.pageButton = Colour(0xff306230);
      t.pageButtonOn = Colour(0xff0a260a);
      t.widgetBackground = Colour(0xff0a260a);
      t.widgetOutline = Colour(0xff8bac0f);
      t.sliderTrack = Colour(0xff8bac0f);
      t.sliderThumb = Colour(0xff9bbc0f);
      t.sliderBackground = Colour(0xff306230);
      t.layer1 = Colour(0xff9bbc0f);
      t.layer2 = Colour(0xffe0f8d0);
      t.ai = Colour(0xffe0f8d0);
      t.ok = Colour(0xff9bbc0f);
      t.flowLine = Colour(0xff8bac0f);
      t.focus = Colour(0xffe0f8d0);
      return t;
    case ThemeId::Dark:
      t.background = Colour(0xff18181c);
      t.panelOutline = Colour(0xff5a5a6e);
      t.panelTitle = Colour(0xffc8c8dc);
      t.text = Colours::white;
      t.grid = Colour(0xff46464f);
      t.accent = Colour(0xff00c8ff);
      t.scopeLine = Colour(0xff00dca0);
      t.scopeAxis = Colour(0xff46464f);
      t.pageButton = Colour(0xff32323c);
      t.pageButtonOn = Colour(0xff141418);
      t.widgetBackground = Colour(0xff0c0c0e);
      t.widgetOutline = Colour(0xff5a5a6e);
      t.sliderTrack = Colour(0xff00aadc);
      t.sliderThumb = Colour(0xff78dcff);
      t.sliderBackground = Colour(0xff3c3c46);
      t.layer1 = Colour(0xff00c8ff);
      t.layer2 = Colour(0xffffa040);
      t.ai = Colour(0xffffd84a);
      t.ok = Colour(0xff00dca0);
      t.flowLine = Colour(0xff5a5a6e);
      t.focus = Colours::white;
      return t;
    case ThemeId::Night:
      // SANA Night（docs/V3_GUI_REDESIGN_PLAN.md §7）
      t.background = Colour(0xff17142b);
      t.panelOutline = Colour(0xff6a62a8);
      t.panelTitle = Colour(0xffb9b2d9);
      t.text = Colour(0xffede8ff);
      t.grid = Colour(0xff3a3460);
      t.accent = Colour(0xff7be08a);
      t.scopeLine = Colour(0xff7be08a);
      t.scopeAxis = Colour(0xff3a3460);
      t.pageButton = Colour(0xff2c2750);
      t.pageButtonOn = Colour(0xff211d3a);
      t.widgetBackground = Colour(0xff211d3a);
      t.widgetOutline = Colour(0xff6a62a8);
      t.sliderTrack = Colour(0xff8fe3f0);
      t.sliderThumb = Colour(0xffede8ff);
      t.sliderBackground = Colour(0xff2c2750);
      t.layer1 = Colour(0xff8fe3f0);
      t.layer2 = Colour(0xffff7a59);
      t.ai = Colour(0xfff2c94c);
      t.ok = Colour(0xff7be08a);
      t.flowLine = Colour(0xff8a82c6);
      t.focus = Colour(0xffd8ccff);
      return t;
    case ThemeId::Handheld:
    case ThemeId::Charcoal:
    case ThemeId::Ivory:
    case ThemeId::Skeleton:
    case ThemeId::Forest:
    case ThemeId::Purple:
    case ThemeId::Count:
      break;
  }
  // v2 の見た目と同じ色
  t.background = Colour(60, 14, 60);
  t.panelOutline = Colours::orange;
  t.panelTitle = Colours::orange;
  t.text = Colours::white;
  t.grid = Colours::white;
  t.accent = Colours::lime;
  t.scopeLine = Colours::cyan;
  t.scopeAxis = Colour(240, 100, 240);
  t.pageButton = Colours::rebeccapurple;
  t.pageButtonOn = Colours::rebeccapurple.darker().darker();
  t.widgetBackground = Colours::black;
  t.widgetOutline = Colours::lightgrey;
  t.sliderTrack = Colours::lightgreen;
  t.sliderThumb = Colours::greenyellow;
  t.sliderBackground = Colours::white;
  t.layer1 = Colours::cyan;
  t.layer2 = Colours::orange;
  t.ai = Colours::yellow;
  t.ok = Colours::lime;
  t.flowLine = Colours::orange;
  t.focus = Colours::white;
  return t;
}
}  // namespace

Theme themeOf(ThemeId id) {
  switch (id) {
    case ThemeId::Handheld: return handheldTheme();
    case ThemeId::Charcoal: return charcoalTheme();
    case ThemeId::Ivory: return ivoryTheme();
    case ThemeId::Skeleton: return skeletonTheme();
    case ThemeId::Forest: return forestTheme();
    case ThemeId::Night:
    case ThemeId::Purple:
    case ThemeId::NES:
    case ThemeId::GameBoy:
    case ThemeId::Dark:
    case ThemeId::Count:
      break;
  }
  return withConsole(legacyTheme(id));
}

bool isConsoleTheme(ThemeId id) {
  return std::find(std::begin(CONSOLE_THEMES), std::end(CONSOLE_THEMES), id) != std::end(CONSOLE_THEMES);
}

Theme onScreen(const Theme& t) {
  Theme s = t;
  s.background = t.lcd;
  s.panelOutline = t.lightFaint;
  s.panelTitle = t.lightDim;
  s.text = t.lightText;
  s.grid = t.lightFaint;
  s.accent = t.light;
  s.scopeLine = t.light;
  s.scopeAxis = t.lightFaint;
  s.pageButton = t.lcd.interpolatedWith(t.light, 0.12f);
  s.pageButtonOn = t.light;
  s.widgetBackground = t.lcd.darker(0.4f);
  s.widgetOutline = t.lightFaint;
  s.sliderTrack = t.light;
  s.sliderThumb = t.lightText;
  s.sliderBackground = t.lcd.interpolatedWith(t.lightFaint, 0.35f);
  s.layer1 = t.light;
  s.layer2 = t.layer2;
  s.ok = t.light;
  s.flowLine = t.lightDim;
  s.focus = t.lightText;
  return s;
}

Colour themeColour(const Theme& t, int colourId) {
  switch (colourId) {
    case backgroundColourId: return t.background;
    case panelOutlineColourId: return t.panelOutline;
    case panelTitleColourId: return t.panelTitle;
    case gridColourId: return t.grid;
    case accentColourId: return t.accent;
    case scopeLineColourId: return t.scopeLine;
    case scopeAxisColourId: return t.scopeAxis;
    case pageButtonColourId: return t.pageButton;
    case pageButtonOnColourId: return t.pageButtonOn;
    case versionTextColourId: return t.text;
    case layer1AccentColourId: return t.layer1;
    case layer2AccentColourId: return t.layer2;
    case aiAccentColourId: return t.ai;
    case okAccentColourId: return t.ok;
    case flowLineColourId: return t.flowLine;
    case focusColourId: return t.focus;
    case shellColourId: return t.shell;
    case trayColourId: return t.tray;
    case edgeColourId: return t.edge;
    case silkColourId: return t.silk;
    case keyTopColourId: return t.keyTop;
    case keyBottomColourId: return t.keyBottom;
    case keySideColourId: return t.keySide;
    case keyTextColourId: return t.keyText;
    case keyOnColourId: return t.keyOn;
    case keyOnTextColourId: return t.keyOnText;
    case keyOffColourId: return t.keyOff;
    case keyOffTextColourId: return t.keyOffText;
    case primaryColourId: return t.primary;
    case primarySideColourId: return t.primarySide;
    case markColourId: return t.mark;
    case bezelColourId: return t.bezel;
    case lcdColourId: return t.lcd;
    case lightColourId: return t.light;
    case lightDimColourId: return t.lightDim;
    case lightFaintColourId: return t.lightFaint;
    case lightTextColourId: return t.lightText;
    case cartridgeColourId: return t.cartridge;
    case paperColourId: return t.paper;
    case inkColourId: return t.ink;
    case traceColourId: return t.trace;
    default: break;
  }
  jassertfalse;  // SANA の色 ID ではない
  return Colours::black;
}

Colour colourOf(const Component& component, int colourId) {
  if (component.isColourSpecified(colourId) || component.getLookAndFeel().isColourSpecified(colourId)) {
    return component.findColour(colourId);
  }
  static const Theme fallback = themeOf(DEFAULT_THEME);
  return themeColour(fallback, colourId);
}

DotTypeface::DotTypeface()
    : typeface(Typeface::createSystemTypefaceFor(BinaryData::DotGothic16Regular_ttf,
                                                 (size_t)BinaryData::DotGothic16Regular_ttfSize)) {}

Font dotFont(float height) {
  SharedResourcePointer<DotTypeface> dot;
  if (dot->typeface == nullptr) {
    return Font(FontOptions(height, Font::bold));
  }
  return Font(FontOptions(dot->typeface).withHeight(height));
}

ShellTypeface::ShellTypeface()
    : medium(Typeface::createSystemTypefaceFor(BinaryData::MPLUS1pMedium_ttf, (size_t)BinaryData::MPLUS1pMedium_ttfSize)),
      bold(Typeface::createSystemTypefaceFor(BinaryData::MPLUS1pBold_ttf, (size_t)BinaryData::MPLUS1pBold_ttfSize)) {}

Font shellFont(float height, bool bold) {
  SharedResourcePointer<ShellTypeface> shell;
  const auto& typeface = bold ? shell->bold : shell->medium;
  if (typeface == nullptr) {
    return Font(FontOptions(height, bold ? Font::bold : Font::plain));
  }
  return Font(FontOptions(typeface).withHeight(height));
}

Font smallFont(float height) { return shellFont(height, false); }

void SanaLookAndFeel::applyTheme(ThemeId id) {
  _theme = id;
  const auto t = _surface == Surface::Screen ? onScreen(themeOf(id)) : themeOf(id);
  setColourScheme(id == ThemeId::Purple ? getLightColourScheme() : getDarkColourScheme());

  for (int colourId = FIRST_COLOUR_ID; colourId <= LAST_COLOUR_ID; ++colourId) {
    setColour(colourId, themeColour(t, colourId));
  }

  const bool shell = _surface == Surface::Shell;
  setColour(TextButton::buttonColourId, shell ? t.keyBottom : t.pageButton);
  setColour(TextButton::buttonOnColourId, shell ? t.keyBottom : t.pageButton);
  setColour(TextButton::textColourOffId, shell ? t.keyText : t.light);
  setColour(TextButton::textColourOnId, shell ? t.keyOnText : t.lcd);
  setColour(TextEditor::textColourId, t.lightText);
  setColour(TextEditor::highlightColourId, t.light.withAlpha(0.35f));
  setColour(CaretComponent::caretColourId, t.light);

  setColour(Slider::trackColourId, t.sliderTrack);
  setColour(Slider::thumbColourId, t.sliderThumb);
  setColour(Slider::backgroundColourId, t.sliderBackground);
  setColour(Slider::textBoxBackgroundColourId, t.widgetBackground);
  setColour(Slider::textBoxTextColourId, t.text);

  setColour(ToggleButton::textColourId, t.text);
  setColour(ToggleButton::tickColourId, t.text);
  setColour(ToggleButton::tickDisabledColourId, Colours::grey);

  setColour(ComboBox::arrowColourId, t.text);
  setColour(ComboBox::backgroundColourId, t.widgetBackground);
  setColour(ComboBox::buttonColourId, t.text);
  setColour(ComboBox::focusedOutlineColourId, t.text);
  setColour(ComboBox::outlineColourId, t.widgetOutline);
  setColour(ComboBox::textColourId, t.text);

  setColour(Label::textColourId, t.text);

  // 選ばれたトグルのランプ・メニューの選択・ツールチップ
  setColour(ToggleButton::tickColourId, t.accent);
  setColour(PopupMenu::backgroundColourId, t.widgetBackground);
  setColour(PopupMenu::textColourId, t.text);
  setColour(PopupMenu::headerTextColourId, t.panelTitle);
  setColour(PopupMenu::highlightedBackgroundColourId, t.pageButton);
  setColour(PopupMenu::highlightedTextColourId, t.text);
  setColour(TooltipWindow::backgroundColourId, t.widgetBackground);
  setColour(TooltipWindow::textColourId, t.text);
  setColour(TooltipWindow::outlineColourId, t.accent);
  setColour(TextEditor::backgroundColourId, t.lcd);
  setColour(TextEditor::outlineColourId, shell ? t.bezel : t.widgetOutline);
  setColour(TextEditor::focusedOutlineColourId, t.light);
  // 鍵盤: 真っ白にせず画面になじませる（白鍵は明るい方の色、黒鍵は暗い方の色。明るい筐体では入れ替わる）
  const bool lightShell = t.background.getPerceivedBrightness() > t.text.getPerceivedBrightness();
  const auto paleKey = lightShell ? t.background.interpolatedWith(Colours::white, 0.4f)
                                  : t.text.interpolatedWith(t.panelTitle, 0.6f);
  const auto darkKey = lightShell ? t.text : t.background;
  setColour(MidiKeyboardComponent::whiteNoteColourId, paleKey);
  setColour(MidiKeyboardComponent::blackNoteColourId, darkKey);  // JUCE が上を少し明るく塗る
  setColour(MidiKeyboardComponent::keySeparatorLineColourId, darkKey);
  setColour(MidiKeyboardComponent::mouseOverKeyOverlayColourId, t.accent.withAlpha(0.3f));
  setColour(MidiKeyboardComponent::keyDownOverlayColourId, t.accent.withAlpha(0.7f));
  setColour(MidiKeyboardComponent::textLabelColourId, darkKey);
  setColour(MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
  setColour(MidiKeyboardComponent::upDownButtonBackgroundColourId, t.background);
  setColour(MidiKeyboardComponent::upDownButtonArrowColourId, t.panelTitle);
}

void drawSelection(Graphics& g, Rectangle<float> r, Colour colour) {
  // 色だけに頼らない: 太い枠と、右上の角の三角
  drawPixelFrame(g, r, colour, 2);
  const float size = 18.0f;
  Path corner;
  corner.addTriangle(r.getRight() - size, r.getY(), r.getRight(), r.getY(), r.getRight(), r.getY() + size);
  g.setColour(colour);
  g.fillPath(corner);
}

// ---- ドット絵の部品 ----------------------------------------------------------

namespace {
const Identifier ROLE_PROPERTY{"sanaButtonRole"};
}  // namespace

void setButtonRole(Component& button, ButtonRole role) { button.getProperties().set(ROLE_PROPERTY, (int)role); }

ButtonRole buttonRole(const Component& button) {
  const auto* value = button.getProperties().getVarPointer(ROLE_PROPERTY);
  return value != nullptr ? (ButtonRole)(int)*value : ButtonRole::Action;
}

void drawPixelFrame(Graphics& g, Rectangle<float> r, Colour colour, int thickness) {
  constexpr float D = SanaLookAndFeel::PIXEL;
  g.setColour(colour);
  for (int i = 0; i < thickness; ++i) {
    const auto f = r.reduced(D * (float)i);
    if (f.getWidth() < D * 3 || f.getHeight() < D * 3) {
      return;
    }
    g.fillRect(f.getX() + D, f.getY(), f.getWidth() - D * 2, D);
    g.fillRect(f.getX() + D, f.getBottom() - D, f.getWidth() - D * 2, D);
    g.fillRect(f.getX(), f.getY() + D, D, f.getHeight() - D * 2);
    g.fillRect(f.getRight() - D, f.getY() + D, D, f.getHeight() - D * 2);
  }
}

namespace {
constexpr float PX = SanaLookAndFeel::PIXEL;

// 立体の面: 上と左を明るく、下と右を暗く（inset ならへこみで逆）
void fillBevel(Graphics& g, Rectangle<float> r, Colour base, bool inset) {
  if (r.getWidth() < PX * 2 || r.getHeight() < PX * 2) {
    g.setColour(base);
    g.fillRect(r);
    return;
  }
  const auto light = base.brighter(0.45f);
  const auto dark = base.darker(0.55f);
  g.setColour(base);
  g.fillRect(r);
  g.setColour(inset ? dark : light);
  g.fillRect(r.withHeight(PX));
  g.fillRect(r.withWidth(PX));
  g.setColour(inset ? light : dark);
  g.fillRect(r.withTop(r.getBottom() - PX));
  g.fillRect(r.withLeft(r.getRight() - PX));
}

// 枠＋へこんだ面（入力欄・スライダーの溝）
void drawWell(Graphics& g, Rectangle<float> r, Colour fill, Colour outline) {
  drawPixelFrame(g, r, outline);
  fillBevel(g, r.reduced(PX), fill, true);
}

// ドットの下向き三角（幅 5・3・1 ドット）
void drawPixelArrow(Graphics& g, Point<float> centre, Colour colour) {
  g.setColour(colour);
  for (int row = 0; row < 3; ++row) {
    const float w = PX * (float)(5 - row * 2);
    g.fillRect(centre.x - w / 2.0f, centre.y - PX * 1.5f + PX * (float)row, w, PX);
  }
}

Rectangle<float> snapped(Rectangle<float> r) {
  return {std::round(r.getX()), std::round(r.getY()), std::round(r.getWidth()), std::round(r.getHeight())};
}
}  // namespace

namespace {
// 選ばれているときの色: ボタンに選択色があればそれ、なければ fallback
Colour selectedColour(Button& button, Colour fallback) {
  if (button.isColourSpecified(TextButton::buttonOnColourId) &&
      button.findColour(TextButton::buttonOnColourId) != button.findColour(TextButton::buttonColourId)) {
    return button.findColour(TextButton::buttonOnColourId);
  }
  return fallback;
}

bool isKeycap(Surface surface, ButtonRole role) {
  return surface == Surface::Shell && role != ButtonRole::Display && role != ButtonRole::Cartridge &&
         role != ButtonRole::Dpad;
}

// キーの側面の厚みと、押して沈んだ量（どちらも基準座標の px）
struct KeyDepth {
  float side = 0.0f;
  float sink = 0.0f;
};

KeyDepth keyDepth(const Button& button, bool down) {
  const float side = jlimit(1.0f, 3.0f, std::floor((float)button.getHeight() / 8.0f));
  if (!button.isEnabled()) {
    return {side, side};  // 効かないキーは沈んだまま（影なし）
  }
  if (down) {
    return {side, side};  // 押している間は底まで
  }
  return {side, button.getToggleState() && buttonRole(button) != ButtonRole::Action ? side - 1.0f : 0.0f};
}

Rectangle<float> keyFace(const Button& button, bool down) {
  const auto depth = keyDepth(button, down);
  return button.getLocalBounds().toFloat().withTrimmedTop(depth.sink).withTrimmedBottom(depth.side - depth.sink);
}

float keyRadius(const Button& button) {
  // ほぼ正方形の決定キーは丸いボタン
  if (buttonRole(button) == ButtonRole::Primary && std::abs(button.getWidth() - button.getHeight()) <= 4) {
    return (float)jmin(button.getWidth(), button.getHeight()) / 2.0f;
  }
  if (button.getProperties()[PILL_PROPERTY]) {
    return (float)button.getHeight() / 2.0f;
  }
  return jmin(7.0f, (float)button.getHeight() / 4.0f);
}

// カートリッジの浮き上がり（指を乗せると少し上がり、押すと奥へ沈む）
float cartridgeLift(bool hover, bool down) { return down ? -1.0f : (hover ? 1.0f : 0.0f); }

// ボタンの字（キーは太い普通の字、液晶の中はドット絵の字）
Font buttonFont(const Button& button, Surface surface) {
  if (surface == Surface::Shell && isKeycap(surface, buttonRole(button))) {
    return shellFont(button.getProperties()[PILL_PROPERTY] ? 12.0f : jmin(13.0f, (float)button.getHeight() * 0.45f));
  }
  return button.getHeight() >= 20 ? dotFont(FONT_DOT) : smallFont((float)button.getHeight() * 0.6f);
}
}  // namespace

void SanaLookAndFeel::drawButtonBackground(Graphics& g, Button& button, const Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
  const auto r = button.getLocalBounds().toFloat();
  if (r.getWidth() < PX * 4 || r.getHeight() < PX * 4) {
    g.setColour(backgroundColour);
    g.fillRect(r);
    return;
  }
  const bool hover = shouldDrawButtonAsHighlighted && !shouldDrawButtonAsDown;
  if (buttonRole(button) == ButtonRole::Dpad) {
    // 十字キーの腕: 押すと沈んだ影、指を乗せると少し明るく
    if (shouldDrawButtonAsDown || hover) {
      g.setColour(shouldDrawButtonAsDown ? Colours::black.withAlpha(0.3f) : Colours::white.withAlpha(0.12f));
      g.fillRoundedRectangle(r, 3.0f);
    }
  } else if (buttonRole(button) == ButtonRole::Display) {
    drawDisplay(g, button, hover, shouldDrawButtonAsDown);
  } else if (buttonRole(button) == ButtonRole::Cartridge) {
    console::drawCartridge(g, r, button, cartridgeLift(hover, shouldDrawButtonAsDown), hover);
  } else if (_surface == Surface::Shell) {
    drawKeycap(g, button, backgroundColour, hover, shouldDrawButtonAsDown);
  } else {
    drawScreenButton(g, button, backgroundColour, hover, shouldDrawButtonAsDown);
  }
}

void SanaLookAndFeel::drawKeycap(Graphics& g, Button& button, const Colour& faceColour, bool hover, bool down) {
  const auto r = button.getLocalBounds().toFloat();
  const auto role = buttonRole(button);
  const bool enabled = button.isEnabled();
  const bool on = button.getToggleState() && role != ButtonRole::Action;
  const auto depth = keyDepth(button, down);
  const float radius = keyRadius(button);
  const bool sunk = depth.sink > 0.0f;
  const auto face = r.withTrimmedTop(depth.sink).withTrimmedBottom(depth.side - depth.sink);

  if (!enabled) {
    // 効かないキー: 平らな濃い紫（E4 の .off）
    g.setColour(findColour(keyOffColourId));
    g.fillRoundedRectangle(face, radius);
    return;
  }

  // E4 の .key: 上から 4 段のグラデーション、3px の裾、台に落ちる影
  Colour side = findColour(keySideColourId);
  Colour c0 = findColour(keyTopColourId), c3 = findColour(keyBottomColourId);
  if (button.isColourSpecified(TextButton::buttonColourId) && faceColour != c3) {
    c3 = faceColour;  // 部品が自分の色を持っているとき
    c0 = faceColour.brighter(0.35f);
  }
  Colour c1 = c0.interpolatedWith(c3, 0.4f), c2 = c0.interpolatedWith(c3, 0.72f);
  if (role == ButtonRole::Primary) {
    c3 = findColour(primaryColourId).darker(0.08f);
    c2 = findColour(primaryColourId);
    c1 = c2.brighter(0.2f);
    c0 = c2.brighter(0.75f);
    side = findColour(primarySideColourId);
  } else if (on) {
    // 選ばれたキー: 濃い紫で 2px 沈む（E4 の .on）
    const auto base = selectedColour(button, findColour(keyOnColourId));
    c0 = c1 = base;
    c2 = c3 = base.brighter(0.15f);
  }
  if (hover) {
    c0 = c0.brighter(0.12f);
    c1 = c1.brighter(0.1f);
    c2 = c2.brighter(0.08f);
    c3 = c3.brighter(0.08f);
  }

  if (!sunk) {
    // 台に落ちるぼかした影
    for (int i = 3; i >= 1; --i) {
      const float e = (float)i * 1.5f;
      g.setColour(Colours::black.withAlpha(0.09f));
      g.fillRoundedRectangle(r.translated(0.0f, 2.0f + (float)i).expanded(e - 1.0f, 0.0f), radius + e);
    }
  }
  // 裾
  g.setColour(side);
  g.fillRoundedRectangle(r, radius);

  ColourGradient grad(c0, 0.0f, face.getY(), c3, 0.0f, face.getBottom(), false);
  grad.addColour(0.40, c1);
  grad.addColour(0.55, c2);
  g.setGradientFill(grad);
  g.fillRoundedRectangle(face, radius);

  if (sunk) {
    // 沈んだキー: 上の縁に内側の影
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, face.getY(), Colours::transparentBlack, 0.0f,
                                     face.getY() + jmin(6.0f, face.getHeight() / 3.0f), false));
    g.fillRoundedRectangle(face, radius);
  } else {
    // 出ているキー: 上の縁の白い光と、下の縁の陰
    g.setColour(Colours::white.withAlpha(0.75f));
    g.fillRect(face.getX() + radius, face.getY(), face.getWidth() - radius * 2.0f, 1.0f);
    g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, face.getBottom() - 3.0f,
                                     Colour(0x2e1e1846), 0.0f, face.getBottom(), false));
    g.fillRoundedRectangle(face, radius);
  }
  if (hover && !on) {
    g.setColour(findColour(markColourId));
    g.drawRoundedRectangle(face.expanded(1.0f), radius + 1.0f, 2.0f);
  }
}

void SanaLookAndFeel::drawScreenButton(Graphics& g, Button& button, const Colour& faceColour, bool hover, bool down) {
  const auto r = button.getLocalBounds().toFloat();
  const auto role = buttonRole(button);
  const float alpha = button.isEnabled() ? 1.0f : DISABLED_ALPHA;
  const bool on = button.getToggleState();
  const auto light = findColour(lightColourId);
  constexpr float radius = 2.0f;

  if (role == ButtonRole::Primary) {
    g.setColour(findColour(primaryColourId).withMultipliedAlpha(alpha).brighter(hover ? 0.1f : 0.0f));
    g.fillRoundedRectangle(r.reduced(down ? 1.0f : 0.0f), radius);
    return;
  }
  if (on) {
    // 点いた項目: 光る色で塗りつぶし、字は液晶の地の色で抜く
    g.setColour(selectedColour(button, light).withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(r, radius);
    if (down) {
      g.setColour(Colours::black.withAlpha(0.2f));
      g.fillRoundedRectangle(r, radius);
    }
    return;
  }
  if (button.getProperties()[FLAT_PROPERTY]) {
    // 字だけの切り替え: 指を乗せたときだけ薄く
    if (hover || down) {
      g.setColour(light.withAlpha(down ? 0.25f : 0.12f));
      g.fillRoundedRectangle(r, radius);
    }
    return;
  }
  auto fill = faceColour.withMultipliedAlpha(alpha);
  if (down) {
    fill = fill.interpolatedWith(light, 0.3f);
  } else if (hover) {
    fill = fill.interpolatedWith(light, 0.12f);
  }
  if (role != ButtonRole::Tile || hover || down) {
    g.setColour(fill);
    g.fillRoundedRectangle(r.reduced(1.0f), radius);
  }
  g.setColour((hover ? light : findColour(lightFaintColourId)).withMultipliedAlpha(alpha));
  g.drawRoundedRectangle(r.reduced(0.5f), radius, 1.0f);
}

void SanaLookAndFeel::drawDisplay(Graphics& g, Button& button, bool hover, bool down) {
  const auto r = button.getLocalBounds().toFloat();
  console::drawBezel(g, r, button, 5.0f);
  const auto lcd = r.reduced(3.0f);
  console::drawLcd(g, lcd, button, 3.0f);
  if (hover || down) {
    g.setColour(findColour(lightColourId).withAlpha(down ? 0.8f : 0.45f));
    g.drawRoundedRectangle(lcd.reduced(0.5f), 3.0f, 1.0f);
  }
}

void SanaLookAndFeel::drawButtonText(Graphics& g, TextButton& button, bool, bool shouldDrawButtonAsDown) {
  const auto role = buttonRole(button);
  const auto font = buttonFont(button, _surface);
  g.setFont(font);
  const bool enabled = button.isEnabled();
  const bool keycap = isKeycap(_surface, role);
  // キーの面（drawKeycap）と同じく、Action のキーは切り替えの状態を見ない（面と字の色をそろえる）
  const bool on = button.getToggleState() && !(keycap && role == ButtonRole::Action);
  if (role == ButtonRole::Dpad) {
    // 腕の三角（5x7）
    const auto centre = button.getLocalBounds().toFloat().getCentre().translated(0.0f, shouldDrawButtonAsDown ? 1.0f : 0.0f);
    const auto label = button.getButtonText();
    const float dir = label == "<" || label == "-" ? -1.0f : 1.0f;
    Path tri;
    tri.addTriangle(centre.x + dir * 2.5f, centre.y, centre.x - dir * 2.5f, centre.y - 3.5f, centre.x - dir * 2.5f,
                    centre.y + 3.5f);
    // 液晶の中（ステップ数・速さの ◂ ▸）は光る色
    g.setColour(_surface == Surface::Screen ? findColour(lightColourId).withMultipliedAlpha(enabled ? 1.0f : DISABLED_ALPHA)
                                            : findColour(keyTopColourId).interpolatedWith(findColour(keyBottomColourId), 0.4f));
    g.fillPath(tri);
    return;
  }
  if (role == ButtonRole::Cartridge) {
    const bool hover = button.isOver() && !shouldDrawButtonAsDown;
    console::drawCartridgeText(g, button.getLocalBounds().toFloat(), button, cartridgeLift(hover, shouldDrawButtonAsDown),
                               button.getProperties()[CARTRIDGE_TAG_PROPERTY].toString(), button.getButtonText(),
                               button.getProperties()[CARTRIDGE_COUNT_PROPERTY].toString());
    return;
  }

  Colour colour;
  if (role == ButtonRole::Display) {
    colour = findColour(lightColourId);
  } else if (role == ButtonRole::Primary) {
    colour = keycap ? findColour(primarySideColourId).darker(0.7f) : findColour(lcdColourId);
  } else if (keycap && !enabled) {
    colour = findColour(keyOffTextColourId);
  } else {
    colour = button.findColour(on ? TextButton::textColourOnId : TextButton::textColourOffId);
  }
  if (!keycap && !enabled) {
    colour = colour.withMultipliedAlpha(DISABLED_ALPHA);
  }

  // 字を置く面（キーは沈んだぶん下がる）
  auto area = keycap ? keyFace(button, shouldDrawButtonAsDown) : button.getLocalBounds().toFloat();
  if (keycap && button.getProperties()[TYPE_KEY_PROPERTY]) {
    // E4 の型キー: 上の段に LED と名前、下の段に小さな字（2A03 など）
    const auto sub = button.getProperties()[SUBLABEL_PROPERTY].toString();
    auto face = area.reduced(6.0f, 2.0f);
    auto top = sub.isEmpty() ? face : face.removeFromTop(face.getHeight() * 0.55f);
    const auto name = button.getButtonText();
    const auto nameFont = shellFont(13.0f, on);
    const float nameWidth = std::min(GlyphArrangement::getStringWidth(nameFont, name), top.getWidth() - 14.0f);
    float left = top.getCentreX() - (nameWidth + 12.0f) / 2.0f;
    console::drawLed(g, {left + 3.5f, top.getCentreY()}, 3.5f, findColour(lightColourId), on);
    left += 12.0f;
    g.setColour(colour);
    g.setFont(nameFont);
    g.drawFittedText(name, Rectangle<float>(left, top.getY(), nameWidth + 2.0f, top.getHeight()).toNearestInt(),
                     Justification::centredLeft, 1, 0.7f);
    if (sub.isNotEmpty()) {
      g.setColour(colour.withMultipliedAlpha(0.75f));
      g.setFont(dotFont(11.0f));
      g.drawFittedText(sub, face.toNearestInt(), Justification::centredTop, 1, 0.7f);
    }
    return;
  }
  if (const auto* shape = button.getProperties()[TILE_SHAPE_PROPERTY].getArray(); shape != nullptr && shape->size() > 1) {
    // 型のタイル: 字の代わりに形だけ（字は読み上げとツールチップに残る）
    const auto box = area.reduced(jmin(10.0f, area.getWidth() * 0.18f), jmax(4.0f, area.getHeight() * 0.22f));
    const bool line = button.getProperties()[TILE_LINE_PROPERTY];
    const int n = shape->size();
    const auto yOf = [&](int i) { return box.getBottom() - box.getHeight() * jlimit(0.0f, 1.0f, (float)(*shape)[i]); };
    Path path;
    if (line) {
      for (int i = 0; i < n; ++i) {
        const float x = box.getX() + box.getWidth() * (float)i / (float)(n - 1);
        i == 0 ? path.startNewSubPath(x, yOf(i)) : path.lineTo(x, yOf(i));
      }
    } else {
      const float w = box.getWidth() / (float)n;
      path.startNewSubPath(box.getX(), yOf(0));
      for (int i = 0; i < n; ++i) {
        path.lineTo(box.getX() + w * (float)i, yOf(i));
        path.lineTo(box.getX() + w * (float)(i + 1), yOf(i));
      }
    }
    g.setColour(colour);
    g.strokePath(path, PathStrokeType(2.0f, PathStrokeType::mitered, PathStrokeType::square));
    return;
  }
  area = area.reduced(jmin(6.0f, area.getHeight() * 0.25f), 1.0f);
  const auto text = button.getButtonText();
  if (area.getWidth() <= 0.0f || text.isEmpty()) {
    return;
  }

  // 選ばれたタブ・切り替えは字の左に ▸（色だけに頼らない）
  const bool mark = on && (role == ButtonRole::Tab || role == ButtonRole::Toggle);
  // 入りきるときだけ: アイコン、▸、字の順に真ん中へ
  const float textWidth = GlyphArrangement::getStringWidth(font, text);
  const auto icon = button.getProperties()[PIXEL_ICON_PROPERTY].toString();
  constexpr float MARK_WIDTH = 9.0f, ICON_SIZE = 11.0f, ICON_GAP = 7.0f;
  const bool led = on && keycap && button.getProperties()[PILL_PROPERTY];
  const float iconWidth = led ? 12.0f : icon.isEmpty() ? 0.0f : console::pixelIconWidth(icon, ICON_SIZE) + ICON_GAP;
  const bool showMark = mark && area.getWidth() >= textWidth + MARK_WIDTH + 4.0f;
  const bool showIcon = iconWidth > 0.0f && area.getWidth() >= textWidth + iconWidth + (showMark ? MARK_WIDTH : 0.0f) + 4.0f;
  if (showMark || showIcon) {
    float left = area.getCentreX() - (textWidth + (showMark ? MARK_WIDTH : 0.0f) + (showIcon ? iconWidth : 0.0f)) / 2.0f;
    if (showIcon && led) {
      console::drawLed(g, {left + 3.5f, area.getCentreY()}, 3.5f, findColour(lightColourId), true);
      left += iconWidth;
    } else if (showIcon) {
      const auto iconColour = keycap && !on && enabled ? findColour(keySideColourId) : colour;
      console::drawPixelIcon(g, icon, {std::round(left), std::round(area.getCentreY() - ICON_SIZE * 0.5f)}, ICON_SIZE,
                             iconColour);
      left += iconWidth;
    }
    if (showMark) {
      console::drawPlayMark(g, {left, area.getCentreY()}, 7.0f, colour);
      left += MARK_WIDTH;
    }
    area = area.withTrimmedLeft(left - area.getX()).withWidth(textWidth + 2.0f);
  }
  g.setColour(colour);
  g.drawFittedText(text, area.toNearestInt(), Justification::centred, 2);
}
void SanaLookAndFeel::drawTickBox(Graphics& g, Component& component, float x, float y, float w, float h, bool ticked,
                                  bool isEnabled, bool shouldDrawButtonAsHighlighted, bool) {
  const float side = std::floor(std::min(w, h) / PX) * PX;
  const auto r = snapped(Rectangle<float>(x, y, w, h).withSizeKeepingCentre(side, side));
  const float alpha = isEnabled ? 1.0f : DISABLED_ALPHA;
  auto outline = findColour(panelOutlineColourId);
  if (shouldDrawButtonAsHighlighted) {
    outline = outline.brighter(0.4f);
  }
  drawWell(g, r, findColour(TextButton::buttonColourId).withMultipliedAlpha(alpha), outline.withMultipliedAlpha(alpha));
  if (ticked && side >= PX * 5) {
    // 点いたランプ: アクセント色の四角と、左上の光
    const auto lamp = r.reduced(PX * 2);
    const auto colour = component.findColour(ToggleButton::tickColourId).withMultipliedAlpha(alpha);
    g.setColour(colour);
    g.fillRect(lamp);
    g.setColour(colour.brighter(0.8f));
    g.fillRect(lamp.getX(), lamp.getY(), PX, PX);
  }
}

void SanaLookAndFeel::drawLinearSlider(Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float minSliderPos, float maxSliderPos, Slider::SliderStyle style,
                                       Slider& slider) {
  if (style != Slider::LinearHorizontal || (float)width < PX * 5 || (float)height < PX * 6) {
    LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
    return;
  }
  const float alpha = slider.isEnabled() ? 1.0f : DISABLED_ALPHA;
  const float trackHeight = std::min(PX * 8, std::floor((float)height / PX) * PX);
  const auto track = snapped(Rectangle<float>((float)x, (float)y + ((float)height - trackHeight) / 2.0f, (float)width,
                                              trackHeight));
  drawWell(g, track, slider.findColour(Slider::backgroundColourId).withMultipliedAlpha(alpha),
           findColour(panelOutlineColourId).withMultipliedAlpha(alpha));

  // メーターのマス: つまみより左は点き、右は暗い
  const auto inner = track.reduced(PX * 2);
  const auto lit = slider.findColour(Slider::trackColourId).withMultipliedAlpha(alpha);
  const float step = CELL_WIDTH + PX;
  for (float cx = inner.getX(); cx + CELL_WIDTH <= inner.getRight() + 0.01f; cx += step) {
    const bool on = cx + CELL_WIDTH / 2.0f <= sliderPos;
    g.setColour(on ? lit : lit.withMultipliedAlpha(0.45f));
    g.fillRect(cx, inner.getY(), CELL_WIDTH, inner.getHeight());
  }

  // つまみ: 溝より少し大きい立体の四角
  const float thumbWidth = PX * 4;
  auto thumb = Rectangle<float>(thumbWidth, std::min(trackHeight + PX * 4, (float)height))
                   .withCentre({jlimit(track.getX() + thumbWidth / 2.0f, track.getRight() - thumbWidth / 2.0f, sliderPos),
                                track.getCentreY()});
  thumb = snapped(thumb);
  drawPixelFrame(g, thumb, findColour(backgroundColourId).withMultipliedAlpha(alpha));
  fillBevel(g, thumb.reduced(PX), slider.findColour(Slider::thumbColourId).withMultipliedAlpha(alpha),
            slider.isMouseButtonDown());
}

void SanaLookAndFeel::drawRotarySlider(Graphics& g, int x, int y, int width, int height, float sliderPosProportional,
                                       float rotaryStartAngle, float rotaryEndAngle, Slider& slider) {
  const auto bounds = Rectangle<int>(x, y, width, height).toFloat().reduced(PX * 2);
  const float radius = std::min(bounds.getWidth(), bounds.getHeight()) / 2.0f;
  if (radius < PX * 4) {
    LookAndFeel_V4::drawRotarySlider(g, x, y, width, height, sliderPosProportional, rotaryStartAngle, rotaryEndAngle,
                                     slider);
    return;
  }
  const auto centre = bounds.getCentre();
  const float alpha = slider.isEnabled() ? 1.0f : DISABLED_ALPHA;
  const auto lit = slider.findColour(Slider::trackColourId).withMultipliedAlpha(alpha);
  if (_surface == Surface::Screen) {
    // 液晶の中は光るマスのつまみ（G24）
    console::drawLcdKnob(g, Rectangle<float>(radius * 2.0f, radius * 2.0f).withCentre(centre), sliderPosProportional,
                         rotaryStartAngle, rotaryEndAngle, lit, findColour(lightFaintColourId).withMultipliedAlpha(alpha),
                         true);
    return;
  }

  // 筐体のつまみ（E4）: 細かい目盛り、くぼんだ溝に値まで光る弧、藤色のドームと黒い指し線
  const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
  const float tickOuter = radius, tickInner = radius - 3.0f;
  constexpr int TICKS = 11;
  g.setColour(findColour(trayColourId).brighter(0.6f).withMultipliedAlpha(alpha));
  for (int i = 0; i < TICKS; ++i) {
    const float a = rotaryStartAngle + (float)i / (float)(TICKS - 1) * (rotaryEndAngle - rotaryStartAngle);
    g.drawLine(Line<float>(centre.getPointOnCircumference(tickInner, a), centre.getPointOnCircumference(tickOuter, a)), 1.0f);
  }
  const float arcRadius = radius - 6.5f;
  Path groove;
  groove.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
  g.setColour(Colours::black.withAlpha(0.35f * alpha));
  g.strokePath(groove, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
  if (sliderPosProportional > 0.001f) {
    Path value;
    value.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
    const auto glow = findColour(lightColourId).withMultipliedAlpha(alpha);  // 筐体では液晶と同じ光る色
    g.setColour(glow.withMultipliedAlpha(0.3f));
    g.strokePath(value, PathStrokeType(7.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(glow);
    g.strokePath(value, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
  }
  // ドーム: 落ちる影、側面、上の面（上が明るいグラデーション）
  const float body = arcRadius - 5.0f;
  const auto dome = Rectangle<float>(body * 2.0f, body * 2.0f).withCentre(centre);
  g.setColour(Colours::black.withAlpha(0.35f * alpha));
  g.fillEllipse(dome.translated(0.0f, 2.5f).expanded(0.5f));
  g.setColour(findColour(keySideColourId).withMultipliedAlpha(alpha));
  g.fillEllipse(dome.translated(0.0f, 1.5f));
  g.setGradientFill(ColourGradient(findColour(keyTopColourId).brighter(0.15f).withMultipliedAlpha(alpha), dome.getX(),
                                   dome.getY(), findColour(keyBottomColourId).withMultipliedAlpha(alpha), dome.getX(),
                                   dome.getBottom(), false));
  g.fillEllipse(dome);
  g.setColour(Colours::white.withAlpha(0.5f * alpha));
  g.drawEllipse(dome.reduced(1.0f), 1.0f);
  g.setColour(findColour(keyTextColourId).withMultipliedAlpha(alpha));
  g.drawLine(Line<float>(centre.getPointOnCircumference(body * 0.35f, angle), centre.getPointOnCircumference(body - 3.0f, angle)),
             2.5f);
}

// 筐体のつまみの値は小さな液晶に（E4）。ほかのラベルはいつもどおり
void SanaLookAndFeel::drawLabel(Graphics& g, Label& label) {
  auto* slider = dynamic_cast<Slider*>(label.getParentComponent());
  if (_surface != Surface::Shell || label.isBeingEdited()) {
    LookAndFeel_V4::drawLabel(g, label);
    return;
  }
  if (slider == nullptr || !slider->isRotary()) {
    // くぼみ（TRAY_PROPERTY）の中の名前は筐体の印刷の字で
    bool tray = false;
    for (auto* p = label.getParentComponent(); p != nullptr && !tray; p = p->getParentComponent()) {
      tray = p->getProperties().contains(TRAY_PROPERTY);
    }
    if (!tray) {
      LookAndFeel_V4::drawLabel(g, label);
      return;
    }
    g.setColour(findColour(silkColourId).withMultipliedAlpha(label.isEnabled() ? 1.0f : DISABLED_ALPHA));
    g.setFont(shellFont(12.0f));
    g.drawFittedText(label.getText(), label.getLocalBounds(), label.getJustificationType(), 1,
                     label.getMinimumHorizontalScale());
    return;
  }
  const auto font = getLabelFont(label);
  const auto text = label.getText();
  const float width = std::min((float)label.getWidth(), GlyphArrangement::getStringWidth(font, text) + 14.0f);
  const auto lcd = label.getLocalBounds().toFloat().withSizeKeepingCentre(width, (float)label.getHeight()).reduced(0.0f, 1.0f);
  g.setColour(Colours::black.withAlpha(0.35f));
  g.fillRoundedRectangle(lcd.expanded(1.0f), 3.0f);
  g.setColour(findColour(lcdColourId));
  g.fillRoundedRectangle(lcd, 2.5f);
  g.setColour(findColour(lightColourId).withMultipliedAlpha(label.isEnabled() ? 1.0f : DISABLED_ALPHA));
  g.setFont(font);
  g.drawFittedText(text, lcd.reduced(3.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.6f);
}

Label* SanaLookAndFeel::createSliderTextBox(Slider& slider) {
  auto* label = LookAndFeel_V4::createSliderTextBox(slider);
  label->setFont(dotFont(FONT_DOT));  // 数値はドット絵フォント
  label->setMinimumHorizontalScale(0.6f);  // 狭いつまみの値は「…」で切らずに字を詰める
  label->setColour(Label::outlineColourId, Colours::transparentBlack);
  label->setColour(Label::outlineWhenEditingColourId, findColour(accentColourId));
  return label;
}

void SanaLookAndFeel::drawComboBox(Graphics& g, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                                   int buttonW, int buttonH, ComboBox& box) {
  const auto r = Rectangle<float>((float)width, (float)height);
  const float alpha = box.isEnabled() ? 1.0f : DISABLED_ALPHA;
  auto outline = box.findColour(box.hasKeyboardFocus(true) ? ComboBox::focusedOutlineColourId : ComboBox::outlineColourId);
  if (box.isMouseOver(true)) {
    outline = outline.brighter(0.3f);
  }
  if (r.getWidth() < PX * 4 || r.getHeight() < PX * 4) {
    g.setColour(box.findColour(ComboBox::backgroundColourId));
    g.fillRect(r);
    return;
  }
  drawWell(g, r, box.findColour(ComboBox::backgroundColourId).withMultipliedAlpha(alpha), outline.withMultipliedAlpha(alpha));
  const auto arrowArea = Rectangle<int>(buttonX, buttonY, buttonW, buttonH).toFloat();
  drawPixelArrow(g, arrowArea.getCentre().translated(0.0f, isButtonDown ? PX : 0.0f),
                 box.findColour(ComboBox::arrowColourId).withMultipliedAlpha(alpha));
}

void SanaLookAndFeel::fillTextEditorBackground(Graphics& g, int width, int height, TextEditor& editor) {
  const auto r = Rectangle<float>((float)width, (float)height);
  if (r.getWidth() < PX * 4 || r.getHeight() < PX * 4 || dynamic_cast<AlertWindow*>(editor.getParentComponent()) != nullptr) {
    LookAndFeel_V4::fillTextEditorBackground(g, width, height, editor);
    return;
  }
  fillBevel(g, r.reduced(PX), editor.findColour(TextEditor::backgroundColourId), true);
}

void SanaLookAndFeel::drawTextEditorOutline(Graphics& g, int width, int height, TextEditor& editor) {
  const auto r = Rectangle<float>((float)width, (float)height);
  if (r.getWidth() < PX * 4 || r.getHeight() < PX * 4 || dynamic_cast<AlertWindow*>(editor.getParentComponent()) != nullptr) {
    LookAndFeel_V4::drawTextEditorOutline(g, width, height, editor);
    return;
  }
  if (!editor.isEnabled()) {
    return;
  }
  const bool focused = editor.hasKeyboardFocus(true) && !editor.isReadOnly();
  drawPixelFrame(g, r, editor.findColour(focused ? TextEditor::focusedOutlineColourId : TextEditor::outlineColourId));
}

void SanaLookAndFeel::drawPopupMenuItem(Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                        bool isHighlighted, bool isTicked, bool hasSubMenu, const String& text,
                                        const String& shortcutKeyText, const Drawable* icon, const Colour* textColour) {
  LookAndFeel_V4::drawPopupMenuItem(g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu, text,
                                    shortcutKeyText, icon, textColour);
  if (isHighlighted && isActive && !isSeparator) {
    // 選んでいる行の左に光る帯
    g.setColour(findColour(accentColourId));
    g.fillRect(area.toFloat().withWidth(PX * 2).reduced(0.0f, PX));
  }
}

void SanaLookAndFeel::drawTooltip(Graphics& g, const String& text, int width, int height) {
  const auto r = Rectangle<float>((float)width, (float)height);
  g.setColour(findColour(TooltipWindow::backgroundColourId));
  g.fillRect(r.reduced(PX));
  drawPixelFrame(g, r, findColour(TooltipWindow::outlineColourId));
  // V4 と同じ大きさ・折り返しで書く（getTooltipBounds の大きさに収まる）
  AttributedString s;
  s.setJustification(Justification::centred);
  s.append(text, shellFont(13.0f), findColour(TooltipWindow::textColourId));
  TextLayout layout;
  layout.createLayoutWithBalancedLineLengths(s, 400.0f);
  layout.draw(g, r);
}

}  // namespace sana_gui
