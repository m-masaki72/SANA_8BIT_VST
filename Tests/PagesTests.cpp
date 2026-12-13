// G12 の画面（波形をつくる / レイヤー / エフェクト / 詳しい設定）とエディタのつなぎ。
// 操作はパッチに届いて Undo 1 回で戻り、ホストのパラメータはどれもちょうど 1 か所から触れること
#include <JuceHeader.h>

#include "DSP/SimpleSteps.h"
#include "DSP/StepTableState.h"
#include "EditorGUI.h"
#include "GUI/Pages.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using StepTable::RowKind;
using sana_gui::Box;
using sana_gui::Screen;

namespace {
bool sameTable(const StepTable::Table& a, const StepTable::Table& b) {
  return StepTable::toValueTree(a).isEquivalentTo(StepTable::toValueTree(b));
}

void render(Component& c) {
  Image img(Image::ARGB, jmax(1, c.getWidth()), jmax(1, c.getHeight()), true);
  Graphics g(img);
  c.paintEntireComponent(g, true);
}

void click(Component& c, Point<int> at) {
  c.mouseDown(MouseEvent(Desktop::getInstance().getMainMouseSource(), at.toFloat(), {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                         &c, &c, Time::getCurrentTime(), at.toFloat(), Time::getCurrentTime(), 1, false));
}

struct TempDir {
  TempDir()
      : dir(File::getSpecialLocation(File::tempDirectory)
                .getChildFile("SANA_8bit_Tests_" + String::toHexString(Random::getSystemRandom().nextInt64()))) {}
  ~TempDir() { dir.deleteRecursively(); }
  File dir;
};
}  // namespace

class PagesTests : public UnitTest {
 public:
  PagesTests() : UnitTest("Pages", "GUI") {}

  void runTest() override {
    beginTest("Every host parameter is reachable from exactly one place");
    {
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      for (auto* param : p.getParameters()) {
        const auto id = dynamic_cast<RangedAudioParameter*>(param)->paramID;
        expectEquals(editor.places().count(param), 1, id);
        if (const auto* place = editor.places().find(param)) {
          expect(sana_gui::Places::describe(*place).isNotEmpty(), id);
        }
      }
    }

    beginTest("Wave page: a pattern tile, the step count and repeat are one undo each");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& patch = p.getPatch();
      String status;
      page.onStatus = [&status](const String& text) { status = text; };

      page.selectRow(RowKind::Volume);
      const auto before = patch.snapshot().layers[0].table;
      patch.undoManager().clearUndoHistory();
      page.pickTile(0);  // Pluck
      const auto row = patch.snapshot().layers[0].table.row(RowKind::Volume);
      expect(!row.isEmpty());
      expectEquals(SimpleSteps::matchTile(RowKind::Volume, row), 0);
      expectEquals(page.tiles().current(), 0);
      expect(status.contains("Pluck"), status);
      expect(patch.undo());
      page.refreshFromPatch();
      expect(sameTable(patch.snapshot().layers[0].table, before));
      expect(!patch.undo(), "one transaction");

      page.pickTile(3);  // Tremolo（くり返す）
      expect(page.loopButton().getToggleState() && !page.onceButton().getToggleState());
      patch.undoManager().clearUndoHistory();
      page.setLoops(false);
      expect(!SimpleSteps::loops(patch.snapshot().layers[0].table.row(RowKind::Volume)));
      expect(page.onceButton().getToggleState());
      expect(patch.undo());
      expect(SimpleSteps::loops(patch.snapshot().layers[0].table.row(RowKind::Volume)));

      auto volumeSize = [&patch] { return (int)patch.snapshot().layers[0].table.row(RowKind::Volume).steps.size(); };
      const int count = volumeSize();
      patch.undoManager().clearUndoHistory();
      page.changeStepCount(+1);
      const int next = SimpleSteps::nextStepCount(count, +1);
      expectEquals(volumeSize(), next);
      expect(page.stepsControl().text() == String(next));
      expectEquals(SimpleSteps::matchTile(RowKind::Volume, patch.snapshot().layers[0].table.row(RowKind::Volume)), 3,
                   "the pattern keeps its shape");
      expect(patch.undo());
      expectEquals(volumeSize(), count);
      render(page);
    }

    beginTest("Wave page: drawing bars is one undo per stroke, L2 is separate");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& patch = p.getPatch();
      page.showLayer(1);
      page.selectRow(RowKind::Pitch);
      const auto layer1 = patch.snapshot().layers[0].table;
      const auto before = patch.snapshot().layers[1].table;
      patch.undoManager().clearUndoHistory();
      page.editStep(2, 50, true);
      page.editStep(3, 60, false);
      const auto row = patch.snapshot().layers[1].table.row(RowKind::Pitch);
      expectEquals(row.at(2), 50);
      expectEquals(row.at(3), 60);
      expect(sameTable(patch.snapshot().layers[0].table, layer1));
      expect(patch.undo());
      expect(sameTable(patch.snapshot().layers[1].table, before));
      expect(!patch.undo(), "one stroke = one undo");

      page.showLayer(5);  // 範囲外は端に寄せる
      expectEquals(page.currentLayer(), 1);
      render(page);
    }

    beginTest("Wave page: wave tiles set the brush, clicking a step paints it");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& patch = p.getPatch();
      page.selectRow(RowKind::Wave);
      page.pickTile(6);  // Saw
      expectEquals(page.brush(), 6);
      expectEquals(SimpleSteps::matchWaveTile(patch.snapshot().layers[0]), 6);
      page.pickTile(9);  // Hit: 筆は前のまま
      expectEquals(page.brush(), 6);
      expectEquals(SimpleSteps::matchWaveTile(patch.snapshot().layers[0]), 9);
      patch.undoManager().clearUndoHistory();
      page.editStep(2, 0, true);
      expect(SimpleSteps::slotAt(patch.snapshot().layers[0], 2) == Wave::Slot::builtin(Wave::Shape::Saw));
      expectEquals(SimpleSteps::matchWaveTile(patch.snapshot().layers[0]), -1);
      expect(patch.undo());
      expectEquals(SimpleSteps::matchWaveTile(patch.snapshot().layers[0]), 9);
      render(page);
    }

    beginTest("Wave page: one step's shape changes alone (menu, wheel), at most 4 shapes");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& patch = p.getPatch();
      page.selectRow(RowKind::Wave);
      page.pickTile(0);  // 全部 Square
      const auto shapeAt = [&](int step) { return SimpleSteps::slotAt(patch.snapshot().layers[0], step).shape; };
      patch.undoManager().clearUndoHistory();

      expect(page.setStepShape(1, 3));  // Triangle
      expect(shapeAt(1) == SimpleSteps::waveTileShape(3));
      expect(shapeAt(0) == SimpleSteps::waveTileShape(0));
      expect(shapeAt(2) == SimpleSteps::waveTileShape(0));
      expectEquals(page.brush(), 3);
      expectEquals(page.stepShape(1), 3);
      expect(patch.undo());
      expect(shapeAt(1) == SimpleSteps::waveTileShape(0));
      expect(!patch.undoManager().canUndo());

      page.cycleStepShape(1, +1);
      expectEquals(page.stepShape(1), 1);
      page.cycleStepShape(1, -1);
      expectEquals(page.stepShape(1), 0);
      page.cycleStepShape(1, -1);  // 先頭から戻ると最後の形
      expectEquals(page.stepShape(1), SimpleSteps::waveTileCount() - 1);

      page.changeStepCount(+1);  // 4 → 8 マス（マス 4 は Square のまま）
      // 4 種類まで: Square・金属ノイズ・Pulse 25・Pulse 12.5 を使ったら Triangle は塗れない
      expect(page.setStepShape(2, 1));
      expect(page.setStepShape(3, 2));
      expect(!page.setStepShape(4, 3));
      expectEquals(page.stepShape(4), 0);
      page.cycleStepShape(4, +1);  // 使える形まで飛ばす
      expectEquals(page.stepShape(4), 1);
      expect(!page.setStepShape(0, 9));  // 打撃は 1 マスには塗らない
    }

    beginTest("Step bars: on the wave row a click picks, a drag paints, the wheel cycles");
    {
      PlayMonitor monitor;
      sana_gui::StepBars bars(monitor);
      bars.setBounds(0, 0, 320, 100);
      Patch::Layer layer;
      bars.setContent(0, RowKind::Wave, layer, 16);
      int clicked = -1, wheeled = 0, edits = 0;
      bars.onStepClick = [&](int step, Rectangle<int>) { clicked = step; };
      bars.onStepWheel = [&](int, int dir) { wheeled += dir; };
      bars.onEdit = [&](int, int, bool) { ++edits; };
      const auto at = bars.cellBounds(3).getCentre();
      const auto source = Desktop::getInstance().getMainMouseSource();
      const auto now = Time::getCurrentTime();
      const MouseEvent down(source, at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &bars, &bars, now, at, now, 1, false);
      bars.mouseDown(down);
      bars.mouseUp(down);
      expectEquals(clicked, 3);
      expectEquals(edits, 0);

      clicked = -1;
      const auto to = bars.cellBounds(6).getCentre();
      const MouseEvent drag(source, to, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &bars, &bars, now, at, now, 1, false);
      bars.mouseDown(down);
      bars.mouseDrag(drag);
      bars.mouseUp(drag);
      expectEquals(clicked, -1);
      expectEquals(edits, 4);  // 3・4・5・6

      MouseWheelDetails wheel{};
      wheel.deltaY = 0.2f;
      bars.mouseWheelMove(down, wheel);
      expectEquals(wheeled, 1);
      render(bars);
    }

    beginTest("Wave page: steps and speed belong to the shown row, empty rows start from the row's defaults");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& patch = p.getPatch();
      patch.setLayerTable(0, StepTable::Table{});
      auto rowOf = [&patch](RowKind kind) { return patch.snapshot().layers[0].table.row(kind); };

      // 空の行は既定（行ごとに違う）を出し、◂ ▸ は効かない
      for (const auto kind : SimpleSteps::ROWS) {
        page.selectRow(kind);
        const auto d = SimpleSteps::defaultsFor(kind);
        expectEquals(page.stepsControl().text(), String(d.steps));
        expect(page.speedControl().text().startsWith(String(d.stepsPerSecond) + " "), page.speedControl().text());
        expect(!page.speedControl().isEnabled());
      }
      expect(SimpleSteps::defaultsFor(RowKind::Volume).stepsPerSecond != SimpleSteps::defaultsFor(RowKind::Pitch).stepsPerSecond);
      page.selectRow(RowKind::Arpeggio);
      page.changeStepCount(+1);
      page.changeSpeed(+1);
      expect(rowOf(RowKind::Arpeggio).isEmpty());

      // 型を置くと既定の数・速さで作る
      page.selectRow(RowKind::Volume);
      page.pickTile(1);
      expectEquals((int)rowOf(RowKind::Volume).steps.size(), SimpleSteps::defaultsFor(RowKind::Volume).steps);
      expectEquals(SimpleSteps::stepsPerSecond(rowOf(RowKind::Volume)), SimpleSteps::defaultsFor(RowKind::Volume).stepsPerSecond);
      page.selectRow(RowKind::Arpeggio);
      page.pickTile(1);
      expectEquals((int)rowOf(RowKind::Arpeggio).steps.size(), SimpleSteps::defaultsFor(RowKind::Arpeggio).steps);

      // 速さとステップ数はこの行だけ（Undo 1 回ずつ）
      patch.undoManager().clearUndoHistory();
      const int arpSps = SimpleSteps::stepsPerSecond(rowOf(RowKind::Arpeggio));
      page.changeSpeed(-1);
      expectEquals(SimpleSteps::stepsPerSecond(rowOf(RowKind::Arpeggio)), SimpleSteps::nextSpeed(arpSps, -1));
      expect(page.speedControl().text().contains("steps/s"), page.speedControl().text());
      expectEquals(SimpleSteps::stepsPerSecond(rowOf(RowKind::Volume)), SimpleSteps::defaultsFor(RowKind::Volume).stepsPerSecond);
      page.changeStepCount(+1);
      expectEquals((int)rowOf(RowKind::Arpeggio).steps.size(), SimpleSteps::nextStepCount(SimpleSteps::defaultsFor(RowKind::Arpeggio).steps, +1));
      expectEquals((int)rowOf(RowKind::Volume).steps.size(), SimpleSteps::defaultsFor(RowKind::Volume).steps, "other rows stay");
      expect(patch.undo());
      expect(patch.undo());
      expectEquals(SimpleSteps::stepsPerSecond(rowOf(RowKind::Arpeggio)), arpSps);
      expect(!patch.undo());

      // テンポに合わせる行は 1 小節の何分かで動く
      auto table = patch.snapshot().layers[0].table;
      auto& synced = table.rows[(size_t)RowKind::Arpeggio];
      synced.length.tempoSync = true;
      synced.length.division = 16;
      patch.setLayerTable(0, table);
      page.refreshFromPatch();
      expectEquals(page.speedControl().text(), String("1/16"));
      page.changeSpeed(+1);
      expectEquals(rowOf(RowKind::Arpeggio).length.division, 32);
      expect(rowOf(RowKind::Arpeggio).length.tempoSync);

      // 全体の倍率は「設定」画面へ
      expectEquals(places.count(p.voicingParameters.StepSpeed), 0);
    }

    beginTest("Wave page: the release stepper moves the shown layer's release");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& l1 = *p.layerParameters()[0];
      auto& l2 = *p.layerParameters()[1];
      expectEquals(l1.Release->get(), 0.0f);
      page.changeRelease(-1);  // 0 より下はない
      expectEquals(l1.Release->get(), 0.0f);
      page.changeRelease(+1);
      page.changeRelease(+1);
      expectEquals(l1.Release->get(), 100.0f);
      expect(page.releaseControl().text().contains("100"), page.releaseControl().text());
      page.showLayer(1);
      page.changeRelease(+1);
      expectEquals(l2.Release->get(), 50.0f);
      expectEquals(l1.Release->get(), 100.0f);
      expect(page.releaseControl().text() == "50ms", page.releaseControl().text());
      for (int i = 0; i < 20; ++i) {
        page.changeRelease(+1);
      }
      expectEquals(l2.Release->get(), 5000.0f);
      expectEquals(page.releaseControl().text(), String("5.0s"));
      for (int layer = 0; layer < 2; ++layer) {
        const auto* place = places.find(p.layerParameters()[(size_t)layer]->Release);
        expect(place != nullptr && place->screen == sana_gui::Screen::Wave && place->layer == layer);
      }
    }

    beginTest("Layer page: brightness writes a flat cutoff row, one undo per drag");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::LayerPage page(p, places);
      page.setBounds(0, 0, 570, 420);
      auto& patch = p.getPatch();
      String status;
      page.filter(1).onStatus = [&status](const String& text) { status = text; };
      const auto before = patch.snapshot().layers[1].table;
      patch.undoManager().clearUndoHistory();
      page.filter(1).setBrightness(40, true);
      page.filter(1).setBrightness(30, false);
      expectEquals(SimpleSteps::brightness(patch.snapshot().layers[1].table.row(RowKind::Cutoff)), 30);
      expect(patch.snapshot().layers[0].table.row(RowKind::Cutoff).isEmpty());
      expect(status.contains("Brightness = 30"), status);
      expect(patch.undo());
      expect(sameTable(patch.snapshot().layers[1].table, before));
      expect(!patch.undo());
      render(page);
    }

    beginTest("Effects page: cards select the box, every box has controls");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::EffectsPage page(p, places);
      page.setBounds(0, 0, 570, 420);
      Box changed = Box::Count;
      page.onBoxChanged = [&changed](Box box) { changed = box; };
      for (const auto box : sana_gui::EffectsPage::BOXES) {
        page.selectBox(box);
        expect(page.currentBox() == box);
        expect(page.panel(box).isVisible(), sana_gui::boxTitle(box));
        render(page);
      }
      click(page, page.cardBounds(Box::Echo).getCentre());
      expect(page.currentBox() == Box::Echo && changed == Box::Echo);
      expect(!page.panel(Box::Reverb).isVisible());
      expect(page.typeStrip(Box::Out) == nullptr);

      sana_gui::SettingsPage settings(p, places);
      settings.setBounds(0, 0, 570, 420);
      expect(settings.panelCount() > 0);
      render(settings);
    }

    beginTest("Editor: tabs, the flow map and help answers open the right screen");
    {
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      expect(editor.currentScreen() == Screen::Wave && editor.wavePage().isVisible());
      expect(editor.tabButton(0).getToggleState());
      editor.tabButton(2).onClick();
      expect(editor.currentScreen() == Screen::Effects && editor.effectsPage().isVisible());
      expect(!editor.wavePage().isVisible());
      expect(editor.flowMap().screen() == Screen::Effects);
      render(editor);

      auto& map = editor.flowMap();
      click(map, map.boxBounds(Box::Layer2).getCentre());
      expect(editor.currentScreen() == Screen::Wave);
      expectEquals(editor.wavePage().currentLayer(), 1);
      expect(map.focus() == Box::Layer2);
      click(map, map.boxBounds(Box::Reverb).getCentre());
      expect(editor.currentScreen() == Screen::Effects && editor.effectsPage().currentBox() == Box::Reverb);
      editor.showBox(Box::Mixer);
      expect(editor.currentScreen() == Screen::Layer && editor.layerPage().isVisible());

      // チャットで聞くと答えて、[Show me] でその画面を開く
      auto& bar = editor.aiBar();
      expect(bar.send("Where is portamento?"));
      expect(bar.lastAnswer().has_value() && bar.lastAnswer()->topic == "portamento");
      expect(bar.showPlaceButton().isVisible());
      expect(bar.log().messages().size() >= 2);
      bar.showPlaceButton().onClick();
      expect(editor.currentScreen() == Screen::Settings && editor.settingsPage().isVisible());
      expect(!editor.tabButton(0).getToggleState() && !editor.tabButton(1).getToggleState());
      render(editor);
      editor.settingsPage().closeButton().onClick();
      expect(editor.currentScreen() == Screen::Layer, "back to the last tab");

      expect(!bar.send("   "), "nothing to send");
    }

    beginTest("Editor: the status line names the knob being touched and frames its box");
    {
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      auto* mix = p.chorusParameters.Mix;
      mix->beginChangeGesture();
      mix->setValueNotifyingHost(mix->convertTo0to1(30.0f));
      mix->endChangeGesture();
      editor.updateStatus();
      const auto line = editor.statusLine();
      expect(line.startsWith("Now touching: "), line);
      expect(line.contains(mix->getCurrentValueAsText()), line);
      expect(editor.flowMap().focus() == Box::Chorus);

      editor.wavePage().changeStepCount(+1);  // 空のパッチでは何もしない（落ちない）
      editor.layerPage().filter(0).setBrightness(50, true);
      expect(editor.statusLine().contains("Brightness = 50"), editor.statusLine());
    }

    beginTest("The list panel binds each parameter type");
    {
      PluginProcessor p;
      ParameterListPanel panel("TEST", {{p.layer2Parameters.Enable, "On", ""},
                                        {p.layer2Parameters.Level, "Level", "%"},
                                        {p.layer2Parameters.DetuneSemi, "Semi", ""},
                                        {p.layer2Parameters.FilterType, "Filter", ""}});
      expectEquals(panel.itemCount(), 4);
      expect(dynamic_cast<SwitchButton*>(&panel.item(0)) != nullptr);
      expect(dynamic_cast<TextSlider*>(&panel.item(1)) != nullptr);
      expect(dynamic_cast<TextSlider*>(&panel.item(2)) != nullptr);
      expect(dynamic_cast<TextSelector*>(&panel.item(3)) != nullptr);
      panel.setLabelWidth(100);
      panel.setBounds(0, 0, 200, 200);
      render(panel);

      // ホストからの変更は定期同期でウィジェットに出る
      sana_test::setParam(p, "L2_LAYER_LEVEL", 25.0f);
      panel.item(1).syncFromParameter();
      expectEquals((float)dynamic_cast<TextSlider&>(panel.item(1)).slider.getValue(), 25.0f);
    }

    beginTest("Knob panels put rows on top and the sliders as knobs in a grid below (G24)");
    {
      PluginProcessor p;
      ParameterListPanel panel("TEST", {{p.layer2Parameters.Enable, "On", ""},
                                        {p.layer2Parameters.Level, "Level", "%"},
                                        {p.layer2Parameters.DetuneSemi, "Semi", ""},
                                        {p.layer2Parameters.FilterType, "Filter", ""},
                                        {p.layer2Parameters.Pan, "Pan", ""},
                                        {p.layer2Parameters.DetuneCent, "Cent", ""}});
      const int plainHeight = panel.preferredHeight();
      expectEquals(plainHeight, BaseComponent::heightFor(6));
      panel.setKnobs(true);
      expect(panel.hasKnobs());
      // スイッチ・選択欄は行のまま、スライダー 4 つは 3 列のつまみ 2 段
      expect(!dynamic_cast<TextSlider&>(panel.item(1)).slider.isHorizontal());
      expect(dynamic_cast<TextSlider&>(panel.item(1)).isKnob());
      expectEquals(panel.preferredHeight(), BaseComponent::heightFor(2) + 2 * sana_gui::KNOB_H);
      panel.setBounds(0, 0, 300, panel.preferredHeight());
      const auto sw = panel.item(0).getBounds();
      const auto selector = panel.item(3).getBounds();
      const auto first = panel.item(1).getBounds();
      const auto second = panel.item(2).getBounds();
      const auto fourth = panel.item(5).getBounds();
      expect(selector.getY() > sw.getY() && first.getY() >= selector.getBottom(), "knobs come after the rows");
      expectEquals(second.getY(), first.getY());
      expect(second.getX() > first.getX(), "knobs sit side by side");
      expectEquals(fourth.getX(), first.getX());
      expectEquals(fourth.getY(), first.getY() + sana_gui::KNOB_H);
      expect(panel.getLocalBounds().contains(fourth), "the last knob fits in the preferred height");
      render(panel);
      panel.setKnobs(false);
      expect(dynamic_cast<TextSlider&>(panel.item(1)).slider.isHorizontal());
      // 値の欄も左に戻り、地の色はテーマのもの
      expect(dynamic_cast<TextSlider&>(panel.item(1)).slider.getTextBoxPosition() == Slider::TextBoxLeft);
      expect(!dynamic_cast<TextSlider&>(panel.item(1)).slider.isColourSpecified(Slider::textBoxBackgroundColourId));
      expectEquals(panel.preferredHeight(), plainHeight);

      // エフェクトの画面のパネルはつまみ
      TempDir tmp;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      for (auto box : {Box::Circuit, Box::Chorus, Box::Echo, Box::Reverb, Box::Out}) {
        auto* effect = dynamic_cast<ParameterListPanel*>(&editor.effectsPage().panel(box));
        expect(effect != nullptr && effect->hasKnobs(), "effects panels use knobs");
      }

      // レイヤーと設定の画面もつまみ（G26）。どのパネルも画面に、どの項目もパネルに収まる
      for (Component* page : {(Component*)&editor.layerPage(), (Component*)&editor.settingsPage()}) {
        expect(!page->getLocalBounds().isEmpty());
        int panels = 0;
        for (auto* child : page->getChildren()) {
          auto* list = dynamic_cast<ParameterListPanel*>(child);
          if (list == nullptr) {
            continue;
          }
          ++panels;
          expect(list->hasKnobs(), page->getName() + " panels use knobs");
          expect(page->getLocalBounds().contains(list->getBounds()), page->getName() + ": a panel fits in the page");
          expect(list->getHeight() >= list->preferredHeight(), page->getName() + ": a panel gets its full height");
          for (int i = 0; i < list->shownCount(); ++i) {
            expect(list->getLocalBounds().contains(list->item(i).getBounds()), page->getName() + ": an item fits in its panel");
          }
        }
        expect(panels >= 3, "the page has its panels");
      }
    }

    beginTest("Knobs can sit to the right of the rows (G26)");
    {
      PluginProcessor p;
      ParameterListPanel panel("TEST", {{p.vibratoParameters.VibratoEnable, "On", ""},
                                        {p.vibratoParameters.VibratoAmount, "Depth", ""},
                                        {p.vibratoParameters.VibratoSpeed, "Speed", "Hz"},
                                        {p.vibratoParameters.VibratoAttackDeleySwitch, "Delay", ""},
                                        {p.vibratoParameters.VibratoAttackTime, "Time", "sec"}});
      panel.setKnobs(true, 3, 80, 70);
      // 行 2 つ（48）よりつまみ 1 段（80）が高いので、高さはつまみで決まる
      expectEquals(panel.preferredHeight(), BaseComponent::heightFor(0) + 80);
      panel.setBounds(0, 0, 300, panel.preferredHeight());
      const auto sw = panel.item(0).getBounds();
      const auto delay = panel.item(3).getBounds();
      const auto depth = panel.item(1).getBounds();
      const auto time = panel.item(4).getBounds();
      expectEquals(sw.getWidth(), 70);
      expectEquals(delay.getY(), sw.getBottom());
      expect(depth.getX() >= sw.getRight() && depth.getY() == sw.getY(), "knobs start to the right of the rows, at the top");
      expectEquals(time.getY(), depth.getY());
      expect(panel.getLocalBounds().contains(time), "the last knob fits");
      // 行かつまみの片方しかなければ、ふつうの並べ方
      ParameterListPanel knobsOnly("TEST", {{p.vibratoParameters.VibratoAmount, "Depth", ""}});
      knobsOnly.setKnobs(true, 3, 80, 70);
      expectEquals(knobsOnly.preferredHeight(), BaseComponent::heightFor(0) + 80);
      render(panel);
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

    beginTest("A knob gesture is one undo, and patch edits are not recorded twice");
    {
      PluginProcessor p;
      auto& patch = p.getPatch();
      juce::RangedAudioParameter* mix = p.chorusParameters.Mix;
      const float before = mix->getValue();
      const float after = mix->convertTo0to1(42.0f);
      patch.undoManager().clearUndoHistory();
      mix->beginChangeGesture();
      mix->setValueNotifyingHost(mix->convertTo0to1(20.0f));  // ドラッグの途中
      mix->setValueNotifyingHost(after);
      mix->endChangeGesture();
      expect(patch.undo());
      expectWithinAbsoluteError(mix->getValue(), before, 1.0e-6f);
      expect(!patch.undo(), "one transaction per gesture");
      expect(patch.redo());
      expectWithinAbsoluteError(mix->getValue(), after, 1.0e-6f);

      // 値が変わらないジェスチャー（クリックだけ）は残さない
      patch.undoManager().clearUndoHistory();
      mix->beginChangeGesture();
      mix->endChangeGesture();
      expect(!patch.undoManager().canUndo());

      // パッチ経由の変更（AI の適用など）は 1 回だけ
      patch.beginTransaction("Set");
      patch.setParameter(*mix, before);
      expect(patch.undo());
      expect(!patch.undo());
    }

    beginTest("The preset name gets a star after an edit, until the sound is loaded or saved");
    {
      PluginProcessor p;
      expect(!p.isModified());
      sana_test::setParam(p, "CHORUS_MIX", 33.0f);
      expect(p.isModified());
      p.loadFactoryPreset(1);
      expect(!p.isModified());
      StepTable::Table table;
      table.rows[(size_t)RowKind::Volume].steps = {15, 3};
      p.getPatch().setLayerTable(0, table);
      expect(p.isModified());
      p.setPresetSource("Mine", File());
      expect(!p.isModified());
      MemoryBlock state;
      p.getStateInformation(state);
      PluginProcessor q;
      q.setStateInformation(state.getData(), (int)state.getSize());
      expect(!q.isModified(), "a restored project is not shown as edited");
    }

    beginTest("Wave page: the step count follows the shown row, L2 can be turned on from it");
    {
      PluginProcessor p;
      sana_gui::Places places;
      sana_gui::WavePage page(p, places);
      page.setBounds(0, 0, 570, 420);
      StepTable::Table table;
      table.rows[(size_t)RowKind::Volume].steps.assign(16, 10);
      table.rows[(size_t)RowKind::Pitch].steps.assign(4, 0);
      p.getPatch().setLayerTable(0, table);
      page.selectRow(RowKind::Pitch);
      page.refreshFromPatch();
      expectEquals(page.stepsControl().text(), String(4));
      page.changeStepCount(+1);
      const auto data = p.getPatch().snapshot();
      const int next = SimpleSteps::nextStepCount(4, +1);
      expectEquals((int)data.layers[0].table.row(RowKind::Pitch).steps.size(), next);
      expectEquals((int)data.layers[0].table.row(RowKind::Volume).steps.size(), 16, "the other rows keep their count");

      // L2 がオフなら「オンにする」が出て、押すとオン（Undo 1 回）
      sana_test::setParam(p, "L2_LAYER_ENABLE", 0.0f);
      page.showLayer(1);
      expect(page.enableLayerButton().isVisible());
      p.getPatch().undoManager().clearUndoHistory();
      page.enableLayerButton().onClick();
      expect(p.layer2Parameters.Enable->get());
      expect(!page.enableLayerButton().isVisible());
      expect(p.getPatch().undo());
      expect(!p.layer2Parameters.Enable->get());
      page.showLayer(0);
      expect(!page.enableLayerButton().isVisible(), "L1 is on");
    }

    beginTest("Settings: portamento time is dimmed unless voicing is PORTAMENTO; the flow map focus clears");
    {
      TempDir tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.dir.getChildFile("editor.xml"));
      auto& panel = editor.settingsPage().panel(0);
      p.voicingParameters.VoicingSwitch->setValueNotifyingHost(
          p.voicingParameters.VoicingSwitch->convertTo0to1((float)VOICING_POLY));
      panel.updateState();
      expect(!panel.itemActive(1));
      expect(panel.itemActive(0));
      p.voicingParameters.VoicingSwitch->setValueNotifyingHost(
          p.voicingParameters.VoicingSwitch->convertTo0to1((float)VOICING_PORTAMENTO));
      panel.updateState();
      expect(panel.itemActive(1));

      editor.showBox(Box::Reverb);
      expect(editor.flowMap().focus() == Box::Reverb);
      editor.showScreen(Screen::Layer);
      expect(editor.flowMap().focus() == Box::Count, "no stale frame on the layer screen");
      render(editor);
    }
  }
};

static PagesTests pagesTests;
