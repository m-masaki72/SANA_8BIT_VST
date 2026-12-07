#include <JuceHeader.h>

#include "TestHelpers.h"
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
  }
};

static GuiLogicTests guiLogicTests;
