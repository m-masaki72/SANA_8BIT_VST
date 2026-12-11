/*
  ==============================================================================

    Console.h
    携帯ゲーム機の筐体の部品を描く（G21）。筐体の面・くぼみ・液晶とベゼル・ガラスのつや・ねじ・番号札など。
    色は部品の色 ID（Theme.h の shell / lcd / light…）から引く。質感（ざらつき・ドット・走査線）は小さな模様を敷き詰める。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

namespace sana_gui::console {

// 筐体の面: 色、上からの光、左上のつや、細かいざらつきと印刷のドット
void drawShell(Graphics& g, Rectangle<float> r, const Component& c, float radius);
// 筐体のくぼみ（流れの図の台・下の帯）: 内側に影
void drawTray(Graphics& g, Rectangle<float> r, const Component& c, float radius);
// 液晶のまわりの枠（濃い色のグラデーションと縁の輪）
void drawBezel(Graphics& g, Rectangle<float> r, const Component& c, float radius);
// 液晶の地: 内側の影と、うっすら見える画素の格子
void drawLcd(Graphics& g, Rectangle<float> r, const Component& c, float radius);
// ベゼル＋液晶。液晶の四角を返す
Rectangle<float> drawScreen(Graphics& g, Rectangle<float> r, const Component& c, float pad);
// 液晶のガラス（中身の上に重ねる）: 走査線、斜めの映り込み、角のかっこ
void drawGlass(Graphics& g, Rectangle<float> lcd, const Component& c);
// 斜めの映り込みだけ
void drawGlare(Graphics& g, Rectangle<float> lcd, float radius);
// E4 の大きな画面の枠: 右下だけ大きく丸いベゼル、外に光る緑の輪とにじみ（glow = false なら輪は暗い）。
// r はベゼルの本体（輪は外に 5px はみ出す）。nubY >= 0 なら左にその高さで緑の突起
void drawGlowBezel(Graphics& g, Rectangle<float> r, const Component& c, float nubY, bool glow = true);
// スピーカーの格子（10px おきの穴。右下だけ大きく丸い）
void drawGrille(Graphics& g, Rectangle<float> r, const Component& c);
// 9x9 のきらめき（筐体の飾り）
void drawSparkle(Graphics& g, Point<float> topLeft, Colour colour);
// 十字キー（左右の腕に < > のボタンを重ねる）
void drawDpad(Graphics& g, Rectangle<float> r, const Component& c);
// SVG のパス（M h v H V L z）を view の座標から box に合わせて塗る。stroke > 0 なら線
void fillSvg(Graphics& g, const char* d, Rectangle<float> box, float viewWidth, float viewHeight, Colour colour,
             float stroke = 0.0f, bool evenOdd = false);

void drawScrew(Graphics& g, Point<float> centre, float radius, const Component& c);
// 筐体の細い溝（横）
void drawGroove(Graphics& g, float y, float x1, float x2, const Component& c);
// クリーム色の小さな番号札（「1」「2」…。E4 の 14x14）
void drawNumberTag(Graphics& g, Rectangle<float> r, const String& text, const Component& c);
// ランプ。点いていれば光がにじむ
void drawLed(Graphics& g, Point<float> centre, float radius, Colour colour, bool lit);
// 筐体に印刷した字
void drawSilk(Graphics& g, const String& text, Rectangle<float> area, Justification j, const Component& c,
              float size = 11.0f);
// 角のかっこ（四隅の L 字）
void drawCornerBrackets(Graphics& g, Rectangle<float> r, Colour colour, float length, float thickness);
// ▸ の印。left は三角の左の辺の中心
void drawPlayMark(Graphics& g, Point<float> left, float height, Colour colour);

// 7 セグメントの数字（0-9・-・+ と小数点。それ以外の字は空き）。消えている画は薄く残る（液晶の焼け）。
// 描いた幅を返す。height は数字の高さ
float drawSevenSegment(Graphics& g, const String& digits, Point<float> topLeft, float height, Colour colour);
float sevenSegmentWidth(const String& digits, float height);
// 「24」「-20.0 dB」「60 歩/秒」の頭の数字の部分（無ければ空）
String leadingNumber(const String& text);
// スピーカーの穴（ずらした丸い穴を並べる）
void drawSpeaker(Graphics& g, Rectangle<float> r, const Component& c);
// E4 のアイコン（タブ: "wave" / "layers" / "effects" / "settings"、流れの箱: "mixer" / "circuit" / "chorus" /
// "echo" / "reverb" / "out"）を size 四方に描く。描いた幅を返す（知らない名前は 0）
float drawPixelIcon(Graphics& g, const String& name, Point<float> topLeft, float size, Colour colour);
float pixelIconWidth(const String& name, float size);

// 音色名の液晶（G27、E4）: ベゼルと液晶。lift は押したとき負（字が 1px 沈む）
void drawCartridge(Graphics& g, Rectangle<float> r, const Component& c, float lift, bool hover);
// 液晶の字: 番号（P08 → 7 セグメントの「08/20」、U03 → 「U03/5」）と名前を真ん中に
void drawCartridgeText(Graphics& g, Rectangle<float> r, const Component& c, float lift, const String& tag,
                       const String& name, const String& count);
// ステッカー（傾けて貼った紙。round なら丸）
void drawSticker(Graphics& g, Rectangle<float> r, const String& text, Colour paper, Colour ink, float degrees,
                 bool round = false);
// 液晶のつまみ: 弧に並んだマスが値まで点き、真ん中に針
void drawLcdKnob(Graphics& g, Rectangle<float> r, float proportion, float startAngle, float endAngle, Colour lit,
                 Colour faint, bool active);

// 数字を 7 セグメントで出すラベル（数字の後ろの単位は小さな字で）。数字で始まらない字は普通のラベルと同じ
class SegmentLabel : public Label {
 public:
  void paint(Graphics& g) override;
};

// 本物らしい鍵盤: 上に細いフェルト、象牙色の白鍵と手前の厚み、つやのある黒鍵と前の斜面、黒鍵の落とす影。
// 押すとキーが沈み（厚みが隠れ、フェルトの下に影が入る）、押した色がうっすら乗る。端の送りボタンはキーの形
class Keyboard : public MidiKeyboardComponent {
 public:
  static constexpr float FELT = 4.0f;  // 上のフェルトの高さ
  static constexpr float WHITE_LIP = 6.0f;  // 白鍵の手前の厚み（押すと 2）
  static constexpr float BLACK_SLOPE = 8.0f;  // 黒鍵の前の斜面（押すと 3）

  explicit Keyboard(MidiKeyboardState& state);

 protected:
  void drawWhiteNote(int midiNoteNumber, Graphics& g, Rectangle<float> area, bool isDown, bool isOver,
                     Colour lineColour, Colour textColour) override;
  void drawBlackNote(int midiNoteNumber, Graphics& g, Rectangle<float> area, bool isDown, bool isOver,
                     Colour noteFillColour) override;
  void drawUpDownButton(Graphics& g, int w, int h, bool isMouseOver, bool isButtonPressed,
                        bool movesOctavesUp) override;

 private:
  void drawFelt(Graphics& g, Rectangle<float> area);
};

// 液晶の上に重ねるガラス（押しても下の部品に届く）
class ScreenGlass : public Component {
 public:
  ScreenGlass() {
    setInterceptsMouseClicks(false, false);
    setPaintingIsUnclipped(false);
  }
  void paint(Graphics& g) override { drawGlass(g, getLocalBounds().toFloat(), *this); }
};

}  // namespace sana_gui::console
