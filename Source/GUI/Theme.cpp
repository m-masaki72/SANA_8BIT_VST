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

Font smallFont(float height) { return Font(FontOptions(height)); }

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
  setColour(TextEditor::backgroundColourId, t.widgetBackground);
  setColour(TextEditor::outlineColourId, t.widgetOutline);
  setColour(TextEditor::focusedOutlineColourId, t.accent);
  // 鍵盤: 真っ白にせず画面になじませる（白鍵は文字色寄り、黒鍵はボタンの色）
  setColour(MidiKeyboardComponent::whiteNoteColourId, t.text.interpolatedWith(t.panelTitle, 0.6f));
  setColour(MidiKeyboardComponent::blackNoteColourId, t.background);  // JUCE が上を少し明るく塗る
  setColour(MidiKeyboardComponent::keySeparatorLineColourId, t.background);
  setColour(MidiKeyboardComponent::mouseOverKeyOverlayColourId, t.accent.withAlpha(0.3f));
  setColour(MidiKeyboardComponent::keyDownOverlayColourId, t.accent.withAlpha(0.7f));
  setColour(MidiKeyboardComponent::textLabelColourId, t.background);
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

void SanaLookAndFeel::drawButtonBackground(Graphics& g, Button& button, const Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
  const auto r = button.getLocalBounds().toFloat();
  if (r.getWidth() < PX * 4 || r.getHeight() < PX * 4) {
    g.setColour(backgroundColour);
    g.fillRect(r);
    return;
  }
  const bool on = button.getToggleState();
  const bool hover = shouldDrawButtonAsHighlighted && !shouldDrawButtonAsDown;
  const float alpha = button.isEnabled() ? 1.0f : DISABLED_ALPHA;
  // 選ばれているときの色: ボタンに選択色があればそれ、なければテーマのアクセント
  const auto glow = (button.isColourSpecified(TextButton::buttonOnColourId) &&
                             button.findColour(TextButton::buttonOnColourId) != button.findColour(TextButton::buttonColourId)
                         ? button.findColour(TextButton::buttonOnColourId)
                         : findColour(accentColourId))
                        .withMultipliedAlpha(alpha);
  auto outline = findColour(panelOutlineColourId);
  if (hover) {
    outline = outline.brighter(0.5f);
  }
  outline = outline.withMultipliedAlpha(alpha);
  auto face = backgroundColour;
  if (hover) {
    face = face.brighter(0.12f);
  }
  face = face.withMultipliedAlpha(alpha);

  switch (buttonRole(button)) {
    case ButtonRole::Tab:
      // 平らな面。選ばれたタブは塗りつぶす（文字は drawButtonText で反転）
      if (on) {
        g.setColour(glow);
        g.fillRect(r.reduced(PX, 0.0f));
        g.fillRect(r.reduced(0.0f, PX));
      } else {
        g.setColour(face);
        g.fillRect(r.reduced(PX));
        drawPixelFrame(g, r, outline);
      }
      return;
    case ButtonRole::Toggle:
      // 平らな面。選ばれたものは色を薄く敷いて、色の枠と下線
      g.setColour(on ? face.interpolatedWith(glow, 0.18f) : face);
      g.fillRect(r.reduced(PX));
      drawPixelFrame(g, r, on ? glow : outline);
      if (on) {
        g.setColour(glow);
        g.fillRect(r.reduced(PX * 2, 0.0f).withTop(r.getBottom() - PX * 3).withHeight(PX * 2));
      }
      if (shouldDrawButtonAsDown) {
        g.setColour(Colours::black.withAlpha(0.2f));
        g.fillRect(r.reduced(PX));
      }
      return;
    case ButtonRole::Tile:
      // 枠だけ（選ばれた枠は持ち主が描く）
      if (hover || shouldDrawButtonAsDown) {
        g.setColour(face.withMultipliedAlpha(shouldDrawButtonAsDown ? 1.0f : 0.6f));
        g.fillRect(r.reduced(PX));
      }
      drawPixelFrame(g, r, outline);
      return;
    case ButtonRole::Action:
      break;
  }

  // 押すボタン: 立体。押している間・選ばれているときはへこむ
  const bool pressed = shouldDrawButtonAsDown || on;
  if (pressed) {
    face = face.darker(0.15f);
  }
  drawPixelFrame(g, r, on ? glow : outline);
  fillBevel(g, r.reduced(PX), face, pressed);
}

void SanaLookAndFeel::drawButtonText(Graphics& g, TextButton& button, bool, bool shouldDrawButtonAsDown) {
  // ボタンの字はドット絵の 16px（低すぎるボタンだけ普通の字）
  const auto font = button.getHeight() >= 20 ? dotFont(FONT_DOT) : smallFont((float)button.getHeight() * 0.6f);
  g.setFont(font);
  const bool on = button.getToggleState();
  auto colour = button.findColour(on ? TextButton::textColourOnId : TextButton::textColourOffId);
  if (on && buttonRole(button) == ButtonRole::Tab) {
    colour = findColour(backgroundColourId);  // 塗りつぶしたタブの上は背景の色で抜く
  }
  g.setColour(colour.withMultipliedAlpha(button.isEnabled() ? 1.0f : DISABLED_ALPHA));

  // V4 と同じ余白（押すボタンはへこんだぶん 1 ドット下げる）
  const int yIndent = jmin(4, button.proportionOfHeight(0.3f));
  const int cornerSize = jmin(button.getHeight(), button.getWidth()) / 2;
  const int fontHeight = roundToInt(font.getHeight() * 0.6f);
  const int leftIndent = jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
  const int rightIndent = jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
  const int textWidth = button.getWidth() - leftIndent - rightIndent;
  const int shift = shouldDrawButtonAsDown && buttonRole(button) == ButtonRole::Action ? 1 : 0;
  if (textWidth > 0) {
    g.drawFittedText(button.getButtonText(), leftIndent, yIndent + shift, textWidth, button.getHeight() - yIndent * 2,
                     Justification::centred, 2);
  }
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

  // 目盛りのドット（値まで点く）
  constexpr int DOTS = 11;
  for (int i = 0; i < DOTS; ++i) {
    const float proportion = (float)i / (float)(DOTS - 1);
    const float angle = rotaryStartAngle + proportion * (rotaryEndAngle - rotaryStartAngle);
    const auto p = centre.getPointOnCircumference(radius - PX, angle);
    g.setColour(proportion <= sliderPosProportional + 0.001f ? lit : lit.withMultipliedAlpha(0.2f));
    g.fillRect(snapped(Rectangle<float>(PX * 2, PX * 2).withCentre(p)));
  }

  // 本体と指し示す線
  const float body = radius - PX * 4;
  const auto face = slider.findColour(Slider::backgroundColourId).withMultipliedAlpha(alpha);
  g.setColour(face.darker(0.55f));
  g.fillEllipse(Rectangle<float>(body * 2, body * 2).withCentre(centre.translated(PX / 2, PX / 2)));
  g.setColour(face.brighter(0.3f));
  g.fillEllipse(Rectangle<float>(body * 2 - PX, body * 2 - PX).withCentre(centre));
  const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
  g.setColour(slider.findColour(Slider::thumbColourId).withMultipliedAlpha(alpha));
  g.drawLine(Line<float>(centre.getPointOnCircumference(body * 0.25f, angle), centre.getPointOnCircumference(body - PX, angle)),
             PX * 1.5f);
}

Label* SanaLookAndFeel::createSliderTextBox(Slider& slider) {
  auto* label = LookAndFeel_V4::createSliderTextBox(slider);
  label->setFont(dotFont(FONT_DOT));  // 数値はドット絵フォント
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
  s.append(text, Font(FontOptions(13.0f, Font::bold)), findColour(TooltipWindow::textColourId));
  TextLayout layout;
  layout.createLayoutWithBalancedLineLengths(s, 400.0f);
  layout.draw(g, r);
}

}  // namespace sana_gui
