/*
  ==============================================================================

    FlowMap.h
    左の「いまの音の流れ」（G12）。L1・L2 → 重ねる → 回路 → コーラス → エコー → リバーブ → 出口 を縦に並べ、
    今の画面が触っている箱を明るく、いま触っている箱を枠で囲む。箱には今の設定の一言を出し、効いていない箱は薄く描く。
    押すとその箱の画面へ移る（onSelect）。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>

class PluginProcessor;

namespace sana_gui {

// 音の通り道の箱。並びは処理の順
enum class Box { Layer1, Layer2, Mixer, Circuit, Chorus, Echo, Reverb, Out, Count };
constexpr int BOX_COUNT = (int)Box::Count;

// 画面: 上のタブ 3 つと、⚙ / チャットから開く「詳しい設定」
enum class Screen { Wave, Layer, Effects, Settings, Count };
constexpr int TAB_COUNT = 4;  // 詳しい設定もタブ

// 日本語の OS なら ja、それ以外は en（テストでは forceJapanese で固定する）
bool japanese();
void forceJapanese(int japanese);  // 1 = 日本語、0 = 英語、-1 = OS に合わせる
inline String L(const char* ja, const char* en) { return japanese() ? String::fromUTF8(ja) : String(en); }

String boxTitle(Box box);
String screenTitle(Screen screen);
// 箱を開く画面（L1・L2 は波形の画面。レイヤーの画面でも明るく出す）
Screen screenOf(Box box);
// 箱が画面に関わっているか（流れの図で明るく出す）
bool boxOnScreen(Box box, Screen screen);

// AI の相手: 画面 → 変更範囲（PresetFormat::Scope のビット）と表示名
//   波形 → 開いているレイヤー、レイヤー → 両レイヤーとミキサー、エフェクト → effects、詳しい設定 → layers
int aiScopeOf(Screen screen, int layer);
String aiTargetName(Screen screen, int layer);

// 箱に出す一言と、その箱が音に効いているか
struct BoxStatus {
  String summary;
  bool active = true;

  bool operator==(const BoxStatus& other) const { return summary == other.summary && active == other.active; }
  bool operator!=(const BoxStatus& other) const { return !(*this == other); }
};

BoxStatus boxStatus(PluginProcessor& p, Box box);

class FlowMap : public Component, private Timer {
 public:
  explicit FlowMap(PluginProcessor& p);

  // 今の画面（明るくする箱が変わる）と、いま触っている箱（枠）
  void setScreen(Screen screen);
  void setFocus(Box box);
  Screen screen() const { return _screen; }
  Box focus() const { return _focus; }
  // 箱を押したとき
  std::function<void(Box)> onSelect;
  // いま触っている箱が変わったとき（画面の枠の突起を動かす）
  std::function<void()> onFocusChanged;
  // いま触っている箱から画面へ伸びる線の高さ（この部品の座標。どれも選んでいなければ -1）
  int connectorY() const;

  Rectangle<int> boxBounds(Box box) const { return _bounds[(size_t)box]; }
  const BoxStatus& status(Box box) const { return _status[(size_t)box]; }
  // パラメータとパッチを読み直す（見えている間は 5 Hz。テストからも呼ぶ）
  void refresh();

  void paint(Graphics& g) override;
  void resized() override;
  void mouseDown(const MouseEvent& e) override;
  void visibilityChanged() override;

 private:
  void timerCallback() override { refresh(); }

  PluginProcessor& _processor;
  Screen _screen = Screen::Wave;
  Box _focus = Box::Layer1;
  std::array<Rectangle<int>, BOX_COUNT> _bounds;
  std::array<BoxStatus, BOX_COUNT> _status;
  Rectangle<int> _caption, _mixRow, _meter, _logo;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FlowMap)
};

}  // namespace sana_gui
