// 画面の設定（拡大率・鍵盤・キャラクターの声・AI の相手）と、テーマの色 ID のテスト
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
      s.showKeyboard = false;
      s.characterVoice = false;
      s.clickSound = false;
      s.aiAll = true;
      s.theme = sana_gui::ThemeId::Skeleton;
      const auto xml = s.toXml();
      expect(EditorSettings::fromXml(xml.get()) == s);
      expect(!(EditorSettings::fromXml(xml.get()) == EditorSettings{}));
    }

    beginTest("Out of range, missing or broken values fall back safely");
    {
      XmlElement xml("SANA_EDITOR");
      xml.setAttribute("scale", 5.0);
      xml.setAttribute("theme", "GameBoy");  // 前の版の値は読み飛ばす
      xml.setAttribute("showCharacter", 0);
      const auto s = EditorSettings::fromXml(&xml);
      expectEquals(s.scale, EditorSettings::MAX_SCALE);
      expect(s.showKeyboard && s.characterVoice && s.clickSound && s.aiAll);  // 無い項目は既定（AI は音全体）
      expect(s.theme == sana_gui::DEFAULT_THEME);
      xml.setAttribute("theme", "SANA Purple");  // 昔のテーマは選べない
      expect(EditorSettings::fromXml(&xml).theme == sana_gui::DEFAULT_THEME);
      xml.setAttribute("theme", "SANA Forest");
      expect(EditorSettings::fromXml(&xml).theme == sana_gui::ThemeId::Forest);

      xml.setAttribute("scale", 0.1);
      expectEquals(EditorSettings::fromXml(&xml).scale, EditorSettings::MIN_SCALE);
      xml.setAttribute("scale", "nan");
      expectEquals(EditorSettings::fromXml(&xml).scale, 1.0f);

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
      // 既定は SANA Handheld（紫の携帯ゲーム機）
      expect(sana_gui::DEFAULT_THEME == ThemeId::Handheld);
      expect(sana_gui::themeOf(ThemeId::Handheld).background == Colour(0xff463c96));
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
        expect(editor.findColour(sana_gui::backgroundColourId) == sana_gui::themeOf(sana_gui::DEFAULT_THEME).background);

        auto s = editor.settings();
        s.scale = 1.5f;
        editor.applySettings(s);
        expectEquals(editor.getWidth(), 1440);
        expectEquals(editor.getHeight(), (EditorGUI::BASE_HEIGHT + EditorGUI::KEY_HEIGHT) * 3 / 2);

        s.showKeyboard = false;
        editor.applySettings(s);
        expectEquals(editor.getHeight(), EditorGUI::BASE_HEIGHT * 3 / 2);
        render(editor);

        s.scale = 9.0f;  // 範囲外は端に寄せる
        editor.applySettings(s);
        expectEquals(editor.settings().scale, EditorSettings::MAX_SCALE);
      }
      // 開き直すと前の設定のまま
      EditorGUI reopened(p, tmp.file());
      expectEquals(reopened.settings().scale, EditorSettings::MAX_SCALE);
      expect(!reopened.settings().showKeyboard);
      expectEquals(reopened.getWidth(), EditorGUI::BASE_WIDTH * 2);
    }
  }
};

static EditorSettingsTests editorSettingsTests;
