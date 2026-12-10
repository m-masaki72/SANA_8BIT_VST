#include "Console.h"

#include "Theme.h"

namespace sana_gui::console {

namespace {
// 敷き詰める小さな模様（メッセージスレッドだけで作る。毎回作り直さない）
struct Textures {
  Image grain;      // 筐体: ざらつき＋印刷のドット（6px おき）
  Image pixelGrid;  // 液晶: 画素の格子（3px おき）
  Image scanlines;  // ガラス: 走査線（3px おき）

  Textures() {
    constexpr int GRAIN = 48;
    grain = Image(Image::ARGB, GRAIN, GRAIN, true);
    {
      Random random(0x5A4E);  // 毎回同じ模様
      Image::BitmapData data(grain, Image::BitmapData::writeOnly);
      for (int y = 0; y < GRAIN; ++y) {
        for (int x = 0; x < GRAIN; ++x) {
          const float n = random.nextFloat();
          Colour c = Colours::transparentBlack;
          if (n < 0.10f) {
            c = Colours::black.withAlpha(0.07f);
          } else if (n > 0.92f) {
            c = Colours::white.withAlpha(0.05f);
          }
          if (x % 6 == 2 && y % 6 == 2) {
            c = Colours::white.withAlpha(0.07f);
          }
          data.setPixelColour(x, y, c);
        }
      }
    }
    pixelGrid = Image(Image::ARGB, 3, 3, true);
    {
      Image::BitmapData data(pixelGrid, Image::BitmapData::writeOnly);
      for (int i = 0; i < 3; ++i) {
        data.setPixelColour(i, 2, Colours::black.withAlpha(0.22f));
        data.setPixelColour(2, i, Colours::black.withAlpha(0.22f));
      }
      data.setPixelColour(0, 0, Colours::white.withAlpha(0.02f));
    }
    scanlines = Image(Image::ARGB, 4, 3, true);
    {
      Image::BitmapData data(scanlines, Image::BitmapData::writeOnly);
      for (int x = 0; x < 4; ++x) {
        data.setPixelColour(x, 2, Colours::black.withAlpha(0.13f));
      }
    }
  }
};

const Textures& textures() {
  static const Textures t;
  return t;
}

void fillTiled(Graphics& g, const Image& image, Rectangle<float> r, float radius) {
  g.setFillType(FillType(image, AffineTransform::translation(std::floor(r.getX()), std::floor(r.getY()))));
  g.fillRoundedRectangle(r, radius);
}

// 内側の影（上から下へ薄くなる）
void innerShadow(Graphics& g, Rectangle<float> r, float radius, float depth, float alpha) {
  g.setGradientFill(ColourGradient(Colours::black.withAlpha(alpha), 0.0f, r.getY(), Colours::transparentBlack, 0.0f,
                                   r.getY() + depth, false));
  g.fillRoundedRectangle(r, radius);
  g.setGradientFill(ColourGradient(Colours::black.withAlpha(alpha * 0.6f), r.getX(), 0.0f, Colours::transparentBlack,
                                   r.getX() + depth * 0.7f, 0.0f, false));
  g.fillRoundedRectangle(r, radius);
}
}  // namespace

void drawShell(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  const auto shell = colourOf(c, shellColourId);
  g.setColour(shell);
  g.fillRoundedRectangle(r, radius);
  // 上から光が当たり、下ほど少し沈む
  g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), 0.0f, r.getY(), Colour(0x470c0628), 0.0f,
                                   r.getBottom(), false));
  g.fillRoundedRectangle(r, radius);
  // 左上のつや
  g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), r.getX() + r.getWidth() * 0.18f, r.getY(),
                                   Colours::transparentWhite, r.getX() + r.getWidth() * 0.18f,
                                   r.getY() + r.getHeight() * 0.6f, true));
  g.fillRoundedRectangle(r, radius);
  fillTiled(g, textures().grain, r, radius);
  // 上の縁の光
  g.setColour(Colours::white.withAlpha(0.14f));
  g.fillRect(r.getX() + radius, r.getY(), r.getWidth() - radius * 2.0f, 1.0f);
}

void drawTray(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  g.setColour(colourOf(c, trayColourId));
  g.fillRoundedRectangle(r, radius);
  fillTiled(g, textures().grain, r, radius);
  innerShadow(g, r, radius, 8.0f, 0.38f);
  // 下の縁（くぼみの縁に当たる光）
  g.setColour(Colours::white.withAlpha(0.10f));
  g.fillRect(r.getX() + radius, r.getBottom() - 1.0f, r.getWidth() - radius * 2.0f, 1.0f);
}

void drawBezel(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  const auto bezel = colourOf(c, bezelColourId);
  // 筐体に落ちる影（下に 1px）
  g.setColour(Colours::black.withAlpha(0.25f));
  g.fillRoundedRectangle(r.translated(0.0f, 1.0f), radius);
  g.setGradientFill(ColourGradient(bezel.brighter(0.3f), 0.0f, r.getY(), bezel.darker(0.45f), 0.0f, r.getBottom(), false));
  g.fillRoundedRectangle(r, radius);
  g.setColour(colourOf(c, edgeColourId).withAlpha(0.9f));
  g.drawRoundedRectangle(r.reduced(0.75f), radius, 1.5f);
}

void drawLcd(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  g.setColour(colourOf(c, lcdColourId));
  g.fillRoundedRectangle(r, radius);
  fillTiled(g, textures().pixelGrid, r, radius);
  innerShadow(g, r, radius, 7.0f, 0.5f);
}

Rectangle<float> drawScreen(Graphics& g, Rectangle<float> r, const Component& c, float pad) {
  drawBezel(g, r, c, pad + 4.0f);
  const auto lcd = r.reduced(pad);
  drawLcd(g, lcd, c, 4.0f);
  return lcd;
}

void drawGlass(Graphics& g, Rectangle<float> lcd, const Component& c) {
  fillTiled(g, textures().scanlines, lcd, 4.0f);
  // 斜めの映り込み（左上から 3 割ほど）
  const auto from = lcd.getTopLeft();
  const auto to = from + Point<float>(std::cos(degreesToRadians(28.0f)), std::sin(degreesToRadians(28.0f))) *
                             (lcd.getWidth() * 0.55f);
  ColourGradient glare(Colours::white.withAlpha(0.075f), from, Colours::transparentWhite, to, false);
  glare.addColour(0.58, Colours::white.withAlpha(0.04f));
  glare.addColour(0.6, Colours::transparentWhite);
  g.setGradientFill(glare);
  g.fillRoundedRectangle(lcd, 4.0f);
  g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), 0.0f, lcd.getY(), Colours::transparentWhite, 0.0f,
                                   lcd.getY() + lcd.getHeight() * 0.18f, false));
  g.fillRoundedRectangle(lcd, 4.0f);
  drawCornerBrackets(g, lcd.reduced(3.0f), colourOf(c, lightColourId).withAlpha(0.7f), 7.0f, 2.0f);
}

void drawScrew(Graphics& g, Point<float> centre, float radius, const Component& c) {
  const auto r = Rectangle<float>(radius * 2.0f, radius * 2.0f).withCentre(centre);
  g.setColour(Colours::black.withAlpha(0.35f));
  g.fillEllipse(r.translated(0.0f, 0.8f).expanded(0.5f));
  const auto light = colourOf(c, keyTopColourId).brighter(0.15f);
  const auto dark = colourOf(c, edgeColourId).brighter(0.15f);
  g.setGradientFill(ColourGradient(light, r.getX(), r.getY(), dark, r.getRight(), r.getBottom(), false));
  g.fillEllipse(r);
  // 十字の溝
  g.setColour(colourOf(c, keySideColourId).withAlpha(0.8f));
  const float s = radius * 0.55f;
  g.drawLine(centre.x - s, centre.y - s, centre.x + s, centre.y + s, 1.2f);
  g.drawLine(centre.x - s, centre.y + s, centre.x + s, centre.y - s, 1.2f);
}

void drawGroove(Graphics& g, float y, float x1, float x2, const Component& c) {
  g.setColour(colourOf(c, trayColourId).darker(0.3f));
  g.fillRect(x1, y, x2 - x1, 1.0f);
  g.setColour(Colours::white.withAlpha(0.10f));
  g.fillRect(x1, y + 1.0f, x2 - x1, 1.0f);
}

void drawNumberTag(Graphics& g, Rectangle<float> r, const String& text, const Component& c) {
  g.setColour(Colours::black.withAlpha(0.3f));
  g.fillRoundedRectangle(r.translated(0.0f, 1.0f), 3.0f);
  g.setColour(colourOf(c, markColourId));
  g.fillRoundedRectangle(r, 3.0f);
  g.setColour(colourOf(c, trayColourId));
  g.setFont(Font(FontOptions(jmin(11.0f, r.getHeight() - 2.0f), Font::bold)));
  g.drawText(text, r, Justification::centred, false);
}

void drawLed(Graphics& g, Point<float> centre, float radius, Colour colour, bool lit) {
  const auto r = Rectangle<float>(radius * 2.0f, radius * 2.0f).withCentre(centre);
  if (lit) {
    g.setGradientFill(ColourGradient(colour.withAlpha(0.45f), centre, colour.withAlpha(0.0f),
                                     centre.translated(radius * 2.6f, 0.0f), true));
    g.fillEllipse(r.expanded(radius * 1.6f));
  }
  g.setColour(Colours::black.withAlpha(0.4f));
  g.fillEllipse(r.expanded(0.8f));
  g.setColour(lit ? colour : colour.darker(1.2f).withMultipliedSaturation(0.5f));
  g.fillEllipse(r);
  g.setColour(Colours::white.withAlpha(lit ? 0.7f : 0.2f));
  g.fillEllipse(Rectangle<float>(radius * 0.7f, radius * 0.7f).withCentre(centre.translated(-radius * 0.3f, -radius * 0.3f)));
}

void drawSilk(Graphics& g, const String& text, Rectangle<float> area, Justification j, const Component& c, float size) {
  g.setColour(colourOf(c, silkColourId));
  g.setFont(Font(FontOptions(size, Font::bold)).withExtraKerningFactor(0.06f));
  g.drawText(text, area, j, true);
}

void drawCornerBrackets(Graphics& g, Rectangle<float> r, Colour colour, float length, float thickness) {
  if (r.getWidth() < length * 2.0f || r.getHeight() < length * 2.0f) {
    return;
  }
  g.setColour(colour);
  const float l = length;
  const float t = thickness;
  // 左上・右上・左下・右下
  g.fillRect(r.getX(), r.getY(), l, t);
  g.fillRect(r.getX(), r.getY(), t, l);
  g.fillRect(r.getRight() - l, r.getY(), l, t);
  g.fillRect(r.getRight() - t, r.getY(), t, l);
  g.fillRect(r.getX(), r.getBottom() - t, l, t);
  g.fillRect(r.getX(), r.getBottom() - l, t, l);
  g.fillRect(r.getRight() - l, r.getBottom() - t, l, t);
  g.fillRect(r.getRight() - t, r.getBottom() - l, t, l);
}

void drawPlayMark(Graphics& g, Point<float> left, float height, Colour colour) {
  Path p;
  p.addTriangle(left.x, left.y - height / 2.0f, left.x, left.y + height / 2.0f, left.x + height * 0.6f, left.y);
  g.setColour(colour);
  g.fillPath(p);
}

Keyboard::Keyboard(MidiKeyboardState& state) : MidiKeyboardComponent(state, horizontalKeyboard) {
  setBlackNoteLengthProportion(0.64f);
  setBlackNoteWidthProportion(0.62f);
}

void Keyboard::drawFelt(Graphics& g, Rectangle<float> area) {
  const auto felt = area.withHeight(FELT);
  const auto colour = colourOf(*this, primaryColourId).darker(0.9f);
  g.setGradientFill(ColourGradient(colour.brighter(0.15f), 0.0f, felt.getY(), colour.darker(0.3f), 0.0f,
                                   felt.getBottom(), false));
  g.fillRect(felt);
  fillTiled(g, textures().grain, felt, 0.0f);
}

void Keyboard::drawWhiteNote(int midiNoteNumber, Graphics& g, Rectangle<float> area, bool isDown, bool isOver,
                             Colour, Colour textColour) {
  // キーのすき間に見える奥
  g.setColour(colourOf(*this, trayColourId).darker(0.8f));
  g.fillRect(area);

  auto key = area.withTrimmedLeft(1.0f).withTrimmedTop(FELT);
  if (midiNoteNumber == getRangeEnd()) {
    key = key.withTrimmedRight(1.0f);
  }
  auto ivory = findColour(whiteNoteColourId);
  if (isOver && !isDown) {
    ivory = ivory.brighter(0.08f);
  }
  const float lip = isDown ? 2.0f : WHITE_LIP;
  const float radius = 3.0f;

  // 手前の厚み（下の角は丸い）
  Path body;
  body.addRoundedRectangle(key.getX(), key.getY(), key.getWidth(), key.getHeight() - 0.5f, radius, radius, false,
                           false, true, true);
  g.setGradientFill(ColourGradient(ivory.darker(0.45f), 0.0f, key.getBottom() - lip, ivory.darker(0.75f), 0.0f,
                                   key.getBottom(), false));
  g.fillPath(body);

  // 上の面
  const auto face = key.withTrimmedBottom(lip);
  ColourGradient faceFill(ivory.darker(0.12f), 0.0f, face.getY(), ivory.darker(0.06f), 0.0f, face.getBottom(), false);
  faceFill.addColour(0.3, ivory);
  g.setGradientFill(faceFill);
  g.fillRoundedRectangle(face, 1.5f);
  if (isDown) {
    g.setColour(findColour(keyDownOverlayColourId).withMultipliedAlpha(0.5f));
    g.fillRoundedRectangle(face, 1.5f);
  }
  // 角の光と影
  g.setColour(Colours::white.withAlpha(0.55f));
  g.fillRect(face.getX() + 1.0f, face.getBottom() - 1.0f, face.getWidth() - 2.0f, 1.0f);
  g.setColour(Colours::white.withAlpha(0.22f));
  g.fillRect(face.getX(), face.getY(), 1.0f, face.getHeight());
  g.setColour(Colours::black.withAlpha(0.12f));
  g.fillRect(face.getRight() - 1.0f, face.getY(), 1.0f, face.getHeight());

  // フェルトの落とす影（押すとキーが沈んで深くなる）
  const float shadow = isDown ? 12.0f : 4.0f;
  g.setGradientFill(ColourGradient(Colours::black.withAlpha(isDown ? 0.38f : 0.25f), 0.0f, key.getY(),
                                   Colours::transparentBlack, 0.0f, key.getY() + shadow, false));
  g.fillRect(key.withHeight(shadow));

  // C の音名（手前に小さく）
  const auto text = getWhiteNoteText(midiNoteNumber);
  if (text.isNotEmpty()) {
    g.setColour(textColour.withAlpha(0.5f));
    g.setFont(FontOptions(9.0f, Font::bold));
    g.drawText(text, face.withTrimmedBottom(3.0f), Justification::centredBottom, false);
  }

  drawFelt(g, area);
}

void Keyboard::drawBlackNote(int, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour noteFillColour) {
  const auto key = area.withTrimmedTop(FELT).reduced(0.5f, 0.0f);
  auto base = noteFillColour.darker(0.7f);
  if (isOver && !isDown) {
    base = base.brighter(0.3f);
  }

  // 白鍵に落とす影
  g.setColour(Colours::black.withAlpha(isDown ? 0.18f : 0.32f));
  g.fillRoundedRectangle(key.translated(isDown ? 1.0f : 2.5f, isDown ? 1.0f : 3.0f), 2.5f);

  // 側面
  g.setColour(base.darker(0.6f));
  g.fillRoundedRectangle(key, 2.0f);

  // 上の面と前の斜面
  const float slope = isDown ? 3.0f : BLACK_SLOPE;
  const auto top = key.reduced(2.0f, 0.0f).withTrimmedBottom(slope);
  g.setGradientFill(ColourGradient(base.darker(0.3f), 0.0f, top.getY(), base.brighter(0.25f), 0.0f, top.getBottom(),
                                   false));
  g.fillRoundedRectangle(top, 1.5f);
  const Rectangle<float> front(key.getX() + 1.0f, top.getBottom(), key.getWidth() - 2.0f, slope - 1.0f);
  g.setGradientFill(ColourGradient(base.brighter(0.6f), 0.0f, front.getY(), base.brighter(0.1f), 0.0f,
                                   front.getBottom(), false));
  g.fillRoundedRectangle(front, 1.5f);
  if (isDown) {
    g.setColour(findColour(keyDownOverlayColourId).withMultipliedAlpha(0.55f));
    g.fillRoundedRectangle(top, 1.5f);
  }

  // つや（縦の細い光）
  g.setColour(Colours::white.withAlpha(isDown ? 0.08f : 0.16f));
  g.fillRect(top.getX() + 2.0f, top.getY() + 5.0f, 1.5f, jmax(0.0f, top.getHeight() - 9.0f));

  drawFelt(g, area);
}

void Keyboard::drawUpDownButton(Graphics& g, int w, int h, bool isMouseOver, bool isButtonPressed,
                                bool movesOctavesUp) {
  const Rectangle<float> r(0.0f, 0.0f, (float)w, (float)h);
  g.setColour(colourOf(*this, trayColourId).darker(0.8f));
  g.fillRect(r);

  // 小さなキー（押すと側面が隠れて沈む）
  const auto cap = r.reduced(3.0f, 0.0f).withTrimmedTop(FELT + 3.0f).withTrimmedBottom(3.0f);
  g.setColour(colourOf(*this, keySideColourId));
  g.fillRoundedRectangle(cap, 4.0f);
  const auto face = isButtonPressed ? cap.withTrimmedTop(2.0f).withTrimmedBottom(1.0f) : cap.withTrimmedBottom(4.0f);
  auto top = colourOf(*this, keyTopColourId);
  if (isMouseOver && !isButtonPressed) {
    top = top.brighter(0.08f);
  }
  g.setGradientFill(ColourGradient(top, 0.0f, face.getY(), colourOf(*this, keyBottomColourId), 0.0f,
                                   face.getBottom(), false));
  g.fillRoundedRectangle(face, 4.0f);
  g.setColour(Colours::white.withAlpha(0.3f));
  g.drawHorizontalLine((int)face.getY() + 1, face.getX() + 3.0f, face.getRight() - 3.0f);

  // ◀ / ▶
  Path arrow;
  const auto centre = face.getCentre();
  const float s = 5.0f;
  if (movesOctavesUp) {
    arrow.addTriangle(centre.x - s * 0.6f, centre.y - s, centre.x - s * 0.6f, centre.y + s, centre.x + s * 0.7f,
                      centre.y);
  } else {
    arrow.addTriangle(centre.x + s * 0.6f, centre.y - s, centre.x + s * 0.6f, centre.y + s, centre.x - s * 0.7f,
                      centre.y);
  }
  g.setColour(colourOf(*this, keyTextColourId));
  g.fillPath(arrow);

  drawFelt(g, r);
}

}  // namespace sana_gui::console
