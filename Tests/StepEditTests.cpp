// ステップ表の編集操作（StepEdit）のテスト
#include <JuceHeader.h>

#include "DSP/StepEdit.h"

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

}  // namespace

class StepEditTests : public UnitTest {
 public:
  StepEditTests() : UnitTest("Step table editing", "DSP") {}

  void runTest() override {
    testOperations();
    testShapes();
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
};

static StepEditTests stepEditTests;
