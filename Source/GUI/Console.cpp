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
  // 上から光が当たり、下ほど少し沈む
  g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), 0.0f, r.getY(), shell.darker(0.8f).withAlpha(0.28f), 0.0f,
                                   r.getBottom(), false));
  g.fillRoundedRectangle(r, radius);
  // 左上のつや
  g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), r.getX() + r.getWidth() * 0.18f, r.getY(),
                                   Colours::transparentWhite, r.getX() + r.getWidth() * 0.18f,
                                   r.getY() + r.getHeight() * 0.6f, true));
  g.fillRoundedRectangle(r, radius);
  fillTiled(g, textures().grain, r, radius);
  drawTraces(g, r, c, radius);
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

// ドット絵（'#' が点）
const std::vector<const char*>& pixelIconRows(const String& name) {
  static const std::vector<const char*> wave{"........", "###.###.", "#.#.#.#.", "#.#.#.#.",
                                             "#.#.#.#.", "#.###.##", "........"};
  static const std::vector<const char*> layers{"######..", "#....#..", "#.######", "#.#....#",
                                               "###....#", "..#....#", "..######"};
  static const std::vector<const char*> effects{"...#...", "#..#..#", ".#.#.#.", "..###..",
                                                ".#.#.#.", "#..#..#", "...#..."};
  static const std::vector<const char*> settings{"..##....", "########", "..##....", "........",
                                                 ".....##.", "########", ".....##."};
  static const std::vector<const char*> none;
  if (name == "wave") return wave;
  if (name == "layers") return layers;
  if (name == "effects") return effects;
  if (name == "settings") return settings;
  return none;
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

void drawSpeaker(Graphics& g, Rectangle<float> r, const Component& c) {
  constexpr float HOLE = 1.8f, STEP_X = 6.0f, STEP_Y = 5.2f;
  const auto dark = colourOf(c, trayColourId).darker(1.2f);
  int row = 0;
  for (float y = r.getY() + HOLE; y <= r.getBottom() - HOLE; y += STEP_Y, ++row) {
    const float offset = (row % 2 == 0) ? 0.0f : STEP_X * 0.5f;
    for (float x = r.getX() + HOLE + offset; x <= r.getRight() - HOLE; x += STEP_X) {
      // 穴の下の縁に光、中は暗い
      g.setColour(Colours::white.withAlpha(0.16f));
      g.fillEllipse(x - HOLE, y - HOLE + 0.8f, HOLE * 2.0f, HOLE * 2.0f);
      g.setColour(dark);
      g.fillEllipse(x - HOLE, y - HOLE, HOLE * 2.0f, HOLE * 2.0f);
    }
  }
}

float pixelIconWidth(const String& name, float px) {
  const auto& rows = pixelIconRows(name);
  return rows.empty() ? 0.0f : (float)std::strlen(rows.front()) * px;
}

float drawPixelIcon(Graphics& g, const String& name, Point<float> topLeft, float px, Colour colour) {
  const auto& rows = pixelIconRows(name);
  g.setColour(colour);
  for (size_t y = 0; y < rows.size(); ++y) {
    for (size_t x = 0; rows[y][x] != '\0'; ++x) {
      if (rows[y][x] == '#') {
        g.fillRect(topLeft.x + (float)x * px, topLeft.y + (float)y * px, px, px);
      }
    }
  }
  return pixelIconWidth(name, px);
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


//==============================================================================
// カートリッジ（G24）

namespace {
Rectangle<float> cartridgeBody(Rectangle<float> slot, float lift) {
  return slot.reduced(CARTRIDGE_INSET, 0.0f).withTrimmedTop(3.0f - lift).withTrimmedBottom(SLOT_LIP - 1.0f);
}

Rectangle<float> cartridgeLabel(Rectangle<float> slot, float lift) {
  const auto body = cartridgeBody(slot, lift);
  return body.reduced(CARTRIDGE_GRIP, 0.0f).withTrimmedTop(3.0f).withTrimmedBottom(2.0f);
}

}  // namespace

void drawCartridge(Graphics& g, Rectangle<float> r, const Component& c, float lift, bool hover) {
  // 差し込み口: 筐体の暗い溝
  g.setColour(colourOf(c, bezelColourId));
  g.fillRoundedRectangle(r, 4.0f);
  innerShadow(g, r, 4.0f, 6.0f, 0.5f);

  // 本体: 樹脂の色、上の角は丸く、下は差し込み口に入っている
  const auto plastic = colourOf(c, cartridgeColourId);
  const auto body = cartridgeBody(r, lift);
  g.setColour(Colours::black.withAlpha(0.35f));
  g.fillRoundedRectangle(body.translated(0.0f, 1.5f), 4.0f);
  g.setGradientFill(ColourGradient(plastic.brighter(0.18f), 0.0f, body.getY(), plastic.darker(0.12f), 0.0f,
                                   body.getBottom(), false));
  g.fillRoundedRectangle(body, 4.0f);
  fillTiled(g, textures().grain, body, 4.0f);
  g.setColour(Colours::white.withAlpha(0.3f));
  g.fillRect(body.getX() + 4.0f, body.getY(), body.getWidth() - 8.0f, 1.0f);

  // 両端の滑り止めの溝
  for (const bool left : {true, false}) {
    const float x0 = left ? body.getX() + 3.0f : body.getRight() - CARTRIDGE_GRIP + 3.0f;
    for (int i = 0; i < 3; ++i) {
      const float x = x0 + (float)i * 3.0f;
      g.setColour(plastic.darker(0.45f));
      g.fillRect(x, body.getY() + 4.0f, 1.0f, body.getHeight() - 7.0f);
      g.setColour(plastic.brighter(0.35f));
      g.fillRect(x + 1.0f, body.getY() + 4.0f, 1.0f, body.getHeight() - 7.0f);
    }
  }

  // ラベル: 紙、左に 2 色の縞
  const auto label = cartridgeLabel(r, lift);
  g.setColour(plastic.darker(0.4f));
  g.fillRoundedRectangle(label.expanded(1.0f), 3.0f);
  g.setColour(colourOf(c, paperColourId));
  g.fillRoundedRectangle(label, 2.5f);
  {
    Graphics::ScopedSaveState state(g);
    Path clip;
    clip.addRoundedRectangle(label, 2.5f);
    g.reduceClipRegion(clip);
    const auto stripe = label.withWidth(CARTRIDGE_STRIPE);
    const auto a = colourOf(c, primaryColourId);
    const auto b = colourOf(c, layer2AccentColourId);
    for (float y = stripe.getY(); y < stripe.getBottom(); y += 6.0f) {
      g.setColour(a);
      g.fillRect(stripe.getX(), y, stripe.getWidth(), 3.0f);
      g.setColour(b);
      g.fillRect(stripe.getX(), y + 3.0f, stripe.getWidth(), 3.0f);
    }
    // 紙のつや
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.35f), 0.0f, label.getY(), Colours::transparentWhite,
                                     0.0f, label.getCentreY(), false));
    g.fillRect(label);
  }
  if (hover) {
    g.setColour(colourOf(c, primaryColourId).withAlpha(0.8f));
    g.drawRoundedRectangle(label.expanded(1.5f), 3.5f, 1.0f);
  }

  // 差し込み口の手前の縁（本体の下を隠す）
  const auto lip = r.withTrimmedTop(r.getHeight() - SLOT_LIP);
  g.setColour(colourOf(c, bezelColourId));
  g.fillRect(lip);
  g.setColour(Colours::white.withAlpha(0.18f));
  g.fillRect(lip.getX() + 4.0f, lip.getY(), lip.getWidth() - 8.0f, 1.0f);
}

void drawCartridgeText(Graphics& g, Rectangle<float> r, const Component& c, float lift, const String& tag,
                       const String& name, const String& count) {
  auto label = cartridgeLabel(r, lift).withTrimmedLeft(CARTRIDGE_STRIPE + 6.0f).withTrimmedRight(8.0f);
  const auto ink = colourOf(c, inkColourId);
  const Font small(FontOptions(Font::getDefaultMonospacedFontName(), jmin(11.0f, label.getHeight() * 0.6f), Font::bold));
  g.setFont(small);
  g.setColour(ink.withAlpha(0.6f));
  const float tagWidth = tag.isEmpty() ? 0.0f : GlyphArrangement::getStringWidth(small, tag) + 4.0f;
  const float countWidth = count.isEmpty() ? 0.0f : GlyphArrangement::getStringWidth(small, count) + 4.0f;
  if (tagWidth > 0.0f) {
    g.drawText(tag, label.removeFromLeft(tagWidth), Justification::centredLeft, false);
  }
  if (countWidth > 0.0f) {
    g.drawText(count, label.removeFromRight(countWidth), Justification::centredRight, false);
  }
  // 名前は真ん中（両端の札と同じ幅を空けて、真ん中に揃える）
  const float side = jmax(tagWidth, countWidth);
  auto middle = label.withTrimmedLeft(side - tagWidth).withTrimmedRight(side - countWidth);
  g.setColour(ink);
  g.setFont(Font(FontOptions(jmin(15.0f, label.getHeight() * 0.78f), Font::bold)));
  g.drawFittedText(name, middle.toNearestInt(), Justification::centred, 1, 0.8f);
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
  g.setFont(Font(FontOptions(jmin(10.0f, textArea.getHeight() * 0.62f), Font::bold)).withExtraKerningFactor(0.04f));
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
