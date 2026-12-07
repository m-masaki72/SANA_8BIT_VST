// エディタの 3 ページ（オシレーター / エフェクト / レイヤー）。表とパレットの編集がパッチに届き、Undo で戻ること
#include <JuceHeader.h>

#include "DSP/StepTableState.h"
#include "GUI/Pages.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using StepTable::RowKind;

namespace {
bool sameTable(const StepTable::Table& a, const StepTable::Table& b) {
  return StepTable::toValueTree(a).isEquivalentTo(StepTable::toValueTree(b));
}

void render(Component& c) {
  Image img(Image::ARGB, jmax(1, c.getWidth()), jmax(1, c.getHeight()), true);
  Graphics g(img);
  c.paintEntireComponent(g, true);
}

// 行の左下から右上へペンでなぞる
void drawRamp(sana_gui::StepRowEditor& row) {
  const auto top = (float)sana_gui::StepRowEditor::MARKER_HEIGHT + 2.0f;
  const auto bottom = (float)row.getHeight() - 2.0f;
  row.beginStroke({2.0f, bottom});
  row.continueStroke({(float)row.getWidth() - 2.0f, top});
  row.endStroke();
}
}  // namespace

class PagesTests : public UnitTest {
 public:
  PagesTests() : UnitTest("Pages", "GUI") {}

  void runTest() override {
    beginTest("Step edits on the oscillator page go to the patch and undo in one step");
    {
      PluginProcessor p;
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 960, 390);
      auto& patch = p.getPatch();
      const auto before = patch.snapshot().layers[0].table;
      expect(sameTable(page.stepTable().table(), before));

      drawRamp(page.stepTable().rowEditor(RowKind::Cutoff));
      const auto edited = patch.snapshot().layers[0].table;
      expect(!sameTable(edited, before));
      expect(sameTable(page.stepTable().table(), edited));
      expect(!edited.row(RowKind::Cutoff).isEmpty());

      expect(patch.undo());
      page.refreshFromPatch();
      expect(sameTable(patch.snapshot().layers[0].table, before));
      expect(sameTable(page.stepTable().table(), before));
      expect(patch.redo());
      page.refreshFromPatch();
      expect(sameTable(page.stepTable().table(), edited));
    }

    beginTest("Switching to L2 shows and edits layer 2 only");
    {
      PluginProcessor p;
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 960, 390);
      auto& patch = p.getPatch();
      const auto layer1 = patch.snapshot().layers[0].table;

      page.showLayer(1);
      expectEquals(page.currentLayer(), 1);
      expect(sameTable(page.stepTable().table(), patch.snapshot().layers[1].table));
      drawRamp(page.stepTable().rowEditor(RowKind::Pitch));
      const auto data = patch.snapshot();
      expect(!data.layers[1].table.row(RowKind::Pitch).isEmpty());
      expect(sameTable(data.layers[0].table, layer1));

      page.showLayer(0);
      expect(sameTable(page.stepTable().table(), layer1));
      page.showLayer(5);  // 範囲外は端に寄せる
      expectEquals(page.currentLayer(), 1);
    }

    beginTest("Palette choices go to the patch; Custom starts from the template");
    {
      PluginProcessor p;
      sana_gui::OscillatorPage page(p);
      page.setBounds(0, 0, 960, 390);
      auto& patch = p.getPatch();
      auto& palette = page.paletteSelector();

      palette.selectShape(1, Wave::Shape::Triangle);
      expect(patch.snapshot().layers[0].palette.slots[1].shape == Wave::Shape::Triangle);
      expectEquals(palette.selector(1).getSelectedItemIndex(), (int)Wave::Shape::Triangle);

      palette.selectShape(2, Wave::Shape::Custom);
      const auto slot = patch.snapshot().layers[0].palette.slots[2];
      expect(slot.shape == Wave::Shape::Custom);
      expect(slot.custom == Wave::roughSineTemplate());

      // 同じ形を選び直しても書かない
      const int undoCount = patch.undoManager().getNumActionsInCurrentTransaction();
      palette.selectShape(2, Wave::Shape::Custom);
      expectEquals(patch.undoManager().getNumActionsInCurrentTransaction(), undoCount);

      expect(patch.undo());
      page.refreshFromPatch();
      expect(page.paletteSelector().palette().slots[2].shape != Wave::Shape::Custom);
      expect(page.paletteSelector().palette() == patch.snapshot().layers[0].palette);
    }

    beginTest("Every page renders and the list panel binds each parameter type");
    {
      PluginProcessor p;
      sana_gui::OscillatorPage osc(p);
      std::vector<std::unique_ptr<Component>> pages;
      for (int box = 0; box < sana_gui::BOX_COUNT; ++box) {
        auto page = sana_gui::makeBoxPage(p, (sana_gui::Box)box);
        const bool layer = box == (int)sana_gui::Box::Layer1 || box == (int)sana_gui::Box::Layer2;
        expect((page == nullptr) == layer);
        if (page != nullptr) {
          expect(page->panelCount() > 0);
          pages.push_back(std::move(page));
        }
      }
      std::vector<Component*> all{&osc};
      for (auto& page : pages) {
        all.push_back(page.get());
      }
      for (auto* c : all) {
        c->setBounds(0, 0, 960, 280);
        render(*c);
        c->setBounds(0, 0, 960, 500);
        render(*c);
      }

      ParameterListPanel panel("TEST", {{p.layer2Parameters.Enable, "On", ""},
                                                 {p.layer2Parameters.Level, "Level", "%"},
                                                 {p.layer2Parameters.DetuneSemi, "Semi", ""},
                                                 {p.layer2Parameters.FilterType, "Filter", ""}});
      expectEquals(panel.itemCount(), 4);
      expect(dynamic_cast<SwitchButton*>(&panel.item(0)) != nullptr);
      expect(dynamic_cast<TextSlider*>(&panel.item(1)) != nullptr);
      expect(dynamic_cast<TextSlider*>(&panel.item(2)) != nullptr);
      expect(dynamic_cast<TextSelector*>(&panel.item(3)) != nullptr);
      panel.setBounds(0, 0, 200, 200);
      render(panel);

      // ホストからの変更は定期同期でウィジェットに出る
      sana_test::setParam(p, "L2_LAYER_LEVEL", 25.0f);
      panel.item(1).syncFromParameter();
      expectEquals((float)dynamic_cast<TextSlider&>(panel.item(1)).slider.getValue(), 25.0f);
    }

    beginTest("More: closed pages show the common controls, open pages show everything");
    {
      PluginProcessor p;
      int pagesWithMore = 0;
      for (int box = 0; box < sana_gui::BOX_COUNT; ++box) {
        auto page = sana_gui::makeBoxPage(p, (sana_gui::Box)box);
        if (page == nullptr) {
          continue;
        }
        page->setBounds(0, 0, 700, 280);
        expect(!page->expanded());
        expect(page->moreButton().isVisible() == page->hasMore());
        pagesWithMore += page->hasMore() ? 1 : 0;
        auto countShown = [this, &page] {
          int shown = 0;
          for (int i = 0; i < page->panelCount(); ++i) {
            auto& panel = page->panel(i);
            if (!panel.isVisible()) {
              continue;
            }
            if (auto* list = dynamic_cast<ParameterListPanel*>(&panel)) {
              shown += list->shownCount();
              for (int j = 0; j < list->itemCount(); ++j) {
                expect(list->item(j).isVisible() == (j < list->shownCount()));
              }
            } else {
              shown += 100;
            }
          }
          return shown;
        };
        const int closed = countShown();
        expect(closed > 0, "something is always shown");
        bool changed = false;
        page->onExpandedChanged = [&changed](bool) { changed = true; };
        page->moreButton().onClick();
        expect(changed && page->expanded());
        const int open = countShown();
        expect(page->hasMore() ? open > closed : open == closed);
        for (int i = 0; i < page->panelCount(); ++i) {
          expect(page->panel(i).isVisible(), "every panel is shown when open");
          if (auto* list = dynamic_cast<ParameterListPanel*>(&page->panel(i))) {
            expectEquals(list->shownCount(), list->itemCount());
          }
        }
        render(*page);
      }
      expect(pagesWithMore >= 4);

      sana_gui::OscillatorPage osc(p);
      osc.setBounds(0, 0, 760, 280);
      expect(!osc.expanded() && !osc.paletteSelector().isVisible());
      osc.moreButton().onClick();
      expect(osc.expanded() && osc.paletteSelector().isVisible());
      render(osc);
    }

    beginTest("Signal flow bar: boxes in order, statuses follow the parameters, a click selects");
    {
      using sana_gui::Box;
      PluginProcessor p;
      sana_gui::SignalFlowBar bar(p);
      bar.setBounds(0, 0, 960, 64);
      render(bar);
      for (int i = 0; i + 1 < sana_gui::BOX_COUNT; ++i) {
        const auto a = bar.boxBounds((Box)i);
        const auto b = bar.boxBounds((Box)(i + 1));
        expect(!a.isEmpty() && bar.getLocalBounds().contains(a));
        expect(!a.intersects(b));
        if (i >= (int)Box::Mixer) {
          expect(a.getRight() < b.getX());  // MIXER から右へ処理の順
        }
      }

      sana_test::setParam(p, "L2_LAYER_ENABLE", 0.0f);
      sana_test::setParam(p, "REVERB_MIX", 0.0f);
      bar.refresh();
      expect(!bar.status(Box::Layer2).active);
      expectEquals(bar.status(Box::Layer2).summary, String("OFF"));
      expect(!bar.status(Box::Reverb).active);
      sana_test::setParam(p, "L2_LAYER_ENABLE", 1.0f);
      sana_test::setParam(p, "REVERB_MIX", 40.0f);
      bar.refresh();
      expect(bar.status(Box::Layer2).active && bar.status(Box::Layer2).summary != "OFF");
      expect(bar.status(Box::Reverb).active);
      expect(bar.status(Box::Reverb).summary.contains("40"));
      render(bar);

      Box fired = Box::Count;
      bar.onSelect = [&](Box box) { fired = box; };
      bar.setSelected(Box::Echo);
      expect(bar.selected() == Box::Echo && fired == Box::Count);  // setSelected は知らせない
      const auto centre = bar.boxBounds(Box::Circuit).getCentre().toFloat();
      bar.mouseDown(MouseEvent(Desktop::getInstance().getMainMouseSource(), centre, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                               &bar, &bar, Time::getCurrentTime(), centre, Time::getCurrentTime(), 1, false));
      expect(bar.selected() == Box::Circuit && fired == Box::Circuit);
    }

    beginTest("Layer cards: the dot switches the layer, the bar drags the level, one gesture each");
    {
      using sana_gui::Box;
      PluginProcessor p;
      sana_gui::SignalFlowBar bar(p);
      bar.setBounds(0, 0, 960, 64);
      auto& params = *p.layerParameters()[1];
      auto press = [&](Point<int> at, bool drag) {
        const auto pos = at.toFloat();
        MouseEvent e(Desktop::getInstance().getMainMouseSource(), pos, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &bar, &bar,
                     Time::getCurrentTime(), pos, Time::getCurrentTime(), 1, false);
        if (drag) {
          bar.mouseDrag(e);
        } else {
          bar.mouseDown(e);
        }
      };
      for (int layer = 0; layer < 2; ++layer) {
        const auto card = bar.boxBounds(layer == 0 ? Box::Layer1 : Box::Layer2);
        for (auto r : {bar.powerBounds(layer), bar.waveBounds(layer), bar.levelBounds(layer)}) {
          expect(!r.isEmpty() && card.contains(r));
        }
        expect(!bar.powerBounds(layer).intersects(bar.levelBounds(layer)));
      }

      const bool wasOn = params.Enable->get();
      bar.setSelected(Box::Echo);
      press(bar.powerBounds(1).getCentre(), false);
      expect(params.Enable->get() != wasOn);
      expect(bar.selected() == Box::Echo);  // オン／オフでは選ばない
      press(bar.powerBounds(1).getCentre(), false);
      expect(params.Enable->get() == wasOn);

      const auto level = bar.levelBounds(1);
      press({level.getX() + level.getWidth() / 4, level.getCentreY()}, false);
      expectWithinAbsoluteError(params.Level->get(), 25.0f, 2.0f);
      press({level.getRight() + 30, level.getCentreY()}, true);  // 帯の外まで引いても 100 % で止まる
      expectWithinAbsoluteError(params.Level->get(), 100.0f, 0.01f);
      press({level.getX() - 30, level.getCentreY()}, true);
      expectWithinAbsoluteError(params.Level->get(), 0.0f, 0.01f);
      bar.mouseUp(MouseEvent(Desktop::getInstance().getMainMouseSource(), {}, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &bar,
                             &bar, Time::getCurrentTime(), {}, Time::getCurrentTime(), 1, false));
      expect(bar.selected() == Box::Echo);
      expect(!bar.status(Box::Layer2).active);  // 音量 0 は効いていない
      expectWithinAbsoluteError(bar.levelAt(1, level.getCentreX()), 50.0f, 2.0f);

      // パレット A の形が変わると波形を作り直す（描けること）
      auto data = p.getPatch().snapshot().layers[0].palette;
      data.slots[0] = Wave::Slot::builtin(Wave::Shape::NoiseWhite);
      p.getPatch().setLayerPalette(0, data);
      bar.refresh();
      render(bar);
    }

    beginTest("SEQUENCE list: rows in order, empty rows have no line, a click selects, the playhead follows the monitor");
    {
      PlayMonitor monitor;
      sana_gui::SequenceList list(monitor);
      list.setBounds(0, 0, 150, 260);
      StepTable::Table table;
      table.rows[(size_t)RowKind::Volume].steps = {15, 10, 5, 0};
      table.rows[(size_t)RowKind::Cutoff].steps = {0, 100};
      list.setTable(0, table);

      // 上から Volume / Pitch / Arp / Cutoff / Wave、L1 の下に L2
      int lastY = -1;
      for (int layer = 0; layer < 2; ++layer) {
        for (const auto kind : sana_gui::SequenceList::ORDER) {
          const auto r = list.rowBounds(layer, kind);
          expect(!r.isEmpty() && list.getLocalBounds().contains(r));
          expectGreaterThan(r.getY(), lastY);
          lastY = r.getY();
        }
      }
      const auto volume = list.linePoints(0, RowKind::Volume);
      expectEquals((int)volume.size(), 4);
      expect(volume[0].y < volume[3].y, "louder is higher");
      expect(list.linePoints(0, RowKind::Pitch).empty());
      expect(list.linePoints(1, RowKind::Volume).empty());
      const auto line = list.lineBounds(0, RowKind::Cutoff);
      expectWithinAbsoluteError(list.linePoints(0, RowKind::Cutoff)[1].y, line.getY(), 0.01f);

      int selectedLayer = -1;
      list.onSelect = [&selectedLayer](int layer, RowKind) { selectedLayer = layer; };
      const auto at = list.rowBounds(1, RowKind::Cutoff).getCentre().toFloat();
      list.mouseDown(MouseEvent(Desktop::getInstance().getMainMouseSource(), at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                &list, &list, Time::getCurrentTime(), at, Time::getCurrentTime(), 1, false));
      expectEquals(selectedLayer, 1);
      expect(list.selectedLayer() == 1 && list.selectedRow() == RowKind::Cutoff);

      expectLessThan(list.playheadX(0, RowKind::Volume), 0.0f);
      monitor.setStep(0, (int)RowKind::Volume, 2);
      monitor.setStep(0, (int)RowKind::Pitch, 0);  // 空の行には線を出さない
      list.poll();
      expectWithinAbsoluteError(list.playheadX(0, RowKind::Volume), volume[2].x, 0.01f);
      expectLessThan(list.playheadX(0, RowKind::Pitch), 0.0f);
      render(list);
    }

    beginTest("PlayMonitor gets the newest voice's step per layer and row, -1 when silent");
    {
      sana_test::ProcessorFixture f;
      auto& p = f.processor;
      auto& monitor = p.getPlayMonitor();
      StepTable::Table table;
      table.rows[(size_t)RowKind::Volume].steps = {15, 12, 9, 6};
      p.getPatch().setLayerTable(0, table);
      for (int r = 0; r < 5; ++r) {
        expectEquals(monitor.step(0, r), -1);
      }
      f.render(256, {sana_test::ProcessorFixture::noteOn(0, 60)});
      expectEquals(monitor.step(0, (int)RowKind::Volume), 0);
      expectEquals(monitor.step(0, (int)RowKind::Pitch), -1);  // 空の行
      expectEquals(monitor.step(1, (int)RowKind::Volume), -1);  // L2 は鳴っていない
      f.render(9600);  // 200 ms: 1 ステップ 1/60 秒なので最後（3）で止まる
      expectEquals(monitor.step(0, (int)RowKind::Volume), 3);
      f.render(48000, {sana_test::ProcessorFixture::noteOff(0, 60)});
      expectEquals(monitor.step(0, (int)RowKind::Volume), -1);
    }
  }
};

static PagesTests pagesTests;
