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
};

constexpr int FIRST_COLOUR_ID = backgroundColourId;
constexpr int LAST_COLOUR_ID = flowLineColourId;

// レイヤー（0 / 1）の色 ID
constexpr int layerColourId(int layer) { return layer == 0 ? layer1AccentColourId : layer2AccentColourId; }

#define SANA_THEMES(X)        \
  X(Night, "SANA Night")      \
  X(Purple, "SANA Purple")    \
  X(NES, "NES")               \
  X(GameBoy, "Game Boy")      \
  X(Dark, "Dark")

#define SANA_THEME_ENUM(id, name) id,
enum class ThemeId { SANA_THEMES(SANA_THEME_ENUM) Count };
#undef SANA_THEME_ENUM

constexpr int THEME_COUNT = (int)ThemeId::Count;
// 既定のテーマ（設定が無い・名前が分からないとき）。v2 の紫は Purple
constexpr ThemeId DEFAULT_THEME = ThemeId::Night;

String themeName(ThemeId id);
// 名前からテーマを探す。見つからなければ DEFAULT_THEME
ThemeId themeFromName(const String& name);

// テーマ 1 つぶんの色
struct Theme {
  Colour background, panelOutline, panelTitle, text, grid, accent, scopeLine, scopeAxis;
  Colour pageButton, pageButtonOn, widgetBackground, widgetOutline;
  Colour sliderTrack, sliderThumb, sliderBackground;
  Colour layer1, layer2, ai, ok, flowLine;
};

Theme themeOf(ThemeId id);

// テーマの中から SANA の色 ID の色を取り出す
Colour themeColour(const Theme& theme, int colourId);

// 部品の色を引く。SanaLookAndFeel の外（テストで単独に作った部品など）では既定テーマの色
Colour colourOf(const Component& component, int colourId);

// 埋め込みのドット絵フォント（DotGothic16、SIL OFL 1.1。Resources/fonts）。共有して 1 回だけ読む
struct DotTypeface {
  DotTypeface();
  Typeface::Ptr typeface;
};

// 見出し・数値・キャラクターのせりふの字（本文は今のフォント）
Font dotFont(float height);

class SanaLookAndFeel : public LookAndFeel_V4 {
 public:
  explicit SanaLookAndFeel(ThemeId id = DEFAULT_THEME) { applyTheme(id); }

  // 色 ID をすべて書き換える。部品の再描画は呼び出し側で（sendLookAndFeelChange など）
  void applyTheme(ThemeId id);
  ThemeId currentTheme() const { return _theme; }

 private:
  ThemeId _theme = DEFAULT_THEME;
  // エディタが開いている間フォントを持っておく（描くたびに読み直さない）
  SharedResourcePointer<DotTypeface> _dot;
};

}  // namespace sana_gui
