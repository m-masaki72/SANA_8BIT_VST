// 画面の設定（拡大率・テーマ・表示の切り替え）と、テーマの色 ID のテスト
#include <JuceHeader.h>

#include "EditorGUI.h"
#include "GUI/EditorSettings.h"
#include "GUI/Theme.h"
#include "TestHelpers.h"

using sana_gui::EditorSettings;
using sana_gui::ThemeId;

namespace {
// テストごとに使い捨てる設定ファイル
struct TempSettingsFile {
  TempSettingsFile()
      : dir(File::getSpecialLocation(File::tempDirectory)
                .getChildFile("SANA_8bit_Tests_" + String::toHexString(Random::getSystemRandom().nextInt64()))) {}
  ~TempSettingsFile() { dir.deleteRecursively(); }
  File file() const { return dir.getChildFile("editor.xml"); }
  File dir;
};

void render(Component& c) {
  Image img(Image::ARGB, jmax(1, c.getWidth()), jmax(1, c.getHeight()), true);
  Graphics g(img);
  c.paintEntireComponent(g, true);
}
}  // namespace

class EditorSettingsTests : public UnitTest {
 public:
  EditorSettingsTests() : UnitTest("Editor settings", "GUI") {}

  void runTest() override {
    beginTest("Settings survive an XML round trip");
    {
      EditorSettings s;
      s.scale = 1.5f;
      s.theme = ThemeId::GameBoy;
      s.showScope = false;
      s.showKeyboard = false;
      s.setMoreOpen(0, true);
      s.setMoreOpen(4, true);
      const auto xml = s.toXml();
      expect(EditorSettings::fromXml(xml.get()) == s);
      expect(s.moreOpen(0) && s.moreOpen(4) && !s.moreOpen(1));
      s.setMoreOpen(0, false);
      expect(!s.moreOpen(0) && s.moreOpen(4));
      s.setMoreOpen(99, true);
      s.setMoreOpen(-1, true);
      expect(!s.moreOpen(99) && !s.moreOpen(-1));
    }

    beginTest("The More toggle is remembered per box and survives reopening the editor");
    {
      TempSettingsFile tmp;
      PluginProcessor p;
      {
        EditorGUI editor(p, tmp.file());
        editor.showBox(sana_gui::Box::Chorus);
        auto* chorus = editor.boxPage(sana_gui::Box::Chorus);
        expect(chorus != nullptr && !chorus->expanded());
        chorus->moreButton().onClick();
        editor.showBox(sana_gui::Box::Layer2);
        editor.oscillatorPage().moreButton().onClick();
        expect(editor.oscillatorPage().expanded());
        editor.showBox(sana_gui::Box::Layer1);
        expect(!editor.oscillatorPage().expanded(), "L1 keeps its own state");
      }
      const auto saved = EditorSettings::load(tmp.file());
      expect(saved.moreOpen((int)sana_gui::Box::Chorus) && saved.moreOpen((int)sana_gui::Box::Layer2));
      expect(!saved.moreOpen((int)sana_gui::Box::Layer1) && !saved.moreOpen((int)sana_gui::Box::Reverb));
      EditorGUI editor(p, tmp.file());
      expect(editor.boxPage(sana_gui::Box::Chorus)->expanded());
      expect(!editor.boxPage(sana_gui::Box::Reverb)->expanded());
      editor.showBox(sana_gui::Box::Layer2);
      expect(editor.oscillatorPage().expanded());
    }

    beginTest("Out of range, missing or broken values fall back safely");
    {
      XmlElement xml("SANA_EDITOR");
      xml.setAttribute("scale", 5.0);
      xml.setAttribute("theme", "no such theme");
      const auto s = EditorSettings::fromXml(&xml);
      expectEquals(s.scale, EditorSettings::MAX_SCALE);
      expect(s.theme == sana_gui::DEFAULT_THEME);
      expect(s.showScope && s.showKeyboard);

      xml.setAttribute("scale", 0.1);
      expectEquals(EditorSettings::fromXml(&xml).scale, EditorSettings::MIN_SCALE);
      xml.setAttribute("scale", "nan");
      expectEquals(EditorSettings::fromXml(&xml).scale, 1.0f);
      xml.setAttribute("moreBoxes", -1);
      expectEquals(EditorSettings::fromXml(&xml).moreBoxes, 0xffff);

      XmlElement other("SOMETHING_ELSE");
      other.setAttribute("scale", 2.0);
      expect(EditorSettings::fromXml(&other) == EditorSettings{});
      expect(EditorSettings::fromXml(nullptr) == EditorSettings{});

      TempSettingsFile tmp;
      expect(EditorSettings::load(tmp.file()) == EditorSettings{}, "missing file");
      expect(tmp.dir.createDirectory());
      expect(tmp.file().replaceWithText("<not xml"));
      expect(EditorSettings::load(tmp.file()) == EditorSettings{}, "broken file");
    }

    beginTest("Settings are saved to and loaded from a file");
    {
      TempSettingsFile tmp;
      EditorSettings s;
      s.scale = 1.25f;
      s.theme = ThemeId::Dark;
      s.showKeyboard = false;
      expect(s.save(tmp.file()), "creates the folder and writes");
      expect(EditorSettings::load(tmp.file()) == s);
    }

    beginTest("Every theme has its own colours and names round trip");
    {
      for (int i = 0; i < sana_gui::THEME_COUNT; ++i) {
        const auto id = (ThemeId)i;
        expect(sana_gui::themeFromName(sana_gui::themeName(id)) == id);
        for (int j = i + 1; j < sana_gui::THEME_COUNT; ++j) {
          expect(sana_gui::themeOf(id).background != sana_gui::themeOf((ThemeId)j).background);
        }
      }
      // 既定は SANA Night。v2 と同じ色は SANA Purple に残る
      expect(sana_gui::DEFAULT_THEME == ThemeId::Night);
      expect(sana_gui::themeOf(ThemeId::Night).background == Colour(0xff17142b));
      const auto t = sana_gui::themeOf(ThemeId::Purple);
      expect(t.background == Colour(60, 14, 60));
      expect(t.panelOutline == Colours::orange);
      expect(t.accent == Colours::lime);
      expect(t.scopeLine == Colours::cyan);
    }

    beginTest("Components outside the editor fall back to the default theme");
    {
      Component lone;
      expect(sana_gui::colourOf(lone, sana_gui::backgroundColourId) == sana_gui::themeOf(sana_gui::DEFAULT_THEME).background);

      sana_gui::SanaLookAndFeel laf(ThemeId::GameBoy);
      lone.setLookAndFeel(&laf);
      expect(sana_gui::colourOf(lone, sana_gui::backgroundColourId) == sana_gui::themeOf(ThemeId::GameBoy).background);
      lone.setLookAndFeel(nullptr);
    }

    beginTest("Editor size follows the scale and keyboard settings, and is saved");
    {
      TempSettingsFile tmp;
      PluginProcessor p;
      {
        EditorGUI editor(p, tmp.file());
        expectEquals(editor.getWidth(), EditorGUI::BASE_WIDTH);
        expectEquals(editor.getHeight(), EditorGUI::BASE_HEIGHT + EditorGUI::KEY_HEIGHT);
        expect(!tmp.file().exists(), "nothing is written until something changes");

        auto s = editor.settings();
        s.scale = 1.5f;
        editor.applySettings(s);
        expectEquals(editor.getWidth(), 1440);
        expectEquals(editor.getHeight(), (EditorGUI::BASE_HEIGHT + EditorGUI::KEY_HEIGHT) * 3 / 2);

        s.showKeyboard = false;
        s.showScope = false;
        s.theme = ThemeId::NES;
        editor.applySettings(s);
        expectEquals(editor.getHeight(), EditorGUI::BASE_HEIGHT * 3 / 2);
        expect(editor.findColour(sana_gui::backgroundColourId) == sana_gui::themeOf(ThemeId::NES).background);
        render(editor);

        s.scale = 9.0f;  // 範囲外は端に寄せる
        editor.applySettings(s);
        expectEquals(editor.settings().scale, EditorSettings::MAX_SCALE);
      }
      // 開き直すと前の設定のまま
      EditorGUI reopened(p, tmp.file());
      expectEquals(reopened.settings().scale, EditorSettings::MAX_SCALE);
      expect(reopened.settings().theme == ThemeId::NES);
      expect(!reopened.settings().showKeyboard && !reopened.settings().showScope);
      expectEquals(reopened.getWidth(), EditorGUI::BASE_WIDTH * 2);
    }

    beginTest("Flow bar boxes switch the screen and every theme renders");
    {
      TempSettingsFile tmp;
      PluginProcessor p;
      EditorGUI editor(p, tmp.file());
      using sana_gui::Box;
      expect(editor.currentBox() == Box::Layer1);
      expect(editor.oscillatorPage().isVisible() && editor.oscillatorPage().currentLayer() == 0);
      for (int i = 0; i < sana_gui::BOX_COUNT; ++i) {
        const auto box = (Box)i;
        editor.showBox(box);
        expect(editor.currentBox() == box);
        expect(editor.flowBar().selected() == box);
        const bool layer = box == Box::Layer1 || box == Box::Layer2;
        expect(editor.oscillatorPage().isVisible() == layer);
        if (layer) {
          expectEquals(editor.oscillatorPage().currentLayer(), box == Box::Layer1 ? 0 : 1);
          expect(editor.boxPage(box) == nullptr);
        } else {
          expect(editor.boxPage(box) != nullptr && editor.boxPage(box)->isVisible());
        }
        for (int j = 0; j < sana_gui::BOX_COUNT; ++j) {
          if (j != i && editor.boxPage((Box)j) != nullptr) {
            expect(!editor.boxPage((Box)j)->isVisible());
          }
        }
        render(editor);
      }

      // 帯の箱を押すと画面が替わる
      auto& bar = editor.flowBar();
      const auto centre = bar.boxBounds(Box::Reverb).getCentre();
      bar.mouseDown(MouseEvent(Desktop::getInstance().getMainMouseSource(), centre.toFloat(), {}, 0.0f, 0.0f, 0.0f,
                               0.0f, 0.0f, &bar, &bar, Time::getCurrentTime(), centre.toFloat(), Time::getCurrentTime(),
                               1, false));
      expect(editor.currentBox() == Box::Reverb);
      for (int i = 0; i < sana_gui::THEME_COUNT; ++i) {
        auto s = editor.settings();
        s.theme = (ThemeId)i;
        editor.applySettings(s);
        render(editor);
      }
      editor.showBox(sana_gui::Box::Layer1);
      render(editor);
    }
  }
};

static EditorSettingsTests editorSettingsTests;
