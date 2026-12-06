/*
  ==============================================================================

    SignalFlowBar.h
    音の通り道の帯（docs/V3_GUI_REDESIGN_PLAN.md §3・§9 G1）。
    L1・L2 → MIXER → CIRCUIT → CHORUS → ECHO → REVERB → OUT の箱を処理の順に並べ、
    押した箱の画面を下に開く。箱には今の設定の一言を出し、効いていない箱は点線で薄く描く。
    L1・L2 はレイヤーカード（G2）: 左の丸でオン／オフ、小さな波形（パレット A）、音量の帯（ドラッグで変わる）。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>
#include <vector>

#include "../DSP/WavePalette.h"

class PluginProcessor;

namespace sana_gui {

// 通り道の箱。並びは処理の順
enum class Box { Layer1, Layer2, Mixer, Circuit, Chorus, Echo, Reverb, Out, Count };
constexpr int BOX_COUNT = (int)Box::Count;

String boxTitle(Box box);
// AI の相手: 箱 → 変更範囲（PresetFormat::Scope）と表示名
//   L1 → layer 1、L2 → layer 2、MIXER・OUT → layers（ミキサー・ボイシング・マスター）、エフェクトの箱 → effects
int aiScopeOf(Box box);
String aiTargetName(Box box);

// 箱に出す一言と、その箱が音に効いているか
struct BoxStatus {
  String summary;
  bool active = true;

  bool operator==(const BoxStatus& other) const { return summary == other.summary && active == other.active; }
  bool operator!=(const BoxStatus& other) const { return !(*this == other); }
};

BoxStatus boxStatus(PluginProcessor& p, Box box);

class SignalFlowBar : public Component, private Timer {
 public:
  explicit SignalFlowBar(PluginProcessor& p);

  Box selected() const { return _selected; }
  // 選んだ箱を変える。onSelect は呼ばない（呼ぶのは箱を押したときだけ）
  void setSelected(Box box);
  std::function<void(Box)> onSelect;

  Rectangle<int> boxBounds(Box box) const { return _bounds[(size_t)box]; }
  // レイヤーカードの部品（layer = 0 / 1）: オン／オフの丸、波形、音量の帯
  Rectangle<int> powerBounds(int layer) const { return _power[(size_t)layer]; }
  Rectangle<int> waveBounds(int layer) const { return _wave[(size_t)layer]; }
  Rectangle<int> levelBounds(int layer) const { return _level[(size_t)layer]; }
  // 音量の帯の x 位置 → 音量（0〜100 %）
  float levelAt(int layer, int x) const;
  const BoxStatus& status(Box box) const { return _status[(size_t)box]; }
  // パラメータとパッチを読み直す（定期的に呼ばれる。テストからも呼ぶ）
  void refresh();

  void paint(Graphics& g) override;
  void resized() override;
  void mouseDown(const MouseEvent& e) override;
  void mouseDrag(const MouseEvent& e) override;
  void mouseUp(const MouseEvent& e) override;
  void visibilityChanged() override;

 private:
  void timerCallback() override { refresh(); }
  void setLevel(int layer, float percent);
  void paintLayerCard(Graphics& g, int layer);

  PluginProcessor& _processor;
  Box _selected = Box::Layer1;
  std::array<Rectangle<int>, BOX_COUNT> _bounds;
  std::array<BoxStatus, BOX_COUNT> _status;
  std::array<Rectangle<int>, 2> _power, _wave, _level;
  // カードに描く波形（パレット A が変わったときだけ作り直す）
  std::array<Wave::Slot, 2> _slots;
  std::array<std::vector<float>, 2> _wavePoints;
  std::array<float, 2> _levels{};
  int _dragLayer = -1;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SignalFlowBar)
};

}  // namespace sana_gui
