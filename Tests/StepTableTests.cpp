#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/StepTable.h"

using namespace StepTable;

namespace {
Row makeRow(std::vector<int> steps) {
  Row r;
  r.steps = std::move(steps);
  return r;
}

// 1 ステップずつ進めて、各ステップでの値を集める
std::vector<float> collect(Cursor& c, const Row& row, RowKind kind, int count) {
  std::vector<float> out;
  for (int i = 0; i < count; ++i) {
    out.push_back(c.value(row, kind));
    c.advance(row, 1.0);
  }
  return out;
}
}  // namespace

class StepTableTests : public UnitTest {
 public:
  StepTableTests() : UnitTest("StepTable", "DSP") {}

  void runTest() override {
    beginTest("Empty rows return the defaults and are finished");
    {
      Row empty;
      Cursor c;
      c.start(empty);
      c.advance(empty, 3.0);
      expectEquals(c.value(empty, RowKind::Volume), 15.0f);
      expectEquals(c.value(empty, RowKind::Cutoff), 100.0f);
      expectEquals(c.value(empty, RowKind::Wave), 0.0f);
      expectEquals(c.value(empty, RowKind::Arpeggio), 0.0f);
      expectEquals(c.value(empty, RowKind::Pitch), 0.0f);
      expect(c.isFinished(empty));
    }

    beginTest("Steps play in order and stop at the last step");
    {
      const auto row = makeRow({3, 2, 1});
      Cursor c;
      c.start(row);
      expect(!c.isFinished(row));
      const auto v = collect(c, row, RowKind::Volume, 5);
      expect(v == std::vector<float>({3, 2, 1, 1, 1}));
      expect(c.isFinished(row));
    }

    beginTest("Fractional advance moves one step per whole step");
    {
      const auto row = makeRow({0, 5});
      Cursor c;
      c.start(row);
      for (int i = 0; i < 9; ++i) {
        c.advance(row, 0.1);
      }
      expectEquals(c.index(), 0);
      c.advance(row, 0.2);
      expectEquals(c.index(), 1);
    }

    beginTest("Release point holds until note-off, then plays on");
    {
      auto row = makeRow({15, 10, 8, 4, 0});
      row.releasePoint = 2;
      Cursor c;
      c.start(row);
      const auto held = collect(c, row, RowKind::Volume, 6);
      expect(held == std::vector<float>({15, 10, 8, 8, 8, 8}));
      expect(!c.isFinished(row), "holding at the release point is not finished");
      c.release(row);
      const auto after = collect(c, row, RowKind::Volume, 4);
      expect(after == std::vector<float>({8, 4, 0, 0}));
      expect(c.isFinished(row));
    }

    beginTest("Note-off before the release point jumps to it");
    {
      auto row = makeRow({1, 2, 3, 4, 5});
      row.releasePoint = 3;
      Cursor c;
      c.start(row);
      c.release(row);
      expectEquals(c.index(), 3);
      expectEquals(c.value(row, RowKind::Volume), 4.0f);
    }

    beginTest("Loop before the release point repeats until note-off");
    {
      auto row = makeRow({1, 2, 3, 9, 0});
      row.loopStart = 1;
      row.loopEnd = 2;
      row.releasePoint = 3;
      Cursor c;
      c.start(row);
      const auto v = collect(c, row, RowKind::Volume, 6);
      expect(v == std::vector<float>({1, 2, 3, 2, 3, 2}));
      c.release(row);
      const auto after = collect(c, row, RowKind::Volume, 3);
      expect(after == std::vector<float>({9, 0, 0}));
    }

    beginTest("Loop after the release point works only after note-off");
    {
      auto row = makeRow({5, 6, 7, 8});
      row.releasePoint = 1;
      row.loopStart = 2;
      row.loopEnd = 3;
      Cursor c;
      c.start(row);
      const auto v = collect(c, row, RowKind::Volume, 4);
      expect(v == std::vector<float>({5, 6, 6, 6}));
      c.release(row);
      const auto after = collect(c, row, RowKind::Volume, 6);
      expect(after == std::vector<float>({6, 7, 8, 7, 8, 7}));
      expect(!c.isFinished(row));
    }

    beginTest("Loop without a release point keeps looping after note-off");
    {
      auto row = makeRow({0, 4});
      row.loopStart = 0;
      row.loopEnd = 1;
      Cursor c;
      c.start(row);
      c.release(row);
      const auto v = collect(c, row, RowKind::Arpeggio, 5);
      expect(v == std::vector<float>({0, 4, 0, 4, 0}));
    }

    beginTest("Linear interpolation moves toward the next step");
    {
      auto row = makeRow({0, 10});
      row.interpolation = Interpolation::Linear;
      Cursor c;
      c.start(row);
      c.advance(row, 0.25);
      expectWithinAbsoluteError(c.value(row, RowKind::Volume), 2.5f, 1e-5f);
      c.advance(row, 0.75);
      expectWithinAbsoluteError(c.value(row, RowKind::Volume), 10.0f, 1e-5f);
    }

    beginTest("Linear interpolation wraps toward the loop start");
    {
      auto row = makeRow({0, 8});
      row.interpolation = Interpolation::Linear;
      row.loopStart = 0;
      row.loopEnd = 1;
      Cursor c;
      c.start(row);
      c.advance(row, 1.5);
      expectWithinAbsoluteError(c.value(row, RowKind::Cutoff), 4.0f, 1e-5f);
    }

    beginTest("Accumulated pitch adds the step value on every step");
    {
      auto row = makeRow({100});
      row.mode = (int)PitchMode::Accumulate;
      row.loopStart = 0;
      row.loopEnd = 0;
      Cursor c;
      c.start(row);
      const auto v = collect(c, row, RowKind::Pitch, 4);
      expect(v == std::vector<float>({100, 200, 300, 400}));

      row.interpolation = Interpolation::Linear;
      c.start(row);
      c.advance(row, 2.5);
      expectWithinAbsoluteError(c.value(row, RowKind::Pitch), 250.0f, 1e-3f);
    }

    beginTest("Accumulated pitch is limited to +-10 octaves");
    {
      auto row = makeRow({-1200});
      row.mode = (int)PitchMode::Accumulate;
      row.loopStart = 0;
      row.loopEnd = 0;
      Cursor c;
      c.start(row);
      c.advance(row, 50.0);
      expectEquals(c.value(row, RowKind::Pitch), -12000.0f);
    }

    beginTest("Absolute pitch returns the step value as is");
    {
      const auto row = makeRow({50, -50});
      Cursor c;
      c.start(row);
      const auto v = collect(c, row, RowKind::Pitch, 3);
      expect(v == std::vector<float>({50, -50, -50}));
    }

    beginTest("A huge advance does not hang inside a loop");
    {
      auto row = makeRow({1, 2, 3});
      row.loopStart = 0;
      row.loopEnd = 2;
      Cursor c;
      c.start(row);
      c.advance(row, 1.0e9);
      expect(c.index() >= 0 && c.index() <= 2);
    }

    beginTest("sanitize clamps values, length and positions");
    {
      Table t;
      auto& vol = t.row(RowKind::Volume);
      vol.steps.assign(200, 99);
      vol.loopStart = 150;
      vol.loopEnd = 3;
      vol.releasePoint = 500;
      auto& wave = t.row(RowKind::Wave);
      wave.steps = {-1, 2, 7};
      wave.interpolation = Interpolation::Linear;
      wave.mode = 1;
      auto& pitch = t.row(RowKind::Pitch);
      pitch.steps = {5000};
      pitch.mode = 7;
      pitch.length.ms = 0.0f;
      pitch.length.division = 0;
      t.sanitize();

      expectEquals((int)vol.steps.size(), STEP_MAX);
      expectEquals(vol.steps[0], 15);
      expectEquals(vol.loopStart, -1);
      expectEquals(vol.loopEnd, -1);
      expectEquals(vol.releasePoint, -1);
      expect(wave.steps == std::vector<int>({0, 2, 3}));
      expect(wave.interpolation == Interpolation::None);
      expectEquals(wave.mode, 0);
      expectEquals(pitch.steps[0], 1200);
      expectEquals(pitch.mode, 1);
      expectEquals(pitch.length.ms, StepLength::MS_MIN);
      expectEquals(pitch.length.division, 1);
    }

    beginTest("Step length in ms and in tempo sync");
    {
      StepLength len;
      len.ms = 50.0f;
      expectWithinAbsoluteError(len.seconds(140.0), 0.05, 1e-9);
      len.tempoSync = true;
      len.division = 16;
      expectWithinAbsoluteError(len.seconds(120.0), 0.125, 1e-9);
      expectWithinAbsoluteError(len.seconds(0.0), 0.125, 1e-9);  // BPM が取れなければ 120
      len.division = 4;
      expectWithinAbsoluteError(len.seconds(60.0), 1.0, 1e-9);
    }
  }
};

static StepTableTests stepTableTests;
