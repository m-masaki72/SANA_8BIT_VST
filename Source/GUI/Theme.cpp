#include "Theme.h"

#include "BinaryData.h"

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

Theme themeOf(ThemeId id) {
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
      return t;
    case ThemeId::Night:
      // SANA Night（docs/V3_GUI_REDESIGN_PLAN.md §7）
      t.background = Colour(0xff17142b);
      t.panelOutline = Colour(0xff3a3460);
      t.panelTitle = Colour(0xffb9b2d9);
      t.text = Colour(0xffede8ff);
      t.grid = Colour(0xff3a3460);
      t.accent = Colour(0xff7be08a);
      t.scopeLine = Colour(0xff7be08a);
      t.scopeAxis = Colour(0xff3a3460);
      t.pageButton = Colour(0xff2c2750);
      t.pageButtonOn = Colour(0xff211d3a);
      t.widgetBackground = Colour(0xff211d3a);
      t.widgetOutline = Colour(0xff3a3460);
      t.sliderTrack = Colour(0xff8fe3f0);
      t.sliderThumb = Colour(0xffede8ff);
      t.sliderBackground = Colour(0xff2c2750);
      t.layer1 = Colour(0xff8fe3f0);
      t.layer2 = Colour(0xffffae5c);
      t.ai = Colour(0xfff2c94c);
      t.ok = Colour(0xff7be08a);
      t.flowLine = Colour(0xff5a5290);
      return t;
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
  return t;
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

void SanaLookAndFeel::applyTheme(ThemeId id) {
  _theme = id;
  const auto t = themeOf(id);
  setColourScheme(id == ThemeId::Purple ? getLightColourScheme() : getDarkColourScheme());

  for (int colourId = FIRST_COLOUR_ID; colourId <= LAST_COLOUR_ID; ++colourId) {
    setColour(colourId, themeColour(t, colourId));
  }

  setColour(TextButton::buttonColourId, t.widgetBackground);
  setColour(TextButton::buttonOnColourId, t.widgetBackground);
  setColour(TextButton::textColourOffId, t.text);
  setColour(TextButton::textColourOnId, t.text);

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
}

}  // namespace sana_gui
