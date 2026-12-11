/*
  ==============================================================================

    Theme.h
    画面の配色。色は LookAndFeel の色 ID に集約し、部品は findColour で引く（ハードコードしない）。
    テーマはエディタの設定（音色やホストの状態には入れない）。設計は docs/V3_AI_PRESET_PLAN.md §3.1。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

namespace sana_gui {

// SANA 独自の色 ID（JUCE の部品の色 ID と重ならない値）
enum ColourIds {
  backgroundColourId = 0x5A4E0001,  // エディタ・パネルの背景
  panelOutlineColourId,             // パネルの枠
  panelTitleColourId,               // パネルの見出し
  gridColourId,                     // ステップ入力の目盛り
  accentColourId,                   // ステップ入力の棒
  scopeLineColourId,                // スコープの波形
  scopeAxisColourId,                // スコープの中心線
  pageButtonColourId,               // ページ切り替えボタン
  pageButtonOnColourId,             // 選ばれているページ
  versionTextColourId,              // 右上の版表示
  layer1AccentColourId,             // レイヤー 1 のカード・線
  layer2AccentColourId,             // レイヤー 2 のカード・線（1 と明るさも違える）
  aiAccentColourId,                 // AI の提案（差分の線）
  okAccentColourId,                 // 決定・メーター
  flowLineColourId,                 // 信号の流れの線・矢印
  focusColourId,                    // 選んでいる箱の枠（AI の黄色とは分ける）
  // ---- 携帯ゲーム機の筐体（G21）。Console.h の描画が使う
  shellColourId,        // 筐体の面
  trayColourId,         // 筐体のくぼみ（流れの図の台・下の帯）
  edgeColourId,         // 筐体の縁・ベゼルの輪
  silkColourId,         // 筐体に印刷した字
  keyTopColourId,       // キーの面（上）
  keyBottomColourId,    // キーの面（下）
  keySideColourId,      // キーの側面（押すと隠れる）
  keyTextColourId,      // キーの字
  keyOnColourId,        // 押し込まれた（選ばれた）キー
  keyOnTextColourId,    // 押し込まれたキーの字
  keyOffColourId,       // 効かないキー
  keyOffTextColourId,   // 効かないキーの字
  primaryColourId,      // いちばん押してほしいキー（送る・保存）
  primarySideColourId,  // その側面
  markColourId,         // 番号札・ホバーの輪
  bezelColourId,        // 液晶のまわりの黒い枠
  lcdColourId,          // 液晶の地
  lightColourId,        // 液晶の点いた色
  lightDimColourId,     // 液晶の薄い字
  lightFaintColourId,   // 液晶の枠・目盛り
  lightTextColourId,    // 液晶の明るい字
  cartridgeColourId,    // カートリッジ（音色の名前）の樹脂
  paperColourId,        // カートリッジのラベル・ステッカーの紙
  inkColourId,          // 紙に刷った字
  traceColourId,        // 筐体の中に見える配線（スケルトン。透明なら描かない）
};

constexpr int FIRST_COLOUR_ID = backgroundColourId;
constexpr int LAST_COLOUR_ID = traceColourId;

// レイヤー（0 / 1）の色 ID
constexpr int layerColourId(int layer) { return layer == 0 ? layer1AccentColourId : layer2AccentColourId; }

#define SANA_THEMES(X)        \
  X(Handheld, "SANA Handheld") \
  X(Charcoal, "SANA Charcoal") \
  X(Ivory, "SANA Ivory")       \
  X(Skeleton, "SANA Skeleton") \
  X(Forest, "SANA Forest")     \
  X(Night, "SANA Night")      \
  X(Purple, "SANA Purple")    \
  X(NES, "NES")               \
  X(GameBoy, "Game Boy")      \
  X(Dark, "Dark")

#define SANA_THEME_ENUM(id, name) id,
enum class ThemeId { SANA_THEMES(SANA_THEME_ENUM) Count };
#undef SANA_THEME_ENUM

constexpr int THEME_COUNT = (int)ThemeId::Count;
// 既定のテーマ（設定が無い・名前が分からないとき）。紫の携帯ゲーム機。v2 の紫は Purple
constexpr ThemeId DEFAULT_THEME = ThemeId::Handheld;

String themeName(ThemeId id);
// 名前からテーマを探す。見つからなければ DEFAULT_THEME
ThemeId themeFromName(const String& name);

// 設定で選べるテーマ（携帯ゲーム機の色違い）。昔のテーマは選べない
constexpr ThemeId CONSOLE_THEMES[] = {ThemeId::Handheld, ThemeId::Charcoal, ThemeId::Ivory, ThemeId::Skeleton,
                                      ThemeId::Forest};
bool isConsoleTheme(ThemeId id);

// テーマ 1 つぶんの色
struct Theme {
  Colour background, panelOutline, panelTitle, text, grid, accent, scopeLine, scopeAxis;
  Colour pageButton, pageButtonOn, widgetBackground, widgetOutline;
  Colour sliderTrack, sliderThumb, sliderBackground;
  Colour layer1, layer2, ai, ok, flowLine, focus;
  // 筐体・キー・液晶
  Colour shell, tray, edge, silk;
  Colour keyTop, keyBottom, keySide, keyText, keyOn, keyOnText, keyOff, keyOffText, primary, primarySide, mark;
  Colour bezel, lcd, light, lightDim, lightFaint, lightText;
  // カートリッジとステッカー（G24）
  Colour cartridge = Colour(0xff8e877b), paper = Colour(0xfff0eadf), ink = Colour(0xff1c1b19);
  Colour trace = Colours::transparentBlack;
};

Theme themeOf(ThemeId id);

// 色を塗る面。Shell は筐体（キーの見た目）、Screen は液晶の中（緑の光る字）
enum class Surface { Shell, Screen };
// 液晶の中の部品が使う色に置き換える（背景は液晶の地、字は光る緑…）
Theme onScreen(const Theme& theme);

// テーマの中から SANA の色 ID の色を取り出す
Colour themeColour(const Theme& theme, int colourId);

// 部品の色を引く。SanaLookAndFeel の外（テストで単独に作った部品など）では既定テーマの色
Colour colourOf(const Component& component, int colourId);

// 埋め込みのドット絵フォント（DotGothic16、SIL OFL 1.1。Resources/fonts）。共有して 1 回だけ読む
struct DotTypeface {
  DotTypeface();
  Typeface::Ptr typeface;
};

// 筐体と本文の字（M PLUS 1p の Medium と Bold、SIL OFL 1.1。Resources/fonts）
struct ShellTypeface {
  ShellTypeface();
  Typeface::Ptr medium;
  Typeface::Ptr bold;
};

// 見出し・数値の字（本文は今のフォント）。ドット絵の字は FONT_DOT の大きさだけで使う（小さいとにじむ）
Font dotFont(float height);
// 小さい字（案内・要約・せりふ）。ドット絵ではない普通の字（M PLUS 1p Medium）
Font smallFont(float height);
// 筐体の字（キーの字・シルク印刷・見出し）。bold = M PLUS 1p Bold
Font shellFont(float height, bool bold = true);

// 余白と大きさの決まり（960x540 の基準座標）。配置の数値はここから取る
constexpr int SP_XS = 2;
constexpr int SP_S = 4;
constexpr int SP_M = 8;
constexpr int SP_L = 12;
constexpr int ROW_H = 24;      // パネルの 1 行（上から詰めて並べる）
constexpr int CONTROL_H = 28;  // ボタン・ステッパー・タイルの高さ
constexpr int KNOB_H = 104;    // つまみ 1 つ（名前・つまみ・値）の高さ
constexpr int KNOB_COLUMNS = 3;  // つまみを横に並べる数
constexpr float FONT_PAGE = 20.0f;   // ページの見出し
constexpr float FONT_PANEL = 18.0f;  // パネルの見出し
constexpr float FONT_DOT = 16.0f;    // ボタン・数値・箱の名前
constexpr float FONT_SMALL = 12.0f;  // 案内・要約
// 効いていない部品の薄さ（どこでもこれ）
constexpr float DISABLED_ALPHA = 0.6f;

// ボタンの字の左に出すドット絵（console::drawPixelIcon の名前）を入れる properties のキー
inline const Identifier PIXEL_ICON_PROPERTY{"pixelIcon"};
// 型のタイル: 字の代わりに描く形（0〜1 の値の配列、1 が上）。TILE_LINE_PROPERTY が true なら折れ線、無ければ段の線
inline const Identifier TILE_SHAPE_PROPERTY{"tileShape"};
inline const Identifier TILE_LINE_PROPERTY{"tileLine"};
// カートリッジのラベルの左の番号（P01・U03）と右の数（/20）を入れる properties のキー
inline const Identifier CARTRIDGE_TAG_PROPERTY{"cartridgeTag"};
inline const Identifier CARTRIDGE_COUNT_PROPERTY{"cartridgeCount"};
// 丸い札のキー（E4 の [この画面][音全体]）。選ばれていると字の左に LED
inline const Identifier PILL_PROPERTY{"pill"};
// 液晶の中の切り替えで、選ばれていないときは字だけ（E4 の行のタブ・くり返す）
inline const Identifier FLAT_PROPERTY{"flat"};
// 筐体の型キー（E4 のエフェクトの型）: 字の左に LED、下に小さな字（SUBLABEL）
inline const Identifier TYPE_KEY_PROPERTY{"typeKey"};
inline const Identifier SUBLABEL_PROPERTY{"sublabel"};
// パネルを筐体のくぼみに描く（E4 の「回路のつまみ」）。値は見出しの後ろに付ける字
inline const Identifier TRAY_PROPERTY{"tray"};

// ボタンの役割（描き分け）。Action は立体、選ぶものは平らにして選ばれた形で見分ける
enum class ButtonRole {
  Action,  // 押すと何かが起きる（Save・Send・Undo など）。既定
  Tab,     // 画面のタブ。選ばれたものは塗りつぶして文字を反転
  Toggle,  // 画面の中の切り替え（レイヤー・行・くり返す など）。選ばれたものは色の枠と下線
  Tile,    // 型のタイル。枠だけ（選ばれた枠は TileStrip が描く）
  Primary, // いちばん押してほしいキー（送る・保存）。橙のキー
  Display,    // 押せる小さな液晶
  Cartridge,  // 音色の名前の液晶（G24 はカートリッジ、G27 から E4 の液晶）
  Dpad,       // 十字キーの腕（PresetBar が十字を描き、ボタンは押した影と三角だけ。字 "<" / ">" で向き）
};
void setButtonRole(Component& button, ButtonRole role);
ButtonRole buttonRole(const Component& button);

// 角を 1 ドット欠いた枠（thickness はドットの数）
void drawPixelFrame(Graphics& g, Rectangle<float> r, Colour colour, int thickness = 1);
// 選んでいるもの（箱・カード）: 太い枠と右上の角の三角
void drawSelection(Graphics& g, Rectangle<float> r, Colour colour);

class SanaLookAndFeel : public LookAndFeel_V4 {
 public:
  explicit SanaLookAndFeel(ThemeId id = DEFAULT_THEME, Surface surface = Surface::Shell) : _surface(surface) {
    applyTheme(id);
  }

  // 色 ID をすべて書き換える。部品の再描画は呼び出し側で（sendLookAndFeelChange など）
  void applyTheme(ThemeId id);
  ThemeId currentTheme() const { return _theme; }
  Surface surface() const { return _surface; }

  // ドット絵の部品。押すボタンだけ立体（上と左が明るく、下と右が暗い）、選ぶものは平ら（ButtonRole）
  void drawButtonBackground(Graphics&, Button&, const Colour& backgroundColour, bool shouldDrawButtonAsHighlighted,
                            bool shouldDrawButtonAsDown) override;
  void drawButtonText(Graphics&, TextButton&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
  void drawTickBox(Graphics&, Component&, float x, float y, float w, float h, bool ticked, bool isEnabled,
                   bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
  void drawLinearSlider(Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                        float maxSliderPos, Slider::SliderStyle, Slider&) override;
  void drawRotarySlider(Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                        float rotaryStartAngle, float rotaryEndAngle, Slider&) override;
  Label* createSliderTextBox(Slider&) override;
  void drawLabel(Graphics&, Label&) override;
  void drawComboBox(Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY, int buttonW,
                    int buttonH, ComboBox&) override;
  void fillTextEditorBackground(Graphics&, int width, int height, TextEditor&) override;
  void drawTextEditorOutline(Graphics&, int width, int height, TextEditor&) override;
  void drawPopupMenuItem(Graphics&, const Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                         bool isTicked, bool hasSubMenu, const String& text, const String& shortcutKeyText,
                         const Drawable* icon, const Colour* textColour) override;
  void drawTooltip(Graphics&, const String& text, int width, int height) override;

  // ドット 1 つの大きさ（960x540 の基準座標。拡大するとドットも大きくなる）
  static constexpr float PIXEL = 2.0f;
  // 横のスライダーのマス 1 つの幅
  static constexpr float CELL_WIDTH = 4.0f;

 private:
  void drawKeycap(Graphics&, Button&, const Colour& face, bool hover, bool down);
  void drawScreenButton(Graphics&, Button&, const Colour& face, bool hover, bool down);
  void drawDisplay(Graphics&, Button&, bool hover, bool down);

  ThemeId _theme = DEFAULT_THEME;
  Surface _surface = Surface::Shell;
  // エディタが開いている間フォントを持っておく（描くたびに読み直さない）
  SharedResourcePointer<DotTypeface> _dot;
  SharedResourcePointer<ShellTypeface> _shell;
};

}  // namespace sana_gui
