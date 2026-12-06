#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/PatchState.h"
#include "DSP/StepTableState.h"

using namespace StepTable;

namespace {
Patch::Data samplePatch() {
  Patch::Data d;
  auto& l1 = d.layers[0];
  l1.table.row(RowKind::Volume).steps = {15, 10, 5};
  l1.table.row(RowKind::Volume).releasePoint = 1;
  l1.table.row(RowKind::Arpeggio).steps = {0, 12};
  l1.palette.slots[0] = Wave::Slot::builtin(Wave::Shape::Square25);
  l1.palette.slots[1] = Wave::Slot::customOf(Wave::roughSawTemplate());
  auto& l2 = d.layers[1];
  l2.table.row(RowKind::Volume).steps = {0, 0, 12};
  l2.table.row(RowKind::Pitch).steps = {-5};
  l2.palette.slots[0] = Wave::Slot::builtin(Wave::Shape::NoiseShort);
  return d;
}

bool sameTable(const Table& a, const Table& b) {
  for (size_t i = 0; i < a.rows.size(); ++i) {
    const auto& x = a.rows[i];
    const auto& y = b.rows[i];
    if (x.steps != y.steps || x.loopStart != y.loopStart || x.loopEnd != y.loopEnd ||
        x.releasePoint != y.releasePoint || x.interpolation != y.interpolation || x.mode != y.mode ||
        x.length.tempoSync != y.length.tempoSync || !juce::approximatelyEqual(x.length.ms, y.length.ms) ||
        x.length.division != y.length.division) {
      return false;
    }
  }
  return true;
}

bool samePatch(const Patch::Data& a, const Patch::Data& b) {
  for (size_t i = 0; i < a.layers.size(); ++i) {
    if (!sameTable(a.layers[i].table, b.layers[i].table) || !(a.layers[i].palette == b.layers[i].palette)) {
      return false;
    }
  }
  return true;
}

Table silentTable() {
  Table t;
  t.row(RowKind::Volume).steps = {0};
  return t;
}
}  // namespace

class PatchStateTests : public UnitTest {
 public:
  PatchStateTests() : UnitTest("Patch state", "DSP") {}

  void runTest() override {
    beginTest("Patch round-trips through a ValueTree and XML (both layers)");
    {
      const auto original = samplePatch();
      const auto tree = Patch::toValueTree(original);
      expect(samePatch(Patch::fromValueTree(tree), original));
      const auto xml = tree.createXml();
      expect(xml != nullptr);
      expect(samePatch(Patch::fromValueTree(ValueTree::fromXml(*xml)), original));
    }

    beginTest("Missing or broken layers become defaults");
    {
      expect(samePatch(Patch::fromValueTree(ValueTree("OTHER")), Patch::Data()));
      ValueTree tree(Patch::patchType());
      ValueTree bad("LAYER");
      bad.setProperty("index", 7, nullptr);
      bad.appendChild(StepTable::toValueTree(samplePatch().layers[0].table), nullptr);
      tree.appendChild(bad, nullptr);
      ValueTree second("LAYER");
      second.setProperty("index", 1, nullptr);
      second.appendChild(StepTable::toValueTree(samplePatch().layers[1].table), nullptr);
      tree.appendChild(second, nullptr);  // パレットは無い
      const auto d = Patch::fromValueTree(tree);
      expect(sameTable(d.layers[0].table, Table()));
      expect(sameTable(d.layers[1].table, samplePatch().layers[1].table));
      expect(d.layers[1].palette == Wave::Palette());
    }

    beginTest("Edits reach the audio side; undo and redo go back and forth");
    {
      Patch::State state;
      expect(!state.isActive());
      state.load(samplePatch());
      expect(state.isActive());
      expect(samePatch(*state.acquire(), samplePatch()));
      expect(!state.undoManager().canUndo());  // 読込は Undo の対象にしない

      state.beginTransaction("edit");
      state.setLayerTable(1, silentTable());
      Wave::Palette p;
      p.slots.fill(Wave::Slot::builtin(Wave::Shape::Sine));
      state.setLayerPalette(0, p);
      const auto* edited = state.acquire();
      expect(edited->layers[1].table.row(RowKind::Volume).steps == std::vector<int>({0}));
      expect(edited->layers[0].palette == p);
      expect(sameTable(edited->layers[0].table, samplePatch().layers[0].table));

      // 1 つの操作として、表とパレットがまとめて戻る
      expect(state.undo());
      expect(samePatch(*state.acquire(), samplePatch()));
      expect(!state.undoManager().canUndo());
      expect(state.redo());
      expect(state.acquire()->layers[0].palette == p);
      expect(state.acquire()->layers[1].table.row(RowKind::Volume).steps == std::vector<int>({0}));
    }

    beginTest("setAll replaces the whole patch as one undo step; load clears history");
    {
      Patch::State state;
      state.load(Patch::Data());
      state.beginTransaction("apply");
      state.setAll(samplePatch());
      expect(samePatch(*state.acquire(), samplePatch()));
      expect(state.undo());
      expect(samePatch(*state.acquire(), Patch::Data()));
      expect(state.redo());
      state.load(Patch::Data());
      expect(!state.undoManager().canUndo());
      expect(!state.undoManager().canRedo());
      state.deactivate();
      expect(!state.isActive());
    }

    beginTest("Many edits keep only the live copies");
    {
      Patch::State state;
      state.load(Patch::Data());
      state.acquire();
      for (int i = 0; i < 50; ++i) {
        Table t;
        t.row(RowKind::Volume).steps = {i % 16};
        state.beginTransaction("step");
        state.setLayerTable(0, t);
      }
      expectEquals(state.acquire()->layers[0].table.row(RowKind::Volume).steps.front(), 49 % 16);
    }
  }
};

static PatchStateTests patchStateTests;

class PatchProcessorTests : public UnitTest {
 public:
  PatchProcessorTests() : UnitTest("Patch in the processor", "Processor") {}

  void runTest() override {
    using sana_test::ProcessorFixture;
    const int len = 9600;
    const std::vector<ProcessorFixture::Event> notes = {ProcessorFixture::noteOn(0, 60),
                                                        ProcessorFixture::noteOff(6000, 60)};

    beginTest("usePatch keeps the sound of the knobs");
    {
      ProcessorFixture knobs;
      ProcessorFixture patched;
      for (auto* f : {&knobs, &patched}) {
        sana_test::setParam(f->processor, "OSC_WAVE_TYPE", (float)WAVE_SQUARE25);
        sana_test::setParam(f->processor, "AMPENV_DECAY", 0.05f);
        sana_test::setParam(f->processor, "AMPENV_SUSTAIN", 0.5f);
        sana_test::setParam(f->processor, "OSC_COLOR_TYPE", 1.0f);
      }
      patched.processor.usePatch();
      expect(patched.processor.getPatch().isActive());
      const auto a = knobs.render(len, notes);
      const auto b = patched.render(len, notes);
      float maxDiff = 0.0f;
      for (int i = 0; i < len; ++i) {
        maxDiff = std::max(maxDiff, std::abs(a.getSample(0, i) - b.getSample(0, i)));
      }
      expect(sana_test::rms(a, 0, 0, 4800) > 0.01f);
      expectEquals(maxDiff, 0.0f);
    }

    beginTest("Patch edits change the sound and undo brings it back (knob included)");
    {
      ProcessorFixture f;
      auto& patch = f.processor.getPatch();
      f.processor.usePatch();
      const auto before = sana_test::rms(f.render(len, notes), 0, 0, 4800);
      expect(before > 0.01f);

      auto* volume = f.processor.findParameter("VOLUME");
      const float volumeBefore = volume->getValue();
      patch.beginTransaction("silence");
      patch.setLayerTable(0, silentTable());
      patch.setParameter(*volume, 1.0f);
      expect(sana_test::rms(f.render(len, notes), 0, 0, 4800) < 1e-6f);
      expectWithinAbsoluteError(volume->getValue(), 1.0f, 1e-6f);

      expect(patch.undo());
      expectWithinAbsoluteError(volume->getValue(), volumeBefore, 1e-6f);
      expectWithinAbsoluteError(sana_test::rms(f.render(len, notes), 0, 0, 4800), before, before * 1e-3f);
    }

    beginTest("State keeps the patch only when it is in use");
    {
      PluginProcessor a;
      MemoryBlock knobsState;
      a.getStateInformation(knobsState);
      a.usePatch();
      a.getPatch().beginTransaction("edit");
      a.getPatch().setLayerTable(1, samplePatch().layers[1].table);
      MemoryBlock patchState;
      a.getStateInformation(patchState);

      PluginProcessor b;
      b.setStateInformation(patchState.getData(), (int)patchState.getSize());
      expect(b.getPatch().isActive());
      expect(samePatch(b.getPatch().snapshot(), a.getPatch().snapshot()));
      expect(!b.getPatch().undoManager().canUndo());

      // パッチの無い状態（v1〜v3 と同じ）を読めば、つまみから鳴らす
      b.setStateInformation(knobsState.getData(), (int)knobsState.getSize());
      expect(!b.getPatch().isActive());

      // ファクトリープリセットに切り替えてもつまみに戻る
      b.setStateInformation(patchState.getData(), (int)patchState.getSize());
      b.setCurrentProgram(3);
      expect(!b.getPatch().isActive());
    }
  }
};

static PatchProcessorTests patchProcessorTests;
