// 線エディタ（G5）: 点 ⇔ ステップ行の変換（StepCurve）と、オシレーター画面の線エディタの操作
#include <JuceHeader.h>

#include "DSP/FactoryPresets.h"
#include "DSP/StepCurve.h"
#include "DSP/StepTableState.h"
#include "GUI/Pages.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using StepCurve::Key;
using StepCurve::Segment;
using StepTable::RowKind;

namespace {
constexpr RowKind ALL_KINDS[] = {RowKind::Volume, RowKind::Arpeggio, RowKind::Pitch, RowKind::Wave, RowKind::Cutoff};

bool sameTable(const StepTable::Table& a, const StepTable::Table& b) {
  return StepTable::toValueTree(a).isEquivalentTo(StepTable::toValueTree(b));
}
}  // namespace

class StepCurveTests : public UnitTest {
 public:
  StepCurveTests() : UnitTest("Step curve (line editor)", "GUI") {}

  void runTest() override {
    beginTest("Rows go to points and back unchanged (random rows of every kind)");
    {
      Random random(7272);
      for (const auto kind : ALL_KINDS) {
        const auto range = StepTable::rangeOf(kind);
        for (int trial = 0; trial < 400; ++trial) {
          const int length = 1 + random.nextInt(StepTable::STEP_MAX);
          std::vector<int> steps((size_t)length);
          // 平らな所・坂・ばらばらを混ぜる
          int v = range.min + random.nextInt(range.max - range.min + 1);
          for (auto& s : steps) {
            const int mode = random.nextInt(3);
            if (mode == 1) {
              v += random.nextInt(5) - 2;
            } else if (mode == 2) {
              v = range.min + random.nextInt(range.max - range.min + 1);
            }
            v = jlimit(range.min, range.max, v);
            s = v;
          }
          const auto keys = StepCurve::fromSteps(steps, kind);
          expect(!keys.empty() && keys.front().step == 0 && keys.back().step == length - 1);
          expect(StepCurve::render(keys, length, kind) == steps);
          expect(StepCurve::render(StepCurve::everyStep(steps, kind), length, kind) == steps);
          if (StepCurve::holdsOnly(kind)) {
            for (const auto& key : keys) {
              expect(key.segment == Segment::Step);
            }
          }
        }
      }
    }

    beginTest("Points are thinned: a ramp is 2 points, a hold then a drop is a Step");
    {
      std::vector<int> ramp;
      for (int i = 0; i < 16; ++i) {
        ramp.push_back(i);
      }
      const auto keys = StepCurve::fromSteps(ramp, RowKind::Volume);
      expectEquals((int)keys.size(), 2);
      expect(keys[0].segment == Segment::Linear);

      const auto hold = StepCurve::fromSteps({15, 15, 15, 0}, RowKind::Volume);
      expectEquals((int)hold.size(), 2);
      expect(hold[0].segment == Segment::Step);

      const auto flat = StepCurve::fromSteps(std::vector<int>(16, 9), RowKind::Cutoff);
      expectEquals((int)flat.size(), 2);

      const auto arp = StepCurve::fromSteps({0, 4, 7, 0, 4, 7}, RowKind::Arpeggio);
      expectEquals((int)arp.size(), 6);
      expectEquals((int)StepCurve::fromSteps({0}, RowKind::Wave).size(), 1);
      expect(StepCurve::fromSteps({}, RowKind::Volume).empty());
    }

    beginTest("Curve eases out, values are clamped, keys outside the row hold the end values");
    {
      const auto curve = StepCurve::render({{0, 0, Segment::Curve}, {8, 15, Segment::Linear}}, 9, RowKind::Volume);
      expectEquals(curve.front(), 0);
      expectEquals(curve.back(), 15);
      expectGreaterThan(curve[4], 8);  // 半分で 3/4 まで上がっている
      for (size_t i = 1; i < curve.size(); ++i) {
        expect(curve[i] >= curve[i - 1]);
      }
      const auto clamped = StepCurve::render({{0, 99, Segment::Linear}, {3, -5, Segment::Linear}}, 4, RowKind::Volume);
      expectEquals(clamped.front(), 15);
      expectEquals(clamped.back(), 0);
      const auto held = StepCurve::render({{2, 7, Segment::Linear}}, 5, RowKind::Volume);
      expect(held == std::vector<int>(5, 7));
      expect(StepCurve::render({}, 4, RowKind::Volume).empty());
    }

    beginTest("Every factory preset row survives the trip through points");
    {
      PluginProcessor p;
      for (int program = 0; program < p.getNumPrograms(); ++program) {
        p.setCurrentProgram(program);
        const auto data = p.getPatch().snapshot();
        for (const auto& layer : data.layers) {
          for (const auto kind : ALL_KINDS) {
            const auto& steps = layer.table.row(kind).steps;
            expect(StepCurve::render(StepCurve::fromSteps(steps, kind), (int)steps.size(), kind) == steps,
                   "program " + String(program));
          }
        }
      }
    }

    beginTest("Line editor: one drag is one undo, points can be added and removed, Steps keeps every point");
    {
      PluginProcessor p;
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 700, 356);
      auto& line = page.lineEditor();
      auto& patch = p.getPatch();
      expect(line.isVisible() && !page.tableShown());
      expect(line.kind() == RowKind::Volume && line.layer() == 0);

      StepTable::Table table;
      table.rows[(size_t)RowKind::Volume].steps = {15, 15, 15, 15, 12, 9, 6, 3};
      patch.setLayerTable(0, table);
      page.refreshFromPatch();
      patch.undoManager().clearUndoHistory();
      const auto original = patch.snapshot().layers[0].table;
      const int keyCount = (int)line.keys().size();
      expect(line.row().steps == original.rows[0].steps);

      // ドラッグ: 最後の点を 0 → 5 まで何回か動かす
      line.moveKey(keyCount - 1, 7, 1, true);
      line.moveKey(keyCount - 1, 7, 5, false);
      page.refreshFromPatch();
      expectEquals(patch.snapshot().layers[0].table.rows[0].steps.back(), 5);
      expectEquals((int)line.keys().size(), keyCount);
      patch.undo();
      expect(sameTable(patch.snapshot().layers[0].table, original));

      // 点を足す・消す
      page.refreshFromPatch();
      line.addKey(2, 0);
      page.refreshFromPatch();
      expectEquals(patch.snapshot().layers[0].table.rows[0].steps[2], 0);
      expectEquals((int)line.keys().size(), keyCount + 1);
      int added = -1;
      for (int i = 0; i < (int)line.keys().size(); ++i) {
        if (line.keys()[(size_t)i].step == 2) {
          added = i;
        }
      }
      expectGreaterThan(added, 0);
      line.removeKey(added);
      page.refreshFromPatch();
      expect(patch.snapshot().layers[0].table.rows[0].steps == original.rows[0].steps);
      line.removeKey(0);  // 端の点は消えない
      expectEquals((int)line.keys().size(), keyCount);

      // 埋め方を Curve にすると行が変わる（Undo 1 回で戻る）
      line.setSegment(0, Segment::Curve);
      expect(patch.snapshot().layers[0].table.rows[0].steps != original.rows[0].steps ||
             line.keys()[0].segment == Segment::Curve);
      patch.undo();
      page.refreshFromPatch();

      // Steps: 全部が点に。ほかの行の変更で表を読み直しても点はそのまま
      line.setAllSteps();
      expectEquals((int)line.keys().size(), 8);
      auto other = patch.snapshot().layers[0].table;
      other.rows[(size_t)RowKind::Cutoff].steps = {100, 50};
      patch.setLayerTable(0, other);
      page.refreshFromPatch();
      expectEquals((int)line.keys().size(), 8);

      // 帯: ループとリリース
      line.setLoop(4, 7);
      line.setRelease(6);
      const auto snapshot = patch.snapshot();
      const auto& row = snapshot.layers[0].table.rows[0];
      expect(row.loopStart == 4 && row.loopEnd == 7 && row.releasePoint == 6);
      expect(line.summary().contains("Attack") && line.summary().contains("Release"), line.summary());

      // 位置の対応: 点の上は点、点の値は行の値
      for (int i = 0; i < (int)line.keys().size(); ++i) {
        expectEquals(line.keyAt(line.keyPosition(i)), i);
        expectEquals(line.valueAt(line.keyPosition(i).y), line.keys()[(size_t)i].value);
        expectEquals(line.stepAt(line.keyPosition(i).x), line.keys()[(size_t)i].step);
      }
      Image img(Image::ARGB, 700, 356, true);
      Graphics g(img);
      page.paintEntireComponent(g, true);
    }

    beginTest("Line editor: an empty row starts with a double-click, SEQUENCE picks the row, Table switches the view");
    {
      PluginProcessor p;
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 700, 356);
      auto& line = page.lineEditor();
      page.selectRow(0, RowKind::Pitch);
      expect(line.kind() == RowKind::Pitch);
      if (line.row().isEmpty()) {
        line.addKey(0, 100);
        page.refreshFromPatch();
        expectEquals((int)p.getPatch().snapshot().layers[0].table.row(RowKind::Pitch).steps.size(),
                     sana_gui::LineEditor::NEW_ROW_LENGTH);
      }
      page.selectRow(1, RowKind::Cutoff);  // onLayerSelected が無いので自分で L2 へ
      expectEquals(page.currentLayer(), 1);
      expect(line.kind() == RowKind::Cutoff && line.layer() == 1);
      line.tableButton().onClick();
      expect(page.tableShown() && page.stepTable().isVisible() && !line.isVisible());
      page.selectRow(1, RowKind::Volume);
      expect(!page.tableShown() && line.isVisible());
    }
  }
};

static StepCurveTests stepCurveTests;
