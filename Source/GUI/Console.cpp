#include "Console.h"

#include "Theme.h"

namespace sana_gui::console {

namespace {
// 敷き詰める小さな模様（メッセージスレッドだけで作る。毎回作り直さない）。
// 画像は Direct2D のネイティブ画像になりうるので、関数の static ではなく JUCE の終了処理の中で消す（DLL を外すときに消すと落ちうる）
struct Textures : public DeletedAtShutdown {
  Image grain;      // 筐体: ざらつき＋印刷のドット（6px おき）
  Image pixelGrid;  // 液晶: 画素の格子（3px おき）
  Image scanlines;  // ガラス: 走査線（3px おき）

  ~Textures() override { clearSingletonInstance(); }
  JUCE_DECLARE_SINGLETON_INLINE(Textures, false)

  Textures() {
    constexpr int GRAIN = 48;
    grain = Image(Image::ARGB, GRAIN, GRAIN, true);
    {
      Image::BitmapData data(grain, Image::BitmapData::writeOnly);
      for (int y = 0; y < GRAIN; ++y) {
        for (int x = 0; x < GRAIN; ++x) {
          Colour c = Colours::transparentBlack;
          if (x % 6 == 2 && y % 6 == 2) {
            c = Colours::white.withAlpha(0.07f);
          } else if ((x % 6 == 1 || x % 6 == 3) && y % 6 == 2) {
            c = Colours::white.withAlpha(0.025f);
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

const Textures& textures() { return *Textures::getInstance(); }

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

// 透けた筐体の中の配線（基板の線は横・縦・45 度。端に半田の点）。1 回だけ作る
struct Circuit {
  static constexpr float CELL = 12.0f;
  static constexpr int COLUMNS = 96;  // 1152 x 864 まで（拡大前の大きさ）
  static constexpr int ROWS = 72;

  Path traces;
  std::vector<Point<float>> pads;

  Circuit() {
    Random random(0xC1C17);  // 毎回同じ配線
    for (int i = 0; i < 90; ++i) {
      int x = random.nextInt(COLUMNS);
      int y = random.nextInt(ROWS);
      Point<float> p{(float)x * CELL, (float)y * CELL};
      traces.startNewSubPath(p);
      pads.push_back(p);
      const int segments = 2 + random.nextInt(3);
      for (int s = 0; s < segments; ++s) {
        const int length = 2 + random.nextInt(6);
        switch (random.nextInt(4)) {
          case 0: x += length; break;
          case 1: y += length; break;
          case 2: x += length; y += length; break;
          default: x += length; y -= length; break;
        }
        p = {(float)x * CELL, (float)y * CELL};
        traces.lineTo(p);
      }
      pads.push_back(p);
    }
  }
};

void drawTraces(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  const auto trace = colourOf(c, traceColourId);
  if (trace.isTransparent()) {
    return;
  }
  static const Circuit circuit;
  Graphics::ScopedSaveState state(g);
  Path outline;
  outline.addRoundedRectangle(r, radius);
  g.reduceClipRegion(outline);
  const auto at = AffineTransform::translation(r.getX(), r.getY());
  g.setColour(trace);
  g.strokePath(circuit.traces, PathStrokeType(2.0f, PathStrokeType::mitered, PathStrokeType::rounded), at);
  const auto pad = colourOf(c, primaryColourId).withAlpha(0.55f);
  const auto hole = colourOf(c, shellColourId);
  for (auto p : circuit.pads) {
    p = p.transformedBy(at);
    g.setColour(pad);
    g.fillEllipse(p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
    g.setColour(hole);
    g.fillEllipse(p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f);
  }
}
}  // namespace

void drawShell(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  const auto shell = colourOf(c, shellColourId);
  g.setColour(shell);
  g.fillRoundedRectangle(r, radius);
  // 上から光が当たり、下ほど沈む（上 28% まで白、下は濃い紫）
  {
    ColourGradient light(Colours::white.withAlpha(0.10f), 0.0f, r.getY(), Colour(0x470c0628), 0.0f, r.getBottom(), false);
    light.addColour(0.28, Colours::white.withAlpha(0.0f));
    g.setGradientFill(light);
    g.fillRoundedRectangle(r, radius);
  }
  // 左上のつや（横長の楕円）
  {
    const float cx = r.getX() + r.getWidth() * 0.18f, cy = r.getY();
    const float rx = r.getWidth() * 0.55f, ry = jmin(r.getHeight(), 540.0f) * 0.35f;
    ColourGradient gloss(Colours::white.withAlpha(0.20f), cx, cy, Colours::transparentWhite, cx + rx, cy, true);
    gloss.addColour(0.7, Colours::transparentWhite);
    FillType fill(gloss);
    fill.transform = AffineTransform::scale(1.0f, ry / rx, cx, cy);
    g.setFillType(fill);
    g.fillRoundedRectangle(r, radius);
  }
  fillTiled(g, textures().grain, r, radius);
  drawTraces(g, r, c, radius);
}

void drawTray(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  // 外の下の縁に光
  g.setColour(Colours::white.withAlpha(0.22f));
  g.fillRoundedRectangle(r.translated(0.0f, 1.0f), radius);
  g.setColour(colourOf(c, trayColourId));
  g.fillRoundedRectangle(r, radius);
  innerShadow(g, r, radius, 6.0f, 0.6f);
  // 内の下の縁
  g.setColour(Colours::white.withAlpha(0.12f));
  g.fillRect(r.getX() + radius, r.getBottom() - 1.0f, r.getWidth() - radius * 2.0f, 1.0f);
}

void drawBezel(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  const auto bezel = colourOf(c, bezelColourId);
  // 筐体に落ちる影
  g.setColour(Colours::black.withAlpha(0.3f));
  g.fillRoundedRectangle(r.translated(0.0f, 2.0f), radius);
  g.setGradientFill(ColourGradient(bezel.brighter(0.3f), 0.0f, r.getY(), bezel.darker(0.45f), 0.0f, r.getBottom(), false));
  g.fillRoundedRectangle(r, radius);
  g.setColour(bezel.darker(0.6f));
  g.drawRoundedRectangle(r.reduced(0.5f), radius, 1.0f);
}

void drawLcd(Graphics& g, Rectangle<float> r, const Component& c, float radius) {
  g.setColour(colourOf(c, lcdColourId));
  g.fillRoundedRectangle(r, radius);
  fillTiled(g, textures().pixelGrid, r, radius);
  innerShadow(g, r, radius, 8.0f, 0.75f);
  g.setColour(Colours::black.withAlpha(0.6f));
  g.drawRoundedRectangle(r.reduced(0.5f), radius, 1.0f);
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
  drawCornerBrackets(g, lcd.reduced(3.0f), colourOf(c, lightColourId), 6.0f, 2.0f);
}

namespace {
// 角ごとに丸みの違う四角（右下だけ大きく丸い。E4 のベゼル）
Path bezelPath(Rectangle<float> r, float radius, float bottomRight) {
  radius = jmin(radius, r.getWidth() / 2.0f, r.getHeight() / 2.0f);
  bottomRight = jmin(bottomRight, r.getWidth() / 2.0f, r.getHeight() / 2.0f);
  const float x = r.getX(), y = r.getY(), right = r.getRight(), bottom = r.getBottom();
  Path p;
  p.startNewSubPath(x + radius, y);
  p.lineTo(right - radius, y);
  p.quadraticTo(right, y, right, y + radius);
  p.lineTo(right, bottom - bottomRight);
  p.quadraticTo(right, bottom, right - bottomRight, bottom);
  p.lineTo(x + radius, bottom);
  p.quadraticTo(x, bottom, x, bottom - radius);
  p.lineTo(x, y + radius);
  p.quadraticTo(x, y, x + radius, y);
  p.closeSubPath();
  return p;
}
}  // namespace

void drawGlowBezel(Graphics& g, Rectangle<float> r, const Component& c, float nubY, bool glow) {
  const auto green = colourOf(c, lightColourId);
  const auto bezel = colourOf(c, bezelColourId);
  const auto dark = bezel.darker(0.5f);
  constexpr float RADIUS = 12.0f, CORNER = 30.0f;
  // 筐体に落ちる影
  g.setColour(Colours::black.withAlpha(0.28f));
  g.fillPath(bezelPath(r.translated(0.0f, 8.0f).expanded(2.0f), RADIUS, CORNER));
  g.setColour(Colours::black.withAlpha(0.18f));
  g.fillPath(bezelPath(r.translated(0.0f, 10.0f).expanded(5.0f), RADIUS + 3.0f, CORNER + 3.0f));
  if (glow) {
    // 緑の光のにじみ
    for (int i = 5; i >= 1; --i) {
      const float e = 4.0f + (float)i * 2.0f;
      g.setColour(green.withAlpha(0.045f));
      g.fillPath(bezelPath(r.expanded(e), RADIUS + e, CORNER + e));
    }
  }
  // 外から: 濃い縁 1px、光る輪 3px、濃い輪 1px、本体
  g.setColour(bezel);
  g.fillPath(bezelPath(r.expanded(5.0f), RADIUS + 5.0f, CORNER + 5.0f));
  g.setColour(glow ? green : colourOf(c, keyBottomColourId));
  g.fillPath(bezelPath(r.expanded(4.0f), RADIUS + 4.0f, CORNER + 4.0f));
  g.setColour(dark);
  g.fillPath(bezelPath(r.expanded(1.0f), RADIUS + 1.0f, CORNER + 1.0f));
  g.setGradientFill(ColourGradient(bezel.brighter(0.3f), 0.0f, r.getY(), dark, 0.0f, r.getBottom(), false));
  g.fillPath(bezelPath(r, RADIUS, CORNER));
  // 左の突起（流れの図の線がつながるところ）
  if (nubY >= 0.0f) {
    g.setColour(green);
    g.fillRoundedRectangle(r.getX() - 9.0f, nubY, 9.0f, 14.0f, 3.0f);
  }
}

void drawGrille(Graphics& g, Rectangle<float> r, const Component& c) {
  Graphics::ScopedSaveState state(g);
  g.reduceClipRegion(bezelPath(r, 10.0f, 26.0f));
  const auto dark = colourOf(c, bezelColourId);
  for (float y = r.getY() + 5.0f; y < r.getBottom(); y += 10.0f) {
    for (float x = r.getX() + 5.0f; x < r.getRight(); x += 10.0f) {
      g.setColour(Colours::white.withAlpha(0.22f));
      g.fillEllipse(x - 2.5f, y - 0.3f, 5.0f, 5.0f);
      g.setColour(dark);
      g.fillEllipse(x - 2.3f, y - 3.1f, 4.6f, 4.6f);
    }
  }
}

void drawSparkle(Graphics& g, Point<float> topLeft, Colour colour) {
  fillSvg(g, "M4 0h1v3H4zM4 6h1v3H4zM0 4h3v1H0zM6 4h3v1H6zM3 3h3v3H3z", {topLeft.x, topLeft.y, 9.0f, 9.0f}, 9.0f, 9.0f,
          colour);
}

void drawDpad(Graphics& g, Rectangle<float> r, const Component& c) {
  const auto tray = colourOf(c, trayColourId);
  const auto bezel = colourOf(c, bezelColourId);
  const float arm = r.getWidth() / 3.0f;
  const Rectangle<float> vertical(r.getX() + arm, r.getY(), arm, r.getHeight());
  const Rectangle<float> horizontal(r.getX(), r.getCentreY() - arm / 2.0f, r.getWidth(), arm);
  g.setColour(bezel.darker(0.3f));
  g.fillRoundedRectangle(vertical.translated(0.0f, 2.0f), 3.0f);
  g.fillRoundedRectangle(horizontal.translated(0.0f, 2.0f), 3.0f);
  g.setGradientFill(ColourGradient(tray.brighter(0.12f), 0.0f, r.getY(), tray.darker(0.12f), 0.0f, r.getBottom(), false));
  g.fillRoundedRectangle(vertical, 3.0f);
  g.setGradientFill(ColourGradient(tray.brighter(0.3f), 0.0f, horizontal.getY(), tray.darker(0.1f), 0.0f,
                                   horizontal.getBottom(), false));
  g.fillRoundedRectangle(horizontal, 3.0f);
  g.setColour(bezel);
  g.fillEllipse(Rectangle<float>(8.0f, 8.0f).withCentre(r.getCentre()));
}

void fillSvg(Graphics& g, const char* d, Rectangle<float> box, float viewWidth, float viewHeight, Colour colour,
             float stroke, bool evenOdd) {
  // 同じ文字列は 1 回だけ読む（メッセージスレッドだけ）
  static std::map<const char*, Path> cache;
  auto it = cache.find(d);
  if (it == cache.end()) {
    it = cache.emplace(d, Drawable::parseSVGPath(String::fromUTF8(d))).first;
  }
  Path path = it->second;
  path.setUsingNonZeroWinding(!evenOdd);
  const auto t = AffineTransform::scale(box.getWidth() / viewWidth, box.getHeight() / viewHeight)
                     .translated(box.getX(), box.getY());
  g.setColour(colour);
  if (stroke > 0.0f) {
    g.strokePath(path, PathStrokeType(stroke * box.getWidth() / viewWidth, PathStrokeType::mitered, PathStrokeType::butt),
                 t);
  } else {
    g.fillPath(path, t);
  }
}

void drawGlare(Graphics& g, Rectangle<float> lcd, float radius) {
  const auto from = lcd.getTopLeft();
  const auto to = from + Point<float>(std::cos(degreesToRadians(28.0f)), std::sin(degreesToRadians(28.0f))) *
                             (lcd.getWidth() * 0.55f);
  ColourGradient glare(Colours::white.withAlpha(0.075f), from, Colours::transparentWhite, to, false);
  glare.addColour(0.58, Colours::white.withAlpha(0.04f));
  glare.addColour(0.6, Colours::transparentWhite);
  g.setGradientFill(glare);
  g.fillRoundedRectangle(lcd, radius);
}

void drawScrew(Graphics& g, Point<float> centre, float radius, const Component& c) {
  const auto r = Rectangle<float>(radius * 2.0f, radius * 2.0f).withCentre(centre);
  g.setColour(Colours::black.withAlpha(0.35f));
  g.fillEllipse(r.translated(0.0f, 1.0f));
  const auto light = colourOf(c, keyTopColourId).brighter(0.12f);
  const auto dark = colourOf(c, keyBottomColourId).darker(0.25f);
  g.setGradientFill(ColourGradient(light, centre.x - radius * 0.3f, centre.y - radius * 0.4f, dark, centre.x + radius,
                                   centre.y + radius, true));
  g.fillEllipse(r);
  // 斜めの溝
  const float a = degreesToRadians(-35.0f);
  const Point<float> d(std::cos(a) * radius * 0.7f, std::sin(a) * radius * 0.7f);
  g.setColour(colourOf(c, keySideColourId));
  g.drawLine({centre - d, centre + d}, 1.6f);
}

void drawGroove(Graphics& g, float y, float x1, float x2, const Component& c) {
  g.setColour(colourOf(c, trayColourId).darker(0.3f));
  g.fillRect(x1, y, x2 - x1, 1.0f);
  g.setColour(Colours::white.withAlpha(0.10f));
  g.fillRect(x1, y + 1.0f, x2 - x1, 1.0f);
}

void drawNumberTag(Graphics& g, Rectangle<float> r, const String& text, const Component& c) {
  g.setColour(Colours::black.withAlpha(0.5f));
  g.fillRoundedRectangle(r.translated(0.0f, 1.0f), 4.0f);
  g.setColour(colourOf(c, markColourId));
  g.fillRoundedRectangle(r, 4.0f);
  g.setColour(colourOf(c, keyTextColourId));
  g.setFont(shellFont(jmin(10.0f, r.getHeight() - 3.0f)));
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
  g.setFont(shellFont(size).withExtraKerningFactor(0.08f));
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

namespace {
// 7 セグメントの寸法（数字の高さに対する割合）
constexpr float SEG_WIDTH = 0.52f;     // 数字の幅
constexpr float SEG_THICK = 0.14f;     // 画の太さ
constexpr float SEG_SPACING = 0.2f;    // 数字と数字の間
constexpr float SEG_SLANT = 0.08f;     // 右に倒す量
constexpr float SEG_GHOST_ALPHA = 0.1f;

// 画 a b c d e f g（上・右上・右下・下・左下・左上・真ん中）
uint8_t segmentsOf(juce_wchar ch) {
  switch (ch) {
    case '0': return 0b1111110;
    case '1': return 0b0110000;
    case '2': return 0b1101101;
    case '3': return 0b1111001;
    case '4': return 0b0110011;
    case '5': return 0b1011011;
    case '6': return 0b1011111;
    case '7': return 0b1110000;
    case '8': return 0b1111111;
    case '9': return 0b1111011;
    case '-': return 0b0000001;
    case '+': return 0b0000001;
    default: return 0;
  }
}

// 横か縦の 1 画（両端のとがった六角形）
Path segmentPath(Point<float> from, Point<float> to, float thick) {
  const float h = thick * 0.5f;
  Path p;
  if (juce::exactlyEqual(from.y, to.y)) {
    p.addTriangle(from.x, from.y, from.x + h, from.y - h, from.x + h, from.y + h);
    p.addRectangle(from.x + h, from.y - h, to.x - from.x - thick, thick);
    p.addTriangle(to.x, to.y, to.x - h, to.y - h, to.x - h, to.y + h);
  } else {
    p.addTriangle(from.x, from.y, from.x - h, from.y + h, from.x + h, from.y + h);
    p.addRectangle(from.x - h, from.y + h, thick, to.y - from.y - thick);
    p.addTriangle(to.x, to.y, to.x - h, to.y - h, to.x + h, to.y - h);
  }
  return p;
}

// 数字 1 つ分の画（bits の立っている画だけ。ghost なら全部）
Path digitPath(uint8_t bits, bool plus, float x, float y, float height) {
  const float w = height * SEG_WIDTH;
  const float t = height * SEG_THICK;
  const float gap = t * 0.25f;
  const float l = x + t * 0.5f, r = x + w - t * 0.5f;
  const float top = y + t * 0.5f, mid = y + height * 0.5f, bottom = y + height - t * 0.5f;
  const std::array<std::pair<Point<float>, Point<float>>, 7> lines{{
      {{l + gap, top}, {r - gap, top}},        // a
      {{r, top + gap}, {r, mid - gap}},        // b
      {{r, mid + gap}, {r, bottom - gap}},     // c
      {{l + gap, bottom}, {r - gap, bottom}},  // d
      {{l, mid + gap}, {l, bottom - gap}},     // e
      {{l, top + gap}, {l, mid - gap}},        // f
      {{l + gap, mid}, {r - gap, mid}},        // g
  }};
  Path p;
  for (int i = 0; i < 7; ++i) {
    if ((bits >> (6 - i)) & 1u) {
      p.addPath(segmentPath(lines[(size_t)i].first, lines[(size_t)i].second, t));
    }
  }
  if (plus) {
    const float cx = x + w * 0.5f;
    p.addPath(segmentPath({cx, mid - height * 0.25f}, {cx, mid + height * 0.25f}, t));
  }
  // 右に倒す（下の辺を軸に）
  p.applyTransform(AffineTransform::shear(-SEG_SLANT, 0.0f).translated(SEG_SLANT * (y + height), 0.0f));
  return p;
}

// E4 のアイコン（view x view の座標。stroke > 0 なら線）
struct VectorIcon {
  const char* d;
  float view;  // 高さ（横長のアイコンは aspect で幅を広げる）
  float stroke;
  bool evenOdd;
  float aspect = 1.0f;
};

const VectorIcon* vectorIcon(const String& name) {
  static const VectorIcon wave{"M0.5 8.5h2v-6h3v6h3v-6h2", 11.0f, 1.6f, false};
  static const VectorIcon layers{"M0.5 4.5h7v6h-7zM3.5 0.5h7v6h-3", 11.0f, 1.4f, false};
  static const VectorIcon effects{"M5 0h1v4H5zM5 7h1v4H5zM0 5h4v1H0zM7 5h4v1H7zM4 4h3v3H4z", 11.0f, 0.0f, false};
  static const VectorIcon settings{"M4 0h3v2H4zM4 9h3v2H4zM0 4h2v3H0zM9 4h2v3H9zM2 2h7v7H2zM4 4v3h3V4z", 11.0f, 0.0f, true};
  static const VectorIcon mixer{"M1 0h2v9H1zM6 0h2v9H6zM0 5h4v2H0zM5 2h4v2H5z", 9.0f, 0.0f, false};
  static const VectorIcon circuit{"M2 2h5v5H2zM0 3h2v1H0zM0 5h2v1H0zM7 3h2v1H7zM7 5h2v1H7zM3 0h1v2H3zM5 0h1v2H5zM3 7h1v2H3zM5 7h1v2H5z",
                                  9.0f, 0.0f, false};
  static const VectorIcon chorus{"M0 3h2v1H0zM2 2h2v1H2zM4 3h2v1H4zM6 2h3v1H6zM0 6h2v1H0zM2 5h2v1H2zM4 6h2v1H4zM6 5h3v1H6z", 9.0f,
                                 0.0f, false};
  static const VectorIcon echo{"M0 1h2v8H0zM3 3h2v6H3zM6 5h2v4H6z", 9.0f, 0.0f, false};
  static const VectorIcon reverb{"M3 3h3v3H3zM1 1h7v1H1zM1 7h7v1H1zM1 1h1v7H1zM7 1h1v7H7z", 9.0f, 0.0f, false};
  static const VectorIcon out{"M0 3h2v3H0zM2 2h1v5H2zM3 1h1v7H3zM5 3h1v3H5zM7 1h1v7H7z", 9.0f, 0.0f, false};
  if (name == "wave") return &wave;
  if (name == "layers") return &layers;
  if (name == "effects") return &effects;
  if (name == "settings") return &settings;
  if (name == "mixer") return &mixer;
  if (name == "circuit") return &circuit;
  if (name == "chorus") return &chorus;
  if (name == "echo") return &echo;
  if (name == "reverb") return &reverb;
  if (name == "out") return &out;
  // 音量の型（E4: 28x15 の線で形を描く）
  static const VectorIcon pluck{"M1 13L3 2L27 13", 15.0f, 2.0f, false, 28.0f / 15.0f};
  static const VectorIcon hold{"M1 13L3 3H25L27 13", 15.0f, 2.0f, false, 28.0f / 15.0f};
  static const VectorIcon swell{"M1 13L26 3L27 13", 15.0f, 2.0f, false, 28.0f / 15.0f};
  static const VectorIcon tremolo{"M1 13L3 3L7 8L11 3L15 8L19 3L23 8L27 13", 15.0f, 2.0f, false, 28.0f / 15.0f};
  if (name == "env-pluck") return &pluck;
  if (name == "env-hold") return &hold;
  if (name == "env-swell") return &swell;
  if (name == "env-tremolo") return &tremolo;
  return nullptr;
}
}  // namespace

float sevenSegmentWidth(const String& digits, float height) {
  float width = 0.0f;
  for (auto ch : digits) {
    width += ch == '.' ? height * SEG_THICK + height * SEG_SPACING * 0.5f : height * (SEG_WIDTH + SEG_SPACING);
  }
  return jmax(0.0f, width - height * SEG_SPACING * 0.5f);
}

float drawSevenSegment(Graphics& g, const String& digits, Point<float> topLeft, float height, Colour colour) {
  float x = topLeft.x;
  Path ghost, lit;
  for (auto ch : digits) {
    if (ch == '.') {
      const float t = height * SEG_THICK;
      lit.addRectangle(x - height * SEG_SPACING * 0.35f, topLeft.y + height - t, t, t);
      x += t + height * SEG_SPACING * 0.5f;
      continue;
    }
    ghost.addPath(digitPath(0b1111111, false, x, topLeft.y, height));
    lit.addPath(digitPath(segmentsOf(ch), ch == '+', x, topLeft.y, height));
    x += height * (SEG_WIDTH + SEG_SPACING);
  }
  g.setColour(colour.withMultipliedAlpha(SEG_GHOST_ALPHA));
  g.fillPath(ghost);
  // にじみ（光る液晶）
  g.setColour(colour.withMultipliedAlpha(0.22f));
  g.strokePath(lit, PathStrokeType(height * SEG_THICK * 0.6f));
  g.setColour(colour);
  g.fillPath(lit);
  return x - topLeft.x;
}

String leadingNumber(const String& text) {
  int end = 0;
  bool digit = false;
  for (; end < text.length(); ++end) {
    const auto ch = text[end];
    if (CharacterFunctions::isDigit(ch)) {
      digit = true;
    } else if (!((ch == '-' || ch == '+') && end == 0) && !(ch == '.' && digit)) {
      break;
    }
  }
  return digit ? text.substring(0, end) : String();
}

void drawSpeaker(Graphics& g, Rectangle<float> r, const Component& c) { drawGrille(g, r, c); }

float pixelIconWidth(const String& name, float size) {
  const auto* icon = vectorIcon(name);
  return icon != nullptr ? std::round(size * icon->aspect) : 0.0f;
}

float drawPixelIcon(Graphics& g, const String& name, Point<float> topLeft, float size, Colour colour) {
  const auto* icon = vectorIcon(name);
  if (icon == nullptr) {
    return 0.0f;
  }
  const float width = std::round(size * icon->aspect);
  fillSvg(g, icon->d, {topLeft.x, topLeft.y, width, size}, icon->view * icon->aspect, icon->view, colour, icon->stroke,
          icon->evenOdd);
  return width;
}

void SegmentLabel::paint(Graphics& g) {
  const auto text = getText();
  const auto number = leadingNumber(text);
  if (number.isEmpty() || isBeingEdited()) {
    Label::paint(g);
    return;
  }
  const auto unit = text.substring(number.length()).trim();
  const auto area = getBorderSize().subtractedFrom(getLocalBounds()).toFloat();
  const float height = jmin(area.getHeight() * 0.62f, getFont().getHeight() * 0.95f);
  const auto unitFont = getFont().withHeight(getFont().getHeight() * 0.8f);
  const float numberWidth = sevenSegmentWidth(number, height);
  const float unitWidth = unit.isEmpty() ? 0.0f : GlyphArrangement::getStringWidth(unitFont, unit) + 5.0f;
  const float total = numberWidth + unitWidth;
  float x = area.getX();
  if (getJustificationType().testFlags(Justification::horizontallyCentred)) {
    x = area.getCentreX() - total * 0.5f;
  } else if (getJustificationType().testFlags(Justification::right)) {
    x = area.getRight() - total;
  }
  const auto colour = findColour(textColourId).withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f);
  const float y = area.getCentreY() - height * 0.5f;
  x += drawSevenSegment(g, number, {x, y}, height, colour);
  if (unit.isNotEmpty()) {
    g.setColour(colour.withMultipliedAlpha(0.8f));
    g.setFont(unitFont);
    g.drawText(unit, Rectangle<float>(x + 5.0f, area.getY(), unitWidth, area.getHeight()), Justification::centredLeft,
               false);
  }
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
    g.setFont(shellFont(9.0f));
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


//==============================================================================
// カートリッジ（G24）

void drawCartridge(Graphics& g, Rectangle<float> r, const Component& c, float lift, bool hover) {
  ignoreUnused(lift);
  drawBezel(g, r, c, 9.0f);
  const auto lcd = r.reduced(5.0f);
  drawLcd(g, lcd, c, 5.0f);
  drawGlare(g, lcd, 5.0f);
  if (hover) {
    g.setColour(colourOf(c, lightColourId).withAlpha(0.45f));
    g.drawRoundedRectangle(lcd.reduced(0.5f), 5.0f, 1.0f);
  }
}

void drawCartridgeText(Graphics& g, Rectangle<float> r, const Component& c, float lift, const String& tag,
                       const String& name, const String& count) {
  const auto lcd = r.reduced(5.0f).translated(0.0f, lift < 0.0f ? 1.0f : 0.0f).reduced(10.0f, 0.0f);
  const auto light = colourOf(c, lightColourId);
  const auto dim = colourOf(c, lightDimColourId);
  constexpr float SEG = 11.0f, SLASH = 7.0f, GAP = 10.0f;
  // 番号: P08 → 「08」、U03 → 「U」と「03」、USER → 字だけ
  const String digits = tag.retainCharacters("0123456789");
  const String letters = tag.startsWithChar('P') ? String() : tag.removeCharacters("0123456789");
  const String total = count.retainCharacters("0123456789");
  const auto letterFont = dotFont(FONT_DOT);
  const float lettersWidth = letters.isEmpty() ? 0.0f : GlyphArrangement::getStringWidth(letterFont, letters) + 3.0f;
  const float numberWidth = lettersWidth + (digits.isEmpty() ? 0.0f : sevenSegmentWidth(digits, SEG)) +
                            (total.isEmpty() ? 0.0f : SLASH + sevenSegmentWidth(total, SEG));
  const auto nameFont = dotFont(FONT_DOT).withExtraKerningFactor(0.04f);
  const float nameWidth = GlyphArrangement::getStringWidth(nameFont, name);
  const float width = jmin(lcd.getWidth(), numberWidth + (numberWidth > 0.0f ? GAP : 0.0f) + nameWidth);
  float x = lcd.getCentreX() - width / 2.0f;
  const float top = lcd.getCentreY() - SEG / 2.0f;
  if (lettersWidth > 0.0f) {
    g.setColour(dim);
    g.setFont(letterFont);
    g.drawText(letters, Rectangle<float>(x, lcd.getY(), lettersWidth, lcd.getHeight()), Justification::centredLeft, false);
    x += lettersWidth;
  }
  if (digits.isNotEmpty()) {
    x += drawSevenSegment(g, digits, {x, top}, SEG, dim);
  }
  if (total.isNotEmpty()) {
    g.setColour(dim);
    g.drawLine(x + 1.5f, top + SEG, x + SLASH - 1.5f, top, 1.4f);
    x += SLASH;
    x += drawSevenSegment(g, total, {x, top}, SEG, dim);
  }
  if (numberWidth > 0.0f) {
    x += GAP;
  }
  g.setColour(light);
  g.setFont(nameFont);
  g.drawFittedText(name, Rectangle<float>(x, lcd.getY(), lcd.getRight() - x, lcd.getHeight()).toNearestInt(),
                   Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
// ステッカー（G24）

void drawSticker(Graphics& g, Rectangle<float> r, const String& text, Colour paper, Colour ink, float degrees,
                 bool round) {
  Graphics::ScopedSaveState state(g);
  g.addTransform(AffineTransform::rotation(degreesToRadians(degrees), r.getCentreX(), r.getCentreY()));
  const float radius = round ? jmin(r.getWidth(), r.getHeight()) / 2.0f : 3.0f;
  // 影と、紙の厚み
  g.setColour(Colours::black.withAlpha(0.35f));
  g.fillRoundedRectangle(r.translated(0.5f, 2.0f), radius);
  g.setColour(paper.darker(0.35f));
  g.fillRoundedRectangle(r.translated(0.0f, 1.0f), radius);
  g.setColour(paper);
  g.fillRoundedRectangle(r, radius);
  // 角が少しめくれている（右下）
  if (!round) {
    Path curl;
    const auto corner = r.getBottomRight();
    curl.addTriangle(corner.x - 7.0f, corner.y, corner.x, corner.y - 7.0f, corner.x - 7.0f, corner.y - 7.0f);
    g.setColour(paper.darker(0.2f));
    g.fillPath(curl);
  }
  // つや
  g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.4f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f,
                                   r.getCentreY(), false));
  g.fillRoundedRectangle(r, radius);
  g.setColour(ink);
  // 丸いステッカーは文字を内側に収める
  const auto textArea = round ? r.reduced(r.getWidth() * 0.14f) : r.reduced(3.0f, 0.0f);
  g.setFont(shellFont(jmin(10.0f, textArea.getHeight() * 0.62f)).withExtraKerningFactor(0.04f));
  g.drawFittedText(text, textArea.toNearestInt(), Justification::centred, 1, 0.6f);
}

//==============================================================================
// 液晶のつまみ（G24）: 弧に並んだ光るマス（値まで点く）、真ん中に丸い枠と針

void drawLcdKnob(Graphics& g, Rectangle<float> r, float proportion, float startAngle, float endAngle, Colour lit,
                 Colour faint, bool active) {
  const float radius = jmin(r.getWidth(), r.getHeight()) / 2.0f;
  if (radius < 8.0f) {
    return;
  }
  const auto centre = r.getCentre();
  constexpr int SEGMENTS = 21;
  const float outer = radius, inner = radius * 0.74f;
  const float span = (endAngle - startAngle) / (float)SEGMENTS;
  for (int i = 0; i < SEGMENTS; ++i) {
    const float a0 = startAngle + span * ((float)i + 0.14f);
    const float a1 = startAngle + span * ((float)i + 0.86f);
    Path seg;
    seg.addCentredArc(centre.x, centre.y, outer, outer, 0.0f, a0, a1, true);
    seg.addCentredArc(centre.x, centre.y, inner, inner, 0.0f, a1, a0, false);
    seg.closeSubPath();
    const bool on = active && ((float)i + 0.5f) / (float)SEGMENTS <= proportion + 0.0001f;
    g.setColour(on ? lit : faint);
    g.fillPath(seg);
  }
  // 真ん中: 丸い枠と、値を指す針
  const float face = radius * 0.56f;
  g.setColour(faint);
  g.drawEllipse(Rectangle<float>(face * 2.0f, face * 2.0f).withCentre(centre), 2.0f);
  const float angle = startAngle + proportion * (endAngle - startAngle);
  g.setColour(active ? lit : faint);
  g.drawLine(Line<float>(centre.getPointOnCircumference(face * 0.3f, angle), centre.getPointOnCircumference(face - 3.0f, angle)),
             3.0f);
  g.fillEllipse(Rectangle<float>(5.0f, 5.0f).withCentre(centre));
}

}  // namespace sana_gui::console
