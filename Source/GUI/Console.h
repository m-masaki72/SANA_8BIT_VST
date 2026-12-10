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

void drawScrew(Graphics& g, Point<float> centre, float radius, const Component& c);
// 筐体の細い溝（横）
void drawGroove(Graphics& g, float y, float x1, float x2, const Component& c);
// クリーム色の小さな番号札（「1」「2」…）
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
// ドット絵のアイコン（"wave" / "layers" / "effects" / "settings"）。左上から 1 ドット px で描く。描いた幅を返す
float drawPixelIcon(Graphics& g, const String& name, Point<float> topLeft, float px, Colour colour);
float pixelIconWidth(const String& name, float px);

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
