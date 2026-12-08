#include <JuceHeader.h>

#include "TestHelpers.h"
#include "EditorGUI.h"
#include "GUI/Pages.h"
#include "GUI/ParametersComponent.h"
#include "GUI/Theme.h"

using namespace sana_test;

namespace {
// ホストへ通知された gesture の開始・終了を数える
struct GestureCounter : public AudioProcessorListener {
  void audioProcessorParameterChanged(AudioProcessor*, int, float) override { ++changes; }
  void audioProcessorChanged(AudioProcessor*, const ChangeDetails&) override {}
  void audioProcessorParameterChangeGestureBegin(AudioProcessor*, int) override { ++begins; }
  void audioProcessorParameterChangeGestureEnd(AudioProcessor*, int) override { ++ends; }
  int changes = 0;
  int begins = 0;
  int ends = 0;
};
// 名前で子孫の部品を探す
Component* findByName(Component& root, const String& name) {
  for (auto* child : root.getChildren()) {
    if (child->getName() == name) {
      return child;
    }
    if (auto* found = findByName(*child, name)) {
      return found;
    }
  }
  return nullptr;
}
}  // namespace

class GuiLogicTests : public UnitTest {
 public:
  GuiLogicTests() : UnitTest("GUI logic", "GUI") {}

  void runTest() override {
    beginTest("Every theme fills every SANA colour ID, and the layers differ in brightness");
    {
      for (int i = 0; i < sana_gui::THEME_COUNT; ++i) {
        const auto id = (sana_gui::ThemeId)i;
        const auto theme = sana_gui::themeOf(id);
        sana_gui::SanaLookAndFeel laf(id);
        for (int colourId = sana_gui::FIRST_COLOUR_ID; colourId <= sana_gui::LAST_COLOUR_ID; ++colourId) {
          expect(laf.isColourSpecified(colourId), sana_gui::themeName(id) + " " + String::toHexString(colourId));
          const auto colour = sana_gui::themeColour(theme, colourId);
          expect(colour.isOpaque(), sana_gui::themeName(id) + " " + String::toHexString(colourId));
          expect(laf.findColour(colourId) == colour);
        }
        // L1 と L2 は明るさでも見分けられる
        const float l1 = theme.layer1.getPerceivedBrightness();
        const float l2 = theme.layer2.getPerceivedBrightness();
        expect(std::abs(l1 - l2) > 0.05f || std::abs(theme.layer1.getHue() - theme.layer2.getHue()) > 0.2f,
               sana_gui::themeName(id));
        // 文字は背景から読める
        expect(std::abs(theme.text.getPerceivedBrightness() - theme.background.getPerceivedBrightness()) > 0.4f,
               sana_gui::themeName(id));
      }
      expect(sana_gui::layerColourId(0) == sana_gui::layer1AccentColourId);
    }

    beginTest("The embedded dot font loads and has Latin and Japanese glyphs");
    {
      const auto font = sana_gui::dotFont(16.0f);
      expect(font.getTypefaceName().containsIgnoreCase("DotGothic16"), font.getTypefaceName());
      expectWithinAbsoluteError(font.getHeight(), 16.0f, 0.01f);
      expectGreaterThan(GlyphArrangement::getStringWidth(font, "A1"), 0.0f);
      GlyphArrangement japanese;
      japanese.addLineOfText(font, String(CharPointer_UTF8("\xe3\x81\x82\xe3\x82\xa2\xe9\x9f\xb3")), 0.0f, 0.0f);
      expectEquals(japanese.getNumGlyphs(), 3);
      for (int i = 0; i < japanese.getNumGlyphs(); ++i) {
        expect(!japanese.getGlyph(i).isWhitespace());
        expectGreaterThan(japanese.getGlyph(i).getBounds().getWidth(), 0.0f);
      }
      expect(sana_gui::layerColourId(1) == sana_gui::layer2AccentColourId);
    }

    beginTest("setParameter wraps the write in a gesture unless one is active");
    {
      PluginProcessor p;
      GestureCounter counter;
      p.addListener(&counter);
      sana_gui::setParameter(p.chipOscParameters.VolumeLevel, -10.0f);
      expectEquals(counter.begins, 1);
      expectEquals(counter.ends, 1);
      sana_gui::setParameter(p.chipOscParameters.VolumeLevel, -12.0f, true);
      expectEquals(counter.begins, 1);
      expectEquals(counter.ends, 1);
      expectEquals(counter.changes, 2);
      p.removeListener(&counter);
      expectWithinAbsoluteError(p.chipOscParameters.VolumeLevel->get(), -12.0f, 1e-3f);
    }

    beginTest("Editor can be created, resized and destroyed repeatedly");
    {
      PluginProcessor p;
      p.setPlayConfigDetails(0, 2, 48000.0, 512);
      p.prepareToPlay(48000.0, 512);
      for (int i = 0; i < 3; ++i) {
        std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
        expect(editor != nullptr);
        expect(editor->getWidth() > 0 && editor->getHeight() > 0);
        editor->setSize(editor->getWidth(), editor->getHeight());
        Image img(Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        Graphics g(img);
        editor->paintEntireComponent(g, true);
      }
      p.releaseResources();
    }

    beginTest("Editor reflects parameter changes made by the host");
    {
      PluginProcessor p;
      std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
      setParam(p, "VOLUME", -5.0f);
      setParam(p, "VOICING_TYPE", 1.0f);
      Image img(Image::ARGB, editor->getWidth(), editor->getHeight(), true);
      Graphics g(img);
      editor->paintEntireComponent(g, true);
      expectWithinAbsoluteError(getParam(p, "VOLUME"), -5.0f, 1e-3f);
    }

    beginTest("The pixel-art widgets draw inside their bounds and show their state");
    {
      sana_gui::SanaLookAndFeel lf;
      // 部品を一回り大きい画像の真ん中に描き、外にはみ出していないか・状態で絵が変わるかを見る
      const auto render = [](Component& c) {
        constexpr int MARGIN = 8;
        Image img(Image::ARGB, c.getWidth() + MARGIN * 2, c.getHeight() + MARGIN * 2, true);
        Graphics g(img);
        g.setOrigin(MARGIN, MARGIN);
        c.paintEntireComponent(g, true);
        return img;
      };
      const auto outsideIsEmpty = [](const Image& img, int w, int h) {
        constexpr int MARGIN = 8;
        for (int y = 0; y < img.getHeight(); ++y) {
          for (int x = 0; x < img.getWidth(); ++x) {
            const bool inside = x >= MARGIN && y >= MARGIN && x < MARGIN + w && y < MARGIN + h;
            if (!inside && img.getPixelAt(x, y).getAlpha() != 0) {
              return false;
            }
          }
        }
        return true;
      };
      const auto same = [](const Image& a, const Image& b) {
        for (int y = 0; y < a.getHeight(); ++y) {
          for (int x = 0; x < a.getWidth(); ++x) {
            if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) {
              return false;
            }
          }
        }
        return true;
      };

      TextButton button("Wave");
      button.setLookAndFeel(&lf);
      button.setClickingTogglesState(true);
      button.setBounds(0, 0, 80, 24);
      const auto off = render(button);
      button.setToggleState(true, dontSendNotification);
      const auto on = render(button);
      expect(outsideIsEmpty(off, 80, 24) && outsideIsEmpty(on, 80, 24));
      expect(!same(off, on), "a toggled button looks different");
      button.setLookAndFeel(nullptr);

      ToggleButton toggle("Repeat");
      toggle.setLookAndFeel(&lf);
      toggle.setBounds(0, 0, 90, 20);
      const auto unticked = render(toggle);
      toggle.setToggleState(true, dontSendNotification);
      const auto ticked = render(toggle);
      expect(outsideIsEmpty(ticked, 90, 20));
      expect(!same(unticked, ticked), "a ticked box lights up");
      toggle.setLookAndFeel(nullptr);

      Slider slider(Slider::LinearHorizontal, Slider::TextBoxLeft);
      slider.setLookAndFeel(&lf);
      slider.setRange(0.0, 1.0);
      slider.setBounds(0, 0, 160, 20);
      slider.setValue(0.0, dontSendNotification);
      const auto low = render(slider);
      slider.setValue(1.0, dontSendNotification);
      const auto high = render(slider);
      expect(outsideIsEmpty(low, 160, 20) && outsideIsEmpty(high, 160, 20));
      expect(!same(low, high), "the meter cells follow the value");
      slider.setLookAndFeel(nullptr);

      Slider knob(Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox);
      knob.setLookAndFeel(&lf);
      knob.setRange(0.0, 1.0);
      knob.setBounds(0, 0, 40, 40);
      knob.setValue(0.0, dontSendNotification);
      const auto knobLow = render(knob);
      knob.setValue(1.0, dontSendNotification);
      const auto knobHigh = render(knob);
      expect(outsideIsEmpty(knobHigh, 40, 40));
      expect(!same(knobLow, knobHigh), "the knob points to the value");
      knob.setLookAndFeel(nullptr);

      ComboBox combo;
      combo.setLookAndFeel(&lf);
      combo.addItemList({"Square", "Triangle"}, 1);
      combo.setSelectedId(1, dontSendNotification);
      combo.setBounds(0, 0, 100, 22);
      expect(outsideIsEmpty(render(combo), 100, 22));
      combo.setLookAndFeel(nullptr);

      TextEditor editor;
      editor.setLookAndFeel(&lf);
      editor.setBounds(0, 0, 120, 24);
      editor.setText("hello");
      expect(outsideIsEmpty(render(editor), 120, 24));
      editor.setLookAndFeel(nullptr);

      // 小さすぎる部品・ツールチップ・メニューの行も落ちない
      TextButton tiny;
      tiny.setLookAndFeel(&lf);
      tiny.setBounds(0, 0, 3, 3);
      render(tiny);
      tiny.setLookAndFeel(nullptr);
      Image tip(Image::ARGB, 120, 30, true);
      {
        Graphics g(tip);
        lf.drawTooltip(g, "Tooltip", 120, 30);
        lf.drawPopupMenuItem(g, {0, 0, 120, 24}, false, true, true, true, false, "Item", {}, nullptr, nullptr);
      }
    }

    // SANA_SCREENSHOT_DIR を付けたときだけ、各画面を 2 倍の PNG で書き出す（デザインの見直し用。通常のテストでは何もしない）
    const auto shotDir = SystemStats::getEnvironmentVariable("SANA_SCREENSHOT_DIR", {});
    if (shotDir.isNotEmpty()) {
      beginTest("Screenshots of every screen");
      const File dir(shotDir);
      dir.createDirectory();
      const auto settings = File::getSpecialLocation(File::tempDirectory)
                                .getChildFile("sana_shot_" + String::toHexString(Random::getSystemRandom().nextInt()) + ".xml");
      {
        PluginProcessor p;
        EditorGUI editor(p, settings);
        const std::pair<sana_gui::Screen, const char*> screens[] = {{sana_gui::Screen::Wave, "wave"},
                                                                    {sana_gui::Screen::Layer, "layer"},
                                                                    {sana_gui::Screen::Effects, "effects"},
                                                                    {sana_gui::Screen::Settings, "settings"}};
        for (const auto& [screen, shotName] : screens) {
          editor.showScreen(screen);
          const auto img = editor.createComponentSnapshot(editor.getLocalBounds(), true, 2.0f);
          const auto file = dir.getChildFile(String("screen_") + shotName + ".png");
          file.deleteFile();
          FileOutputStream out(file);
          PNGImageFormat png;
          expect(out.openedOk() && png.writeImageToStream(img, out));
        }
        // 波形の行（型を選んで塗る画面）
        editor.showScreen(sana_gui::Screen::Wave);
        if (auto* page = dynamic_cast<sana_gui::WavePage*>(findByName(editor, "WavePage"))) {
          page->selectRow(StepTable::RowKind::Wave);
          const auto img = editor.createComponentSnapshot(editor.getLocalBounds(), true, 2.0f);
          const auto file = dir.getChildFile("screen_wave_row.png");
          file.deleteFile();
          FileOutputStream out(file);
          PNGImageFormat png;
          expect(out.openedOk() && png.writeImageToStream(img, out));
        }
      }
      settings.deleteFile();
    }
  }
};

static GuiLogicTests guiLogicTests;
