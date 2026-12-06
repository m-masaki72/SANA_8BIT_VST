// 型のタイル（G6）: 行の型・波形のタイル・エフェクトの型。押す 1 回 = Undo 1 回、今の音と同じ型の名前が出る
#include <JuceHeader.h>

#include "DSP/RowPresets.h"
#include "DSP/StepTableState.h"
#include "GUI/Pages.h"
#include "GUI/TileStrip.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using StepTable::RowKind;

class TileTests : public UnitTest {
 public:
  TileTests() : UnitTest("Preset tiles", "GUI") {}

  void runTest() override {
    beginTest("Row presets: every preset matches itself and only itself");
    {
      for (const auto kind : {RowKind::Volume, RowKind::Arpeggio, RowKind::Pitch, RowKind::Cutoff}) {
        const auto presets = RowPresets::presetsFor(kind);
        expectGreaterThan((int)presets.size(), 1);
        for (size_t i = 0; i < presets.size(); ++i) {
          const auto row = RowPresets::make(kind, presets[i], StepTable::Row{});
          expect(!row.steps.empty());
          expectEquals(RowPresets::match(kind, row), (int)i, presets[i].name);
          auto edited = row;
          edited.steps[0] = edited.steps[0] == StepTable::rangeOf(kind).min ? edited.steps[0] + 1 : edited.steps[0] - 1;
          expectEquals(RowPresets::match(kind, edited), -1, String("edited ") + presets[i].name);
        }
      }
      expect(RowPresets::presetsFor(RowKind::Wave).empty());
      expectEquals(RowPresets::match(RowKind::Volume, StepTable::Row{}), -1);
    }

    beginTest("Oscillator page: a preset tile is one undo and its name shows");
    {
      PluginProcessor p;
      auto& patch = p.getPatch();
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 700, 356);
      auto& tiles = page.presetTiles();
      expectEquals(tiles.tileCount(), (int)RowPresets::presetsFor(RowKind::Volume).size());
      expectEquals(tiles.tile(1).getButtonText(), String("Pluck"));
      patch.undoManager().clearUndoHistory();
      const auto before = StepTable::toValueTree(patch.snapshot().layers[0].table);

      tiles.tile(1).onClick();
      expectEquals(tiles.current(), 1);
      expect(tiles.caption() == "Preset: Pluck", tiles.caption());
      expect(page.lineEditor().row().steps == patch.snapshot().layers[0].table.row(RowKind::Volume).steps);
      expect(patch.undoManager().canUndo());
      patch.undo();
      expect(!patch.undoManager().canUndo());
      expect(StepTable::toValueTree(patch.snapshot().layers[0].table).isEquivalentTo(before));
      page.refreshFromPatch();
      expect(tiles.current() != 1);

      // 線エディタで直すと Custom
      tiles.tile(0).onClick();
      expect(tiles.caption() == "Preset: Lead", tiles.caption());
      page.lineEditor().moveKey(0, 0, 3, true);
      page.refreshFromPatch();
      expect(tiles.caption() == "Preset: Custom", tiles.caption());

      // 行を替えるとタイルも替わる
      page.selectRow(0, RowKind::Arpeggio);
      expectEquals(tiles.tile(0).getButtonText(), String("Major"));
      tiles.tile(1).onClick();
      expectEquals(patch.snapshot().layers[0].table.row(RowKind::Arpeggio).steps[1], 3);
    }

    beginTest("Oscillator page: Wave tiles change palette slot A as one undo");
    {
      PluginProcessor p;
      auto& patch = p.getPatch();
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 700, 356);
      page.selectRow(1, RowKind::Wave);
      auto& tiles = page.presetTiles();
      expect(tiles.caption().startsWith("Wave A"), tiles.caption());
      patch.undoManager().clearUndoHistory();
      const auto before = patch.snapshot().layers[1].palette;
      tiles.tile(3).onClick();
      expect(patch.snapshot().layers[1].palette.slots[0] == Wave::Slot::builtin(Wave::Shape::Triangle));
      expect(patch.snapshot().layers[1].palette.slots[1] == before.slots[1]);
      expect(patch.snapshot().layers[0].palette == p.getPatch().snapshot().layers[0].palette);
      expectEquals(tiles.current(), 3);
      patch.undo();
      expect(patch.snapshot().layers[1].palette == before);
      expect(!patch.undoManager().canUndo());
    }

    beginTest("Effect types: one undo each, the current type is found, other boxes have none");
    {
      PluginProcessor p;
      auto& patch = p.getPatch();
      for (const auto box : {sana_gui::Box::Circuit, sana_gui::Box::Chorus, sana_gui::Box::Echo, sana_gui::Box::Reverb}) {
        const auto types = sana_gui::effectTypes(box);
        expectGreaterThan((int)types.size(), 2);
        for (size_t i = 0; i < types.size(); ++i) {
          patch.undoManager().clearUndoHistory();
          sana_gui::applyEffectType(p, box, types[i]);
          expectEquals(sana_gui::matchEffectType(p, types), (int)i, types[i].name);
          for (const auto& [id, value] : types[i].values) {
            expect(sana_test::findParam(p, id) != nullptr, id);
          }
        }
        // 1 回で戻る
        patch.undoManager().clearUndoHistory();
        const auto& last = types.back();
        const auto firstId = last.values.front().first;
        sana_gui::applyEffectType(p, box, types[1]);
        sana_gui::applyEffectType(p, box, last);
        patch.undo();
        expectEquals(sana_gui::matchEffectType(p, types), 1, sana_gui::boxTitle(box));
        expect(sana_test::findParam(p, firstId) != nullptr);
      }
      // 既定の音: CIRCUIT は Clean、ECHO・CHORUS・REVERB は Off
      PluginProcessor fresh;
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Circuit)), 0);
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Chorus)), 0);
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Echo)), 0);
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Reverb)), 0);
      for (const auto box : {sana_gui::Box::Layer1, sana_gui::Box::Mixer, sana_gui::Box::Out}) {
        expect(sana_gui::effectTypes(box).empty());
      }

      // 画面: 型の列が最初のパネル。押すと枠が付く
      auto page = sana_gui::makeBoxPage(fresh, sana_gui::Box::Reverb);
      page->setBounds(0, 0, 700, 356);
      auto* strip = dynamic_cast<sana_gui::TileStrip*>(&page->panel(0));
      expect(strip != nullptr);
      if (strip != nullptr) {
        strip->tile(2).onClick();
        expectEquals(strip->current(), 2);
        expect(strip->caption() == "Type: Hall", strip->caption());
        Image img(Image::ARGB, 700, 356, true);
        Graphics g(img);
        page->paintEntireComponent(g, true);
      }
    }
  }
};

static TileTests tileTests;
