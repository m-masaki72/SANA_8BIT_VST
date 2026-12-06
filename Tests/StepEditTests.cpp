// ステップ表の編集操作（StepEdit）と、表の編集画面（StepTableEditor）のテスト
#include <JuceHeader.h>

#include "DSP/StepEdit.h"
#include "GUI/StepTableEditor.h"

using StepTable::Row;
using StepTable::RowKind;

namespace {
bool inRange(const Row& row, RowKind kind) {
  const auto range = StepTable::rangeOf(kind);
  for (int v : row.steps) {
    if (v < range.min || v > range.max) {
      return false;
    }
  }
  return true;
}

void render(Component& c) {
  Image img(Image::ARGB, jmax(1, c.getWidth()), jmax(1, c.getHeight()), true);
  Graphics g(img);
  c.paintEntireComponent(g, true);
}

// 幅 160・表の高さ 100 にしておくと、16 列なら 1 列 10 px、Volume は y = 112 - 100 * v / 15
constexpr int EDITOR_WIDTH = 160;
constexpr int PLOT_HEIGHT = 100;
float yForVolume(int v) {
  return (float)sana_gui::StepRowEditor::MARKER_HEIGHT + (float)PLOT_HEIGHT * (1.0f - (float)v / 15.0f);
}
float xForStep(int i) { return (float)i * 10.0f + 5.0f; }
}  // namespace

class StepEditTests : public UnitTest {
 public:
  StepEditTests() : UnitTest("Step table editing", "GUI") {}

  void runTest() override {
    testOperations();
    testShapes();
    testEditor();
    testPanel();
  }

 private:
  void testOperations() {
    beginTest("setLength pads with the last value, 0 empties the row");
    {
      Row r;
      StepEdit::setLength(r, RowKind::Volume, 4);
      expectEquals((int)r.steps.size(), 4);
      expectEquals(r.at(3), 15);  // 空の行は既定値で埋める
      r.steps[3] = 7;
      StepEdit::setLength(r, RowKind::Volume, 6);
      expectEquals(r.at(5), 7);
      StepEdit::setRelease(r, RowKind::Volume, 5);
      StepEdit::setLength(r, RowKind::Volume, 3);
      expectEquals(r.releasePoint, -1);  // 消えたステップの印は外れる
      StepEdit::setLength(r, RowKind::Volume, 0);
      expect(r.isEmpty());
      StepEdit::setLength(r, RowKind::Volume, 100000);
      expectEquals((int)r.steps.size(), StepTable::STEP_MAX);
    }

    beginTest("setStep clamps the value and extends the row");
    {
      Row r;
      StepEdit::setStep(r, RowKind::Volume, 5, 99);
      expectEquals((int)r.steps.size(), 6);
      expectEquals(r.at(5), 15);
      StepEdit::setStep(r, RowKind::Volume, 2, -3);
      expectEquals(r.at(2), 0);
      StepEdit::setStep(r, RowKind::Volume, -1, 3);
      StepEdit::setStep(r, RowKind::Volume, StepTable::STEP_MAX, 3);
      expectEquals((int)r.steps.size(), 6);
    }

    beginTest("drawLine fills every step between the points, in both directions");
    {
      Row r;
      StepEdit::drawLine(r, RowKind::Volume, 0, 0, 3, 15);
      expect(r.steps == std::vector<int>{0, 5, 10, 15});
      StepEdit::drawLine(r, RowKind::Volume, 3, 3, 0, 0);
      expect(r.steps == std::vector<int>{0, 1, 2, 3});
      StepEdit::drawLine(r, RowKind::Volume, 2, 9, 2, 9);
      expectEquals(r.at(2), 9);
    }

    beginTest("copyRange and paste");
    {
      Row r;
      r.steps = {1, 2, 3, 4, 5};
      expect(StepEdit::copyRange(r, 3, 1) == std::vector<int>{2, 3, 4});
      expect(StepEdit::copyRange(r, 3, 99) == std::vector<int>{4, 5});
      expect(StepEdit::copyRange(Row{}, 0, 3).empty());
      StepEdit::paste(r, RowKind::Volume, 4, {9, 8, 7});
      expect(r.steps == std::vector<int>{1, 2, 3, 4, 9, 8, 7});
      StepEdit::paste(r, RowKind::Volume, StepTable::STEP_MAX - 1, {1, 1, 1});
      expectEquals((int)r.steps.size(), StepTable::STEP_MAX);
    }

    beginTest("Loop and release markers stay inside the row");
    {
      Row r;
      r.steps.assign(8, 10);
      StepEdit::setLoop(r, RowKind::Volume, 6, 2);
      expectEquals(r.loopStart, 2);
      expectEquals(r.loopEnd, 6);
      StepEdit::setLoop(r, RowKind::Volume, 2, 20);
      expect(!r.hasLoop());
      StepEdit::setRelease(r, RowKind::Volume, 3);
      expectEquals(r.releasePoint, 3);
      StepEdit::clearRelease(r);
      expectEquals(r.releasePoint, -1);
      StepEdit::setLoop(r, RowKind::Volume, 1, 1);
      expect(r.hasLoop());
      StepEdit::clearLoop(r);
      expect(!r.hasLoop());
    }
  }

  void testShapes() {
    beginTest("Every shape key round-trips and unknown keys are rejected");
    {
      for (int i = 0; i < StepEdit::SHAPE_COUNT; ++i) {
        StepEdit::Shape s{};
        expect(StepEdit::shapeFromKey(StepEdit::shapeKey((StepEdit::Shape)i), s));
        expect(s == (StepEdit::Shape)i);
        expect(String(StepEdit::shapeLabel(s)).isNotEmpty());
      }
      StepEdit::Shape s{};
      expect(!StepEdit::shapeFromKey("no_such_shape", s));
      expect(StepEdit::shapesFor(RowKind::Wave).empty());
    }

    beginTest("Every shape stays in range at any length and strength");
    {
      for (int k = 0; k < StepTable::ROW_COUNT; ++k) {
        const auto kind = (RowKind)k;
        for (auto shape : StepEdit::shapesFor(kind)) {
          for (int length : {-5, 1, 2, 3, 7, 16, 100, 1000}) {
            for (float strength : {-1.0f, 0.0f, 0.3f, 0.5f, 1.0f, 2.0f}) {
              Row r;
              StepEdit::applyShape(r, kind, shape, length, strength);
              expect(!r.isEmpty());
              expect((int)r.steps.size() <= StepTable::STEP_MAX);
              expect(inRange(r, kind), String(StepEdit::shapeKey(shape)) + " " + String(length));
              Row copy = r;
              copy.sanitize(kind);
              expect(copy.loopStart == r.loopStart && copy.loopEnd == r.loopEnd &&
                     copy.releasePoint == r.releasePoint);
            }
          }
        }
      }
    }

    beginTest("ADSR rises, holds at a release point and falls to zero");
    {
      Row r;
      StepEdit::applyShape(r, RowKind::Volume, StepEdit::Shape::Adsr, 16, 1.0f);
      expectEquals((int)r.steps.size(), 16);
      expectEquals(r.at(1), 15);  // 立ち上がり 2 ステップ
      expect(r.releasePoint > 1 && r.releasePoint < 15);
      expectEquals(r.at(r.releasePoint), 9);  // 6 割
      expectEquals(r.at(15), 0);
      expect(!r.hasLoop());

      StepEdit::applyShape(r, RowKind::Volume, StepEdit::Shape::Adsr, 16, 0.5f);
      expectEquals(*std::max_element(r.steps.begin(), r.steps.end()), 8);
    }

    beginTest("Decay, swell and delayed start");
    {
      Row r;
      StepEdit::applyShape(r, RowKind::Volume, StepEdit::Shape::Decay, 4, 1.0f);
      expect(r.steps == std::vector<int>{15, 10, 5, 0});
      StepEdit::applyShape(r, RowKind::Cutoff, StepEdit::Shape::Swell, 3, 1.0f);
      expect(r.steps == std::vector<int>{0, 50, 100});
      StepEdit::applyShape(r, RowKind::Volume, StepEdit::Shape::DelayedStart, 8, 1.0f);
      expect(r.steps == std::vector<int>{0, 0, 0, 0, 15, 15, 15, 15});
    }

    beginTest("Arpeggio shapes loop as relative notes");
    {
      Row r;
      r.mode = (int)StepTable::ArpeggioMode::Fixed;
      StepEdit::applyShape(r, RowKind::Arpeggio, StepEdit::Shape::ArpMajor, 16, 0.0f);
      expectEquals((int)r.steps.size(), 18);  // 3 の倍数に切り上げ
      expect(std::vector<int>(r.steps.begin(), r.steps.begin() + 3) == std::vector<int>{0, 4, 7});
      expectEquals(r.loopStart, 0);
      expectEquals(r.loopEnd, 17);
      expectEquals(r.mode, (int)StepTable::ArpeggioMode::Relative);

      StepEdit::applyShape(r, RowKind::Arpeggio, StepEdit::Shape::ArpMinor, 16, 1.0f);
      expectEquals((int)r.steps.size(), 16);
      expect(std::vector<int>(r.steps.begin(), r.steps.begin() + 4) == std::vector<int>{0, 3, 7, 12});
      StepEdit::applyShape(r, RowKind::Arpeggio, StepEdit::Shape::ArpOctave, 3, 1.0f);
      expect(r.steps == std::vector<int>{0, 12, 24});
    }

    beginTest("Pitch shapes ramp in absolute mode");
    {
      Row r;
      r.mode = (int)StepTable::PitchMode::Accumulate;
      StepEdit::applyShape(r, RowKind::Pitch, StepEdit::Shape::PitchDown, 5, 0.5f);
      expect(r.steps == std::vector<int>{0, -150, -300, -450, -600});
      expectEquals(r.mode, (int)StepTable::PitchMode::Absolute);
    }

    beginTest("Tremolo and wah loop and keep their depth");
    {
      Row r;
      StepEdit::applyShape(r, RowKind::Volume, StepEdit::Shape::Tremolo, 8, 0.0f);
      expect(std::all_of(r.steps.begin(), r.steps.end(), [](int v) { return v == 15; }));
      StepEdit::applyShape(r, RowKind::Cutoff, StepEdit::Shape::Wah, 16, 1.0f);
      expect(r.hasLoop());
      expectEquals(*std::min_element(r.steps.begin(), r.steps.end()), 0);
      expectEquals(*std::max_element(r.steps.begin(), r.steps.end()), 100);
    }

    beginTest("A shape keeps the row's step speed");
    {
      Row r;
      r.length.tempoSync = true;
      r.length.division = 32;
      StepEdit::applyShape(r, RowKind::Volume, StepEdit::Shape::Decay, 8, 1.0f);
      expect(r.length.tempoSync);
      expectEquals(r.length.division, 32);
    }
  }

  void testEditor() {
    using sana_gui::StepRowEditor;
    using sana_gui::StepTool;
    using sana_gui::StepToolState;

    beginTest("Coordinates map to steps and values");
    {
      StepToolState tools;
      StepRowEditor e(RowKind::Volume, tools);
      e.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      expectEquals(e.columns(), StepEdit::DEFAULT_LENGTH);
      expectEquals(e.stepAt(xForStep(3)), 3);
      expectEquals(e.stepAt(-50.0f), 0);
      expectEquals(e.stepAt(9999.0f), 15);
      expectEquals(e.valueAt(yForVolume(15)), 15);
      expectEquals(e.valueAt(yForVolume(0)), 0);
      expectEquals(e.valueAt(yForVolume(6)), 6);
      expectEquals(e.valueAt(-100.0f), 15);

      StepRowEditor wave(RowKind::Wave, tools);
      wave.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      expectEquals(wave.valueAt(StepRowEditor::MARKER_HEIGHT + 5.0f), 3);
      expectEquals(wave.valueAt(StepRowEditor::MARKER_HEIGHT + 95.0f), 0);
    }

    beginTest("Pen draws a continuous stroke and reports one gesture");
    {
      StepToolState tools;
      StepRowEditor e(RowKind::Volume, tools);
      e.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      int gestures = 0, changes = 0;
      e.onChange = [&](const Row&, bool newGesture) {
        ++changes;
        gestures += newGesture ? 1 : 0;
      };
      e.beginStroke({xForStep(0), yForVolume(0)});
      expectEquals((int)e.row().steps.size(), StepEdit::DEFAULT_LENGTH);  // 空の行に描き始めると 16 ステップ
      e.continueStroke({xForStep(4), yForVolume(12)});  // 間の 1〜3 も埋まる
      e.endStroke();
      expectEquals(gestures, 1);
      expectEquals(changes, 2);
      expect(std::vector<int>(e.row().steps.begin(), e.row().steps.begin() + 5) ==
             std::vector<int>{0, 3, 6, 9, 12});
      expectEquals(e.row().at(5), 15);

      // 描いている間は外からの行の差し替えを無視する
      e.beginStroke({xForStep(8), yForVolume(1)});
      e.setRow(Row{});
      expect(!e.row().isEmpty());
      e.endStroke();
      e.setRow(Row{});
      expect(e.row().isEmpty());
    }

    beginTest("Line tool redraws from the start point while dragging");
    {
      StepToolState tools;
      tools.tool = StepTool::Line;
      StepRowEditor e(RowKind::Volume, tools);
      e.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      e.beginStroke({xForStep(0), yForVolume(0)});
      e.continueStroke({xForStep(6), yForVolume(15)});
      e.continueStroke({xForStep(3), yForVolume(3)});  // 戻すと前の線は消える
      e.endStroke();
      expect(std::vector<int>(e.row().steps.begin(), e.row().steps.begin() + 4) == std::vector<int>{0, 1, 2, 3});
      expectEquals(e.row().at(6), 15);  // 元の値（空の行の既定値）
    }

    beginTest("Select, copy and paste through the shared clipboard");
    {
      StepToolState tools;
      StepRowEditor e(RowKind::Volume, tools);
      e.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      Row r;
      r.steps = {1, 2, 3, 4, 5, 6, 7, 8};
      e.setRow(r);
      expect(!e.copySelection());  // 範囲なし

      tools.tool = StepTool::Select;
      int changes = 0;
      e.onChange = [&](const Row&, bool) { ++changes; };
      // 8 列なら 1 列 20 px
      e.beginStroke({50.0f, 50.0f});
      e.continueStroke({10.0f, 50.0f});
      e.endStroke();
      expectEquals(changes, 0);
      expect(e.selection() == std::make_pair(0, 2));
      expect(e.copySelection());
      expect(tools.clipboard == std::vector<int>{1, 2, 3});

      StepRowEditor other(RowKind::Volume, tools);
      other.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      other.setRow(r);
      other.setSelection(7, 6);
      expect(other.selection() == std::make_pair(6, 7));
      expect(other.pasteAtSelection());
      expect(other.row().steps == std::vector<int>{1, 2, 3, 4, 5, 6, 1, 2, 3});

      // 範囲が行より長くなったら外す
      other.setSelection(8, 8);
      other.setRow(r);
      expect(other.selection() == std::make_pair(-1, -1));
    }

    beginTest("Markers can be grabbed and dragged along the top band");
    {
      StepToolState tools;
      StepRowEditor e(RowKind::Volume, tools);
      e.setSize(EDITOR_WIDTH, StepRowEditor::MARKER_HEIGHT + PLOT_HEIGHT);
      Row r;
      r.steps.assign(16, 10);
      r.loopStart = 2;
      r.loopEnd = 5;
      r.releasePoint = 9;
      e.setRow(r);
      int gestures = 0;
      e.onChange = [&](const Row&, bool newGesture) { gestures += newGesture ? 1 : 0; };

      expect(e.markerAt({xForStep(2), 4.0f}) == StepRowEditor::Marker::LoopStart);
      expect(e.markerAt({xForStep(5), 4.0f}) == StepRowEditor::Marker::LoopEnd);
      expect(e.markerAt({xForStep(9), 4.0f}) == StepRowEditor::Marker::Release);
      expect(e.markerAt({xForStep(7), 4.0f}) == StepRowEditor::Marker::None);
      expect(e.markerAt({xForStep(2), 50.0f}) == StepRowEditor::Marker::None);  // 表の上は印ではない

      e.beginMarkerDrag(StepRowEditor::Marker::LoopStart);
      e.dragMarkerTo(xForStep(0));
      e.dragMarkerTo(xForStep(8));  // 終わりを越えない
      e.endMarkerDrag();
      expectEquals(e.row().loopStart, 5);
      expectEquals(e.row().loopEnd, 5);
      expectEquals(gestures, 1);

      e.beginMarkerDrag(StepRowEditor::Marker::Release);
      e.dragMarkerTo(xForStep(12));
      e.endMarkerDrag();
      expectEquals(e.row().releasePoint, 12);
      expectEquals(gestures, 2);

      e.beginMarkerDrag(StepRowEditor::Marker::LoopEnd);
      e.dragMarkerTo(xForStep(15));
      e.endMarkerDrag();
      expectEquals(e.row().loopEnd, 15);
    }
  }

  void testPanel() {
    using sana_gui::StepTablePanel;

    beginTest("The panel forwards row edits as whole-table changes");
    {
      StepTablePanel panel;
      panel.setSize(600, 400);
      StepTable::Table seen;
      int gestures = 0;
      panel.onChange = [&](const StepTable::Table& t, bool newGesture) {
        seen = t;
        gestures += newGesture ? 1 : 0;
      };
      panel.applyShape(RowKind::Arpeggio, StepEdit::Shape::ArpMajor, 12, 0.0f);
      expectEquals(gestures, 1);
      expectEquals((int)seen.row(RowKind::Arpeggio).steps.size(), 12);
      expect(seen.row(RowKind::Volume).isEmpty());
      expect(panel.table().row(RowKind::Arpeggio).steps == seen.row(RowKind::Arpeggio).steps);

      StepTable::Table t;
      t.row(RowKind::Volume).steps = {15, 10, 5};
      panel.setTable(t);
      expect(panel.rowEditor(RowKind::Volume).row().steps == std::vector<int>{15, 10, 5});
      expect(panel.rowEditor(RowKind::Arpeggio).row().isEmpty());

      panel.setTool(sana_gui::StepTool::Line);
      expect(panel.tools().tool == sana_gui::StepTool::Line);
    }

    beginTest("Every row kind renders, empty and filled");
    {
      StepTablePanel panel;
      panel.setSize(600, 400);
      render(panel);
      StepTable::Table t;
      for (int k = 0; k < StepTable::ROW_COUNT; ++k) {
        auto& row = t.rows[(size_t)k];
        StepEdit::setLength(row, (RowKind)k, 32);
        StepEdit::drawLine(row, (RowKind)k, 0, -2000, 31, 2000);
        StepEdit::setLoop(row, (RowKind)k, 4, 20);
        StepEdit::setRelease(row, (RowKind)k, 10);
        row.interpolation = StepTable::Interpolation::Linear;
        row.sanitize((RowKind)k);
      }
      panel.setTable(t);
      panel.rowEditor(RowKind::Pitch).setSelection(2, 6);
      render(panel);
      panel.setSize(0, 0);
      render(panel);
      expect(true);
    }
  }
};

static StepEditTests stepEditTests;
