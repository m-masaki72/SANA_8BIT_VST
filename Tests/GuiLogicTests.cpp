#include <JuceHeader.h>

#include "TestHelpers.h"
#include "EditorGUI.h"
#include "GUI/AiBar.h"
#include "GUI/Console.h"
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

template <typename T>
T* findFirst(Component& root) {
  for (auto* child : root.getChildren()) {
    if (auto* found = dynamic_cast<T*>(child)) {
      return found;
    }
    if (auto* found = findFirst<T>(*child)) {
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
          // 配線は透明（描かない）か薄い色
          expect(colour.isOpaque() || colourId == sana_gui::traceColourId,
                 sana_gui::themeName(id) + " " + String::toHexString(colourId));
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

      // 選べるテーマ: 筐体の字・キーの字・液晶の字が読める。液晶の中でも L1 と L2 を見分けられる
      const auto apart = [](Colour a, Colour b) {
        return std::abs(a.getPerceivedBrightness() - b.getPerceivedBrightness());
      };
      for (const auto id : sana_gui::CONSOLE_THEMES) {
        const auto t = sana_gui::themeOf(id);
        const auto themeLabel = sana_gui::themeName(id);
        expect(sana_gui::isConsoleTheme(id) && sana_gui::themeFromName(themeLabel) == id, themeLabel);
        expect(apart(t.silk, t.shell) > 0.4f && apart(t.silk, t.tray) > 0.4f, themeLabel + " silk");
        expect(apart(t.keyText, t.keyBottom) > 0.3f && apart(t.keyOnText, t.keyOn) > 0.3f, themeLabel + " keys");
        expect(apart(t.light, t.lcd) > 0.4f && apart(t.lightText, t.lcd) > 0.4f, themeLabel + " lcd");
        expect(apart(t.flowLine, t.tray) > 0.2f && apart(t.mark, t.tray) > 0.3f, themeLabel + " tray");
        const auto s = sana_gui::onScreen(t);
        expect(s.layer1 != s.layer2 && s.layer1 != s.ai && s.layer2 != s.ai, themeLabel + " screen accents");
      }
      expect(!sana_gui::isConsoleTheme(sana_gui::ThemeId::Purple));
    }

    beginTest("Switching the theme recolours the open editor and is remembered");
    {
      PluginProcessor p;
      const auto file = File::getSpecialLocation(File::tempDirectory)
                            .getChildFile("sana_theme_" + String::toHexString(Random::getSystemRandom().nextInt()) + ".xml");
      {
        EditorGUI editor(p, file);
        const auto shell = sana_gui::colourOf(editor, sana_gui::shellColourId);
        auto s = editor.settings();
        s.theme = sana_gui::ThemeId::Ivory;
        editor.applySettings(s);
        expect(sana_gui::colourOf(editor, sana_gui::shellColourId) != shell);
        expect(sana_gui::colourOf(editor, sana_gui::shellColourId) ==
               sana_gui::themeOf(sana_gui::ThemeId::Ivory).shell);
        Image img(Image::ARGB, editor.getWidth(), editor.getHeight(), true);
        Graphics g(img);
        editor.paintEntireComponent(g, true);
      }
      expect(sana_gui::EditorSettings::load(file).theme == sana_gui::ThemeId::Ivory);
      {
        EditorGUI editor(p, file);  // 次に開いたときも同じテーマ
        expect(sana_gui::colourOf(editor, sana_gui::shellColourId) ==
               sana_gui::themeOf(sana_gui::ThemeId::Ivory).shell);
      }
      file.deleteFile();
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
      // 切り替えのボタンは Toggle（Action のキーは面も字も切り替えの状態を見ない）
      sana_gui::setButtonRole(button, sana_gui::ButtonRole::Toggle);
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

      // カートリッジ（音色名）: 枠の中に描き、ラベルの番号で絵が変わる（G24）
      TextButton cartridge("Initial Program");
      cartridge.setLookAndFeel(&lf);
      sana_gui::setButtonRole(cartridge, sana_gui::ButtonRole::Cartridge);
      cartridge.getProperties().set(sana_gui::CARTRIDGE_TAG_PROPERTY, "P01");
      cartridge.getProperties().set(sana_gui::CARTRIDGE_COUNT_PROPERTY, "/20");
      cartridge.setBounds(0, 0, 300, 32);
      const auto p01 = render(cartridge);
      cartridge.getProperties().set(sana_gui::CARTRIDGE_TAG_PROPERTY, "U03");
      const auto u03 = render(cartridge);
      expect(outsideIsEmpty(p01, 300, 32));
      expect(!same(p01, u03), "the cartridge label shows the number");
      cartridge.setLookAndFeel(nullptr);

      // 画面の中のつまみ（LCD の点の弧）とステッカー
      {
        Image lcd(Image::ARGB, 60, 60, true);
        {
          Graphics g(lcd);
          sana_gui::console::drawLcdKnob(g, {0.0f, 0.0f, 60.0f, 60.0f}, 0.5f, 1.2f * MathConstants<float>::pi,
                                         2.8f * MathConstants<float>::pi, Colours::lime, Colours::darkgreen, true);
        }
        // Graphics を閉じてから読む（JUCE 8 は閉じたときに画像へ書き出す）
        expect(lcd.getPixelAt(30, 30).getAlpha() != 0, "the knob has a centre dot");
        Graphics g(lcd);
        sana_gui::console::drawSticker(g, {5.0f, 20.0f, 50.0f, 16.0f}, "CHIP", Colours::white, Colours::black, 4.0f);
        sana_gui::console::drawSticker(g, {0.0f, 0.0f, 3.0f, 3.0f}, "8BIT", Colours::orange, Colours::black, -12.0f, true);
      }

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

    // SANA_SCREENSHOT_DIR を付けたときだけ、各画面を 2 倍の PNG で書き出す（デザインの見直し用。通常のテストでは何もしない）。
    // SANA_SCREENSHOT_ALL も付けると、プリセット・行・箱・AI・日本語・等倍まで撮る（隅々までのレビュー用）
    const auto shotDir = SystemStats::getEnvironmentVariable("SANA_SCREENSHOT_DIR", {});
    if (shotDir.isNotEmpty()) {
      beginTest("Screenshots of every screen");
      const File dir(shotDir);
      dir.createDirectory();
      const auto settings = File::getSpecialLocation(File::tempDirectory)
                                .getChildFile("sana_shot_" + String::toHexString(Random::getSystemRandom().nextInt()) + ".xml");
      const bool all = SystemStats::getEnvironmentVariable("SANA_SCREENSHOT_ALL", {}).isNotEmpty();
      const std::pair<sana_gui::Screen, const char*> screens[] = {{sana_gui::Screen::Wave, "wave"},
                                                                  {sana_gui::Screen::Layer, "layer"},
                                                                  {sana_gui::Screen::Effects, "effects"},
                                                                  {sana_gui::Screen::Settings, "settings"}};
      const std::pair<StepTable::RowKind, const char*> rows[] = {{StepTable::RowKind::Volume, "volume"},
                                                                 {StepTable::RowKind::Pitch, "pitch"},
                                                                 {StepTable::RowKind::Wave, "wave"},
                                                                 {StepTable::RowKind::Arpeggio, "arp"}};
      const std::pair<sana_gui::Box, const char*> boxes[] = {
          {sana_gui::Box::Mixer, "mixer"}, {sana_gui::Box::Circuit, "circuit"}, {sana_gui::Box::Chorus, "chorus"},
          {sana_gui::Box::Echo, "echo"},   {sana_gui::Box::Reverb, "reverb"},   {sana_gui::Box::Out, "out"}};

      // プリセットごとにエディタを作り直す（テストの中では画面の更新が走らないので、作るときの状態で撮る）
      const auto withEditor = [&](int program, const std::function<void(EditorGUI&, const std::function<void(const String&, float)>&)>& body) {
        PluginProcessor p;
        if (program > 0) {
          p.setCurrentProgram(program);
        }
        EditorGUI editor(p, settings);
        const auto shot = [&](const String& shotName, float scale) {
          const auto img = editor.createComponentSnapshot(editor.getLocalBounds(), true, scale);
          const auto file = dir.getChildFile(shotName + ".png");
          file.deleteFile();
          FileOutputStream out(file);
          PNGImageFormat png;
          expect(out.openedOk() && png.writeImageToStream(img, out));
        };
        body(editor, shot);
      };
      const auto wavePage = [](EditorGUI& editor) {
        return dynamic_cast<sana_gui::WavePage*>(findByName(editor, "WavePage"));
      };

      withEditor(0, [&](EditorGUI& editor, const auto& shot) {
        for (const auto& [screen, shotName] : screens) {
          editor.showScreen(screen);
          shot(String("screen_") + shotName, 2.0f);
        }
        // 波形の行（型を選んで塗る画面）
        editor.showScreen(sana_gui::Screen::Wave);
        if (auto* page = wavePage(editor)) {
          page->selectRow(StepTable::RowKind::Wave);
          shot("screen_wave_row", 2.0f);
        }
        // 鍵盤を押したところ（白鍵 C・E・G と黒鍵 A#）
        auto& keys = static_cast<PluginProcessor*>(editor.getAudioProcessor())->getKeyboardState();
        for (const int note : {60, 64, 67, 70}) {
          keys.noteOn(1, note, 1.0f);
        }
        shot("screen_keys_down", 2.0f);
        keys.allNotesOff(1);

        // テーマごと（波形とエフェクトの画面）
        for (const auto theme : sana_gui::CONSOLE_THEMES) {
          if (theme == sana_gui::DEFAULT_THEME) {
            continue;
          }
          auto s = editor.settings();
          s.theme = theme;
          editor.applySettings(s);
          const auto themeKey = sana_gui::themeName(theme).fromLastOccurrenceOf(" ", false, false).toLowerCase();
          editor.showScreen(sana_gui::Screen::Wave);
          shot("theme_" + themeKey + "_wave", 2.0f);
          editor.showScreen(sana_gui::Screen::Effects);
          shot("theme_" + themeKey + "_effects", 2.0f);
        }
        auto s = editor.settings();
        s.theme = sana_gui::DEFAULT_THEME;
        editor.applySettings(s);
      });

      if (all) {
        const int chordArp = 13, c64Pad = 15, chipKick = 17;
        // 中身の多いプリセットで、行・レイヤー・箱を全部
        withEditor(chordArp, [&](EditorGUI& editor, const auto& shot) {
          for (int layer = 0; layer < 2; ++layer) {
            editor.showScreen(sana_gui::Screen::Wave);
            if (auto* page = wavePage(editor)) {
              editor.showBox(layer == 0 ? sana_gui::Box::Layer1 : sana_gui::Box::Layer2);  // タブのボタンや FlowMap の枠もそろう
              for (const auto& [row, rowName] : rows) {
                page->selectRow(row);
                shot("full_chordarp_wave_l" + String(layer + 1) + "_" + rowName, 2.0f);
              }
              page->selectRow(StepTable::RowKind::Volume);
              editor.showBox(sana_gui::Box::Layer1);
            }
          }
          editor.showScreen(sana_gui::Screen::Layer);
          shot("full_chordarp_layer", 2.0f);
          for (const auto& [box, boxName] : boxes) {
            editor.showBox(box);
            shot(String("full_chordarp_box_") + boxName, 2.0f);
          }
          editor.showScreen(sana_gui::Screen::Settings);
          shot("full_chordarp_settings", 2.0f);
          // 等倍（実際の画面の大きさ）
          for (const auto& [screen, shotName] : screens) {
            editor.showScreen(screen);
            shot(String("full_1x_") + shotName, 1.0f);
          }
        });
        withEditor(c64Pad, [&](EditorGUI& editor, const auto& shot) {
          editor.showScreen(sana_gui::Screen::Wave);
          shot("full_c64pad_wave", 2.0f);
          editor.showScreen(sana_gui::Screen::Layer);
          shot("full_c64pad_layer", 2.0f);
          editor.showScreen(sana_gui::Screen::Effects);
          shot("full_c64pad_effects", 2.0f);
        });
        withEditor(chipKick, [&](EditorGUI& editor, const auto& shot) {
          editor.showScreen(sana_gui::Screen::Wave);
          shot("full_chipkick_wave", 2.0f);
          if (auto* page = wavePage(editor)) {
            page->selectRow(StepTable::RowKind::Pitch);
            shot("full_chipkick_wave_pitch", 2.0f);
            page->selectRow(StepTable::RowKind::Wave);
            shot("full_chipkick_wave_wave", 2.0f);
          }
        });

        // AI: チャットで質問した後、提案を貼った後（音全体）、2 案目を聴いているところ、この画面の範囲で貼ったとき
        withEditor(chordArp, [&](EditorGUI& editor, const auto& shot) {
          auto* bar = findFirst<sana_gui::AiBar>(editor);
          if (bar == nullptr) {
            logMessage("AiBar not found; AI shots skipped");
            return;
          }
          editor.showScreen(sana_gui::Screen::Wave);
          bar->send("where is portamento?");
          shot("full_ai_help", 2.0f);
          const char* const answer = R"({"proposals": [
              {"name": "Bright", "explanation": "brighter lead with a short pluck",
               "oscillators": [{"layer": 1, "palette": ["Square25", null],
                                "rows": [{"row": "volume", "steps": [15, 12, 9, 6]}]}]},
              {"name": "Soft", "explanation": "soft pad with chorus and a little room",
               "effects": {"reverb": {"mix": 20}, "chorus": {"mix": 35}}},
              {"name": "Odd", "explanation": "odd wobbly echo", "layers": {"master": {"volume": 40}},
               "effects": {"echo": {"wobble": 1}}}]})";
          bar->setAll(true);
          bar->pasteText(answer);
          shot("full_ai_proposals", 2.0f);
          bar->select(1);
          shot("full_ai_proposal2", 2.0f);
          editor.showScreen(sana_gui::Screen::Effects);
          shot("full_ai_proposal2_effects", 2.0f);
          bar->discardAll();
          editor.showScreen(sana_gui::Screen::Wave);
          bar->setAll(false);
          bar->pasteText(answer);
          shot("full_ai_proposals_scoped", 2.0f);
          bar->discardAll();
        });

        // 日本語（文字は作るときに決まるので、エディタを作り直す）
        sana_gui::forceJapanese(1);
        withEditor(chordArp, [&](EditorGUI& editor, const auto& shot) {
          for (const auto& [screen, shotName] : screens) {
            editor.showScreen(screen);
            shot(String("full_ja_") + shotName, 2.0f);
            shot(String("full_ja_1x_") + shotName, 1.0f);  // README 用の等倍
          }
          editor.showScreen(sana_gui::Screen::Wave);
          if (auto* page = wavePage(editor)) {
            page->selectRow(StepTable::RowKind::Wave);
            shot("full_ja_wave_row", 2.0f);
            page->selectRow(StepTable::RowKind::Volume);
          }
          if (auto* bar = findFirst<sana_gui::AiBar>(editor)) {
            bar->send(String::fromUTF8("ポルタメントはどこ？"));
            shot("full_ja_ai_help", 2.0f);
          }
        });
        sana_gui::forceJapanese(0);  // テストは英語で確かめる（TestMain と同じ）
      }
      settings.deleteFile();
    }
  }
};

static GuiLogicTests guiLogicTests;
