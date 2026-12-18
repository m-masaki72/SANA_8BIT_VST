#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/Handoff.h"
#include "DSP/StepTableState.h"
#include "DSP/WavePalette.h"

#include <atomic>
#include <thread>

using namespace StepTable;

namespace {
Table sampleTable() {
  Table t;
  auto& vol = t.row(RowKind::Volume);
  vol.steps = {15, 12, 8, 0};
  vol.releasePoint = 2;
  vol.interpolation = Interpolation::Linear;
  auto& arp = t.row(RowKind::Arpeggio);
  arp.steps = {0, 4, 7};
  arp.loopStart = 0;
  arp.loopEnd = 2;
  arp.mode = (int)ArpeggioMode::Fixed;
  arp.length.tempoSync = true;
  arp.length.division = 32;
  auto& pitch = t.row(RowKind::Pitch);
  pitch.steps = {-30};
  pitch.mode = (int)PitchMode::Accumulate;
  pitch.length.ms = 25.0f;
  return t;
}

bool sameRow(const Row& a, const Row& b) {
  return a.steps == b.steps && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd &&
         a.releasePoint == b.releasePoint && a.interpolation == b.interpolation && a.mode == b.mode &&
         a.length.tempoSync == b.length.tempoSync && juce::approximatelyEqual(a.length.ms, b.length.ms) &&
         a.length.division == b.length.division;
}
}  // namespace

class StepTableStateTests : public UnitTest {
 public:
  StepTableStateTests() : UnitTest("StepTableState", "DSP") {}

  void runTest() override {
    beginTest("ValueTree round trip keeps every row attribute");
    {
      const auto original = sampleTable();
      const auto tree = toValueTree(original);
      expectEquals(tree.getNumChildren(), ROW_COUNT);
      // XML 経由（プラグインの状態の保存）でも同じ
      const auto xml = tree.createXml();
      const auto restored = fromValueTree(juce::ValueTree::fromXml(*xml));
      for (int i = 0; i < ROW_COUNT; ++i) {
        expect(sameRow(original.rows[(size_t)i], restored.rows[(size_t)i]), "row " + rowName((RowKind)i));
      }
    }

    beginTest("Broken or unknown input becomes a safe table");
    {
      juce::ValueTree tree(tableType());
      juce::ValueTree vol("ROW");
      vol.setProperty("kind", "Volume", nullptr);
      vol.setProperty("steps", "99, x, -4,,3", nullptr);
      vol.setProperty("loopStart", 50, nullptr);
      vol.setProperty("loopEnd", 60, nullptr);
      vol.setProperty("releasePoint", "abc", nullptr);
      tree.appendChild(vol, nullptr);
      juce::ValueTree unknown("ROW");
      unknown.setProperty("kind", "Panning", nullptr);
      unknown.setProperty("steps", "1,2", nullptr);
      tree.appendChild(unknown, nullptr);
      tree.appendChild(juce::ValueTree("OTHER"), nullptr);

      const auto t = fromValueTree(tree);
      expect(t.row(RowKind::Volume).steps == std::vector<int>({15, 0, 0, 3}));
      expectEquals(t.row(RowKind::Volume).loopStart, -1);
      expectEquals(t.row(RowKind::Volume).releasePoint, 0);  // "abc" は 0 として読む（範囲内）
      for (int i = 1; i < ROW_COUNT; ++i) {
        expect(t.rows[(size_t)i].isEmpty());
      }

      const auto fromWrongType = fromValueTree(juce::ValueTree("NOT_A_TABLE"));
      expect(fromWrongType.row(RowKind::Volume).isEmpty());
    }

    beginTest("Too many steps are cut to the maximum");
    {
      juce::ValueTree tree(tableType());
      juce::ValueTree row("ROW");
      row.setProperty("kind", "Cutoff", nullptr);
      juce::StringArray many;
      for (int i = 0; i < STEP_MAX + 50; ++i) {
        many.add("50");
      }
      row.setProperty("steps", many.joinIntoString(","), nullptr);
      tree.appendChild(row, nullptr);
      expectEquals((int)fromValueTree(tree).row(RowKind::Cutoff).steps.size(), STEP_MAX);
    }

    beginTest("Handoff gives the latest table and frees only unused ones");
    {
      Handoff<Table> h;
      const Table* first = h.acquire();
      expect(first != nullptr);
      expect(first->row(RowKind::Volume).isEmpty());

      auto next = std::make_unique<Table>(sampleTable());
      const Table* nextPtr = next.get();
      h.publish(std::move(next));
      // オーディオ側はまだ first を使っているので残す
      expectEquals((int)h.retainedCount(), 2);
      expect(h.acquire() == nextPtr);

      h.publish(std::make_unique<Table>());
      // first は誰も使っていないので解放、使用中の nextPtr と最新は残る
      expectEquals((int)h.retainedCount(), 2);
      h.acquire();
      h.publish(std::make_unique<Table>());
      expectEquals((int)h.retainedCount(), 2);
    }

    beginTest("Handoff survives concurrent publish and acquire");
    {
      Handoff<Table> h;
      std::atomic<bool> stop{false};
      std::atomic<int> badReads{0};
      std::thread audio([&] {
        while (!stop.load()) {
          const Table* t = h.acquire();
          // 解放済みの表を読めば値が壊れる（デバッグビルドや ASan で検出される）
          const auto& steps = t->row(RowKind::Volume).steps;
          if (!steps.empty() && (steps.front() != 7 || steps.size() != 3)) {
            badReads.fetch_add(1);
          }
        }
      });
      for (int i = 0; i < 2000; ++i) {
        auto t = std::make_unique<Table>();
        t->row(RowKind::Volume).steps = {7, 7, 7};
        h.publish(std::move(t));
      }
      stop.store(true);
      audio.join();
      expectEquals(badReads.load(), 0);
      expect(h.retainedCount() <= 2);
    }
  }
};

static StepTableStateTests stepTableStateTests;

class WavePaletteStateTests : public UnitTest {
 public:
  WavePaletteStateTests() : UnitTest("Wave palette state", "DSP") {}

  void runTest() override {
    beginTest("Shape names round-trip");
    {
      for (int i = 0; i < Wave::SHAPE_COUNT; ++i) {
        Wave::Shape s = Wave::Shape::Square50;
        expect(Wave::shapeFromName(Wave::shapeName((Wave::Shape)i), s));
        expectEquals((int)s, i);
      }
      Wave::Shape s = Wave::Shape::Saw;
      expect(!Wave::shapeFromName("NES_Square50%", s));
      expect(s == Wave::Shape::Saw);
    }

    beginTest("Palette round-trips through a ValueTree (custom samples included)");
    {
      Wave::Palette p;
      p.slots[0] = Wave::Slot::builtin(Wave::Shape::NoiseShort);
      p.slots[1] = Wave::Slot::customOf(Wave::roughSineTemplate());
      p.slots[2] = Wave::Slot::builtin(Wave::Shape::StepTriangle);
      p.slots[3] = Wave::Slot::customOf(Wave::roughSawTemplate());
      const auto tree = Wave::toValueTree(p);
      expect(Wave::fromValueTree(tree) == p);
      // XML を経由しても同じ
      const auto xml = tree.createXml();
      expect(xml != nullptr);
      expect(Wave::fromValueTree(ValueTree::fromXml(*xml)) == p);
    }

    beginTest("Broken palette trees fall back safely");
    {
      expect(Wave::fromValueTree(ValueTree("OTHER")) == Wave::Palette());
      ValueTree tree(Wave::paletteType());
      ValueTree slot("SLOT");
      slot.setProperty("shape", "Unknown", nullptr);
      tree.appendChild(slot, nullptr);
      ValueTree custom("SLOT");
      custom.setProperty("shape", "Custom", nullptr);
      custom.setProperty("samples", "99,-4,7", nullptr);
      tree.appendChild(custom, nullptr);
      const auto p = Wave::fromValueTree(tree);
      expect(p.slots[0].shape == Wave::Shape::Square50);
      expect(p.slots[1].shape == Wave::Shape::Custom);
      expectEquals(p.slots[1].custom[0], 15);
      expectEquals(p.slots[1].custom[1], 0);
      expectEquals(p.slots[1].custom[2], 7);
      expectEquals(p.slots[1].custom[3], 0);
    }
  }
};

static WavePaletteStateTests wavePaletteStateTests;
