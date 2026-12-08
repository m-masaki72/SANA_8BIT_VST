// エフェクトの型のタイル: 押す 1 回 = Undo 1 回、今の音と同じ型の名前が出る
#include <JuceHeader.h>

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
      // 既定の音: CIRCUIT は Clean、CHORUS・REVERB は Off。ECHO は型に Off が無く（オン・オフはスイッチ）、切った既定はどれでもない
      PluginProcessor fresh;
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Circuit)), 0);
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Chorus)), 0);
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Echo)), -1);
      expectEquals(sana_gui::matchEffectType(fresh, sana_gui::effectTypes(sana_gui::Box::Reverb)), 0);
      for (const auto box : {sana_gui::Box::Layer1, sana_gui::Box::Mixer, sana_gui::Box::Out}) {
        expect(sana_gui::effectTypes(box).empty());
      }

      // 画面: 型の列が最初のパネル。押すと枠が付く
      sana_gui::Places places;
      sana_gui::EffectsPage page(fresh, places);
      page.setBounds(0, 0, 570, 400);
      page.selectBox(sana_gui::Box::Reverb);
      auto* strip = page.typeStrip(sana_gui::Box::Reverb);
      expect(strip != nullptr);
      if (strip != nullptr) {
        strip->tile(2).onClick();
        expectEquals(strip->current(), 2);
        expect(strip->caption() == "Type: Hall", strip->caption());
        Image img(Image::ARGB, 570, 400, true);
        Graphics g(img);
        page.paintEntireComponent(g, true);
      }
    }
  }
};

static TileTests tileTests;
