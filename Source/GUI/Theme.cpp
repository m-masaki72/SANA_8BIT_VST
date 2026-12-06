#include "Theme.h"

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
  return ThemeId::Default;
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
      return t;
    case ThemeId::Default:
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
    default: break;
  }
  jassertfalse;  // SANA の色 ID ではない
  return Colours::black;
}

Colour colourOf(const Component& component, int colourId) {
  if (component.isColourSpecified(colourId) || component.getLookAndFeel().isColourSpecified(colourId)) {
    return component.findColour(colourId);
  }
  static const Theme fallback = themeOf(ThemeId::Default);
  return themeColour(fallback, colourId);
}

void SanaLookAndFeel::applyTheme(ThemeId id) {
  _theme = id;
  const auto t = themeOf(id);
  setColourScheme(id == ThemeId::Default ? getLightColourScheme() : getDarkColourScheme());

  for (int colourId = backgroundColourId; colourId <= versionTextColourId; ++colourId) {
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
