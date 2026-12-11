/*
  ==============================================================================
    StepBars.h
    「波形をつくる」の真ん中: 1 行のステップを棒で描いて、押す・なぞるで値を変える（G12）。
    音量は下から、音程・アルペジオは真ん中の 0 から上下に、波形はマスごとに鳴る形の小さな絵。
    再生中のステップは PlayMonitor から読んで光らせる（見えている間だけ 30 Hz）。
    値を変えるのは呼ぶ側（onEdit）。1 回のドラッグの最初だけ first = true（Undo の 1 操作にする）。
    波形の行だけは、押して離す = onStepClick（形を選ぶ）、なぞる = onEdit（筆で塗る）、ホイール = onStepWheel。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <functional>

#include "../DSP/PatchState.h"
#include "../DSP/PlayMonitor.h"
#include "../DSP/StepTable.h"

namespace sana_gui {

class StepBars : public Component, private Timer {
 public:
  explicit StepBars(PlayMonitor& monitor);
  ~StepBars() override;

  // 出す行。行が空なら displayCount 本を既定値で薄く描く
  void setContent(int layer, StepTable::RowKind kind, const Patch::Layer& data, int displayCount);
  int layer() const { return _layer; }
  StepTable::RowKind kind() const { return _kind; }
  int count() const;

  // 押した・なぞったステップと値（Wave の行では値は使わない）
  std::function<void(int step, int value, bool first)> onEdit;
  // 波形の行: 1 マスを押して離した（cell はこの部品の中の座標）・ホイールを回した（dir = +1 / -1）
  std::function<void(int step, Rectangle<int> cell)> onStepClick;
  std::function<void(int step, int dir)> onStepWheel;

  int stepAt(float x) const;
  int valueAt(float y) const;
  Rectangle<float> barArea() const;
  Rectangle<float> cellBounds(int step) const;

  void paint(Graphics& g) override;
  void mouseDown(const MouseEvent& e) override;
  void mouseDrag(const MouseEvent& e) override;
  void mouseUp(const MouseEvent& e) override;
  void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
  void visibilityChanged() override;

 private:
  void timerCallback() override;
  void edit(Point<float> position, bool first);
  int valueOf(int step) const;
  void paintWaveCell(Graphics& g, Rectangle<float> cell, int step, Colour colour) const;

  PlayMonitor& _monitor;
  int _layer = 0;
  StepTable::RowKind _kind = StepTable::RowKind::Volume;
  Patch::Layer _data;
  int _displayCount = 16;
  int _playStep = -1;
  int _lastStep = -1;
  int _lastValue = 0;
  bool _dragging = false;  // 波形の行: 押したまま動かして筆で塗っている
  float _wheel = 0.0f;     // ホイールの回したぶん（細かいトラックパッドの分をためる）

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepBars)
};

}  // namespace sana_gui
