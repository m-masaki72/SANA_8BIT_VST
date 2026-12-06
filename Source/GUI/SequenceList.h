/*
  ==============================================================================
    SequenceList.h
    SEQUENCE の一覧（GUI 計画 §5.3 案 4・G4）: L1・L2 の 5 つの行（Volume / Pitch / Arp / Cutoff / Wave）を
    小さな線（スパークライン）で並べる。点線 = 空の行。弾いている間は再生位置の縦線が全部の線を走る
    （PlayMonitor が持つ、いちばん新しいボイスのステップ位置）。行を押すとそのレイヤーと行を選ぶ。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>
#include <vector>

#include "../DSP/PatchState.h"
#include "../DSP/PlayMonitor.h"
#include "../DSP/StepTable.h"

namespace sana_gui {

class SequenceList : public Component, private Timer {
 public:
  using RowKind = StepTable::RowKind;
  // 上からの並び（RowKind の並びとは違う）
  static constexpr std::array<RowKind, StepTable::ROW_COUNT> ORDER{RowKind::Volume, RowKind::Pitch, RowKind::Arpeggio,
                                                                    RowKind::Cutoff, RowKind::Wave};
  static String rowName(RowKind kind);

  explicit SequenceList(PlayMonitor& monitor);
  ~SequenceList() override;

  void setTable(int layer, const StepTable::Table& table);
  void setSelected(int layer, RowKind kind);
  int selectedLayer() const { return _layer; }
  RowKind selectedRow() const { return _row; }
  // 行を押したとき（選び直しも含む）
  std::function<void(int layer, RowKind kind)> onSelect;

  Rectangle<int> rowBounds(int layer, RowKind kind) const;
  Rectangle<float> lineBounds(int layer, RowKind kind) const;
  // 線の点（行の 1 ステップ = 1 点、値は線の枠の中に収めた位置）。空の行は空
  std::vector<Point<float>> linePoints(int layer, RowKind kind) const;
  // 再生位置の縦線の x（鳴っていなければ -1）。poll() で PlayMonitor から読み直す
  float playheadX(int layer, RowKind kind) const;
  void poll();

  void paint(Graphics& g) override;
  void resized() override;
  void mouseDown(const MouseEvent& e) override;

 private:
  void timerCallback() override { poll(); }
  void visibilityChanged() override;
  void parentHierarchyChanged() override { visibilityChanged(); }

  PlayMonitor& _monitor;
  std::array<StepTable::Table, Patch::LAYER_COUNT> _tables;
  std::array<std::array<int, StepTable::ROW_COUNT>, Patch::LAYER_COUNT> _steps{};
  std::array<Rectangle<int>, Patch::LAYER_COUNT> _headers;
  std::array<std::array<Rectangle<int>, StepTable::ROW_COUNT>, Patch::LAYER_COUNT> _rows;
  int _layer = 0;
  RowKind _row = RowKind::Volume;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SequenceList)
};

}  // namespace sana_gui
