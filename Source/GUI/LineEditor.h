/*
  ==============================================================================
    LineEditor.h
    線エディタ（GUI 計画 §5.3 案 4・G5）: SEQUENCE で選んだ 1 行を大きく開き、点（キーフレーム）で描く。
    - 点をドラッグで動かす・空いた所をダブルクリックで足す・点をダブルクリックで消す
    - 右クリック: 点の後ろの埋め方（Linear / Curve / Step）・点を消す。上の帯では Loop / Release の置き場所
    - Steps: 全部のステップを点にする（モードは分けず、点が増えるだけ）
    - 上の帯: Attack / Sustain (Loop) / Release。境目をドラッグするとループ・リリース点が動く
    - 下の 1 文: 動きの要約（Attack 50 ms · Sustain 70 % · Release 0.3 s）
    点は GUI だけのもの。変えるたびにステップ行に描き直して onChange で渡す（1 回のドラッグ = Undo 1 回）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <functional>
#include <map>
#include <utility>
#include <vector>

#include "../DSP/StepCurve.h"
#include "../DSP/StepTable.h"

namespace sana_gui {

class LineEditor : public Component {
 public:
  using RowKind = StepTable::RowKind;
  using Row = StepTable::Row;
  using Key = StepCurve::Key;
  using Segment = StepCurve::Segment;

  static constexpr int HEADER_HEIGHT = 24;
  static constexpr int BAND_HEIGHT = 16;
  static constexpr int SUMMARY_HEIGHT = 18;
  static constexpr int NEW_ROW_LENGTH = 16;

  LineEditor();

  // 行を出す。前に描いた点で同じ行になるなら、その点を使い続ける（▦ Steps にした行もそのまま）
  void setRow(int layer, RowKind kind, const Row& row);
  int layer() const { return _layer; }
  RowKind kind() const { return _kind; }
  const Row& row() const { return _row; }
  const std::vector<Key>& keys() const { return _keys; }

  // 行が変わったとき（newGesture = Undo の新しい 1 操作の始まり）
  std::function<void(const Row&, bool newGesture)> onChange;
  // ▾（行のメニュー: 長さ・速さ・テンプレートなど）と Table（細かい表）
  std::function<void(Component& target)> onMenu;
  std::function<void()> onShowTable;

  // 操作（マウスからもテストからも）
  void moveKey(int index, int step, int value, bool newGesture);
  void addKey(int step, int value);
  void removeKey(int index);
  void setSegment(int index, Segment segment);
  void setAllSteps();
  void setLoop(int start, int end);
  void setRelease(int index);
  void clearLoop();
  void clearRelease();

  // 位置
  Rectangle<float> plotBounds() const;
  Rectangle<int> bandBounds() const { return _band; }
  Point<float> keyPosition(int index) const;
  int stepAt(float x) const;
  int valueAt(float y) const;
  int keyAt(Point<float> position) const;  // 無ければ -1
  String summary() const;
  TextButton& stepsButton() { return _steps; }
  TextButton& tableButton() { return _table; }

  void paint(Graphics& g) override;
  void resized() override;
  void mouseDown(const MouseEvent& e) override;
  void mouseDrag(const MouseEvent& e) override;
  void mouseUp(const MouseEvent& e) override;
  void mouseDoubleClick(const MouseEvent& e) override;

 private:
  enum class Marker { None, LoopStart, LoopEnd, Release };

  void commitKeys(bool newGesture);
  void commitRow(bool newGesture);
  float stepX(float step) const;
  float valueY(float value) const;
  Marker markerAt(float x) const;
  void showKeyMenu(int index);
  void showBandMenu(int step);

  int _layer = 0;
  RowKind _kind = RowKind::Volume;
  Row _row;
  std::vector<Key> _keys;
  std::map<std::pair<int, int>, std::vector<Key>> _remembered;  // (レイヤー, 行) ごとに最後の点

  int _dragKey = -1;
  Marker _dragMarker = Marker::None;
  bool _dragStarted = false;

  Rectangle<int> _header, _band, _plot, _summary;
  TextButton _steps{"Steps"};
  TextButton _menu{"Row"};
  TextButton _table{"Table"};

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LineEditor)
};

}  // namespace sana_gui
