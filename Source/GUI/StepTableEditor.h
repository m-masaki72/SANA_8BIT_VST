/*
  ==============================================================================

    StepTableEditor.h
    ステップ表の編集画面。1 行ぶんの StepRowEditor と、5 行と道具をまとめた StepTablePanel。
    編集の中身は StepEdit（DSP/StepEdit.h）に任せ、ここはマウス操作と描画だけを持つ。
    変更は onChange で外へ渡す（パッチへの書き込み・Undo の区切りは持ち主が決める）。
    設計は docs/V3_AI_PRESET_PLAN.md §2.2。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <functional>
#include <vector>

#include "../DSP/StepEdit.h"
#include "../DSP/StepTable.h"

namespace sana_gui {

enum class StepTool { Pen, Line, Select };

// 5 行で共有する道具の状態
struct StepToolState {
  StepTool tool = StepTool::Pen;
  std::vector<int> clipboard;
};

class StepRowEditor : public Component {
 public:
  static constexpr int MARKER_HEIGHT = 12;  // 上の帯（ループ・リリースの印）

  enum class Marker { None, LoopStart, LoopEnd, Release };

  StepRowEditor(StepTable::RowKind kind, StepToolState& tools);

  // 表示する行を差し替える（描いている最中は自分の変更が返ってくるだけなので無視する）
  void setRow(const StepTable::Row& row);
  const StepTable::Row& row() const { return _row; }
  StepTable::RowKind kind() const { return _kind; }

  // newGesture: マウスを押した最初の変更（Undo の 1 操作の始まり）
  std::function<void(const StepTable::Row&, bool newGesture)> onChange;

  // 表に出している列の数（空の行は DEFAULT_LENGTH）
  int columns() const;
  int stepAt(float x) const;
  int valueAt(float y) const;

  // マウス操作の中身（座標はこの部品の中）
  void beginStroke(Point<float> pos);
  void continueStroke(Point<float> pos);
  void endStroke();

  // 上の帯の印をつかむ・動かす
  Marker markerAt(Point<float> pos) const;
  void beginMarkerDrag(Marker marker);
  void dragMarkerTo(float x);
  void endMarkerDrag();

  // 選んだ範囲（Select の道具）。なければ {-1, -1}
  std::pair<int, int> selection() const { return _selection; }
  void setSelection(int from, int to);
  bool copySelection();
  // 選んだ範囲の頭（なければ 0）から貼り付ける
  bool pasteAtSelection();

  // 行全体を置き換える編集（メニューやテンプレートから）。1 回で 1 操作
  void edit(const std::function<void(StepTable::Row&)>& change);

  void paint(Graphics& g) override;
  void mouseDown(const MouseEvent& e) override;
  void mouseDrag(const MouseEvent& e) override;
  void mouseUp(const MouseEvent& e) override;
  bool keyPressed(const KeyPress& key) override;

 private:
  Rectangle<float> plotArea() const;
  float yOf(float value) const;
  void emit(bool newGesture);
  void showMarkerMenu(int step);

  const StepTable::RowKind _kind;
  StepToolState& _tools;
  StepTable::Row _row;

  bool _stroking = false;
  StepTable::Row _strokeOrigin;  // 直線の道具: 押したときの行
  int _lastStep = 0, _lastValue = 0;
  int _startStep = 0, _startValue = 0;
  Marker _dragging = Marker::None;
  bool _markerMoved = false;
  std::pair<int, int> _selection{-1, -1};

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepRowEditor)
};

// 5 行と道具のボタン。各行の名前を押すと、長さ・ステップの長さ・補間・モード・テンプレートのメニュー
class StepTablePanel : public Component {
 public:
  StepTablePanel();

  void setTable(const StepTable::Table& table);
  const StepTable::Table& table() const { return _table; }

  std::function<void(const StepTable::Table&, bool newGesture)> onChange;

  StepRowEditor& rowEditor(StepTable::RowKind kind) { return *_rows[(size_t)kind]; }
  StepToolState& tools() { return _tools; }
  void setTool(StepTool tool);

  // テンプレートを行に当てる（メニューのダイアログから。テストからも呼ぶ）
  void applyShape(StepTable::RowKind kind, StepEdit::Shape shape, int length, float strength);

  // 行のメニュー（target を渡すとそのボタンから開く。線エディタの Row ボタン用）
  void showRowMenu(StepTable::RowKind kind, Component* target = nullptr);

  void paint(Graphics& g) override;
  void resized() override;

 private:
  void showShapeDialog(StepTable::RowKind kind);

  StepToolState _tools;
  Component::SafePointer<Component> _menuTarget;
  StepTable::Table _table;
  std::array<std::unique_ptr<StepRowEditor>, StepTable::ROW_COUNT> _rows;
  std::array<std::unique_ptr<TextButton>, StepTable::ROW_COUNT> _rowButtons;
  TextButton _penButton{"Pen"}, _lineButton{"Line"}, _selectButton{"Select"};

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepTablePanel)
};

}  // namespace sana_gui
