// AI バー（§3）: 3 案の聴き比べ・適用 → Undo で完全に戻る・差分プレビュー・変更範囲・貼り付け用プロンプト
#include <JuceHeader.h>

#include "AiPrompt.h"
#include "AiSession.h"
#include "DSP/PresetFormat.h"
#include "EditorGUI.h"
#include "GUI/AiBar.h"
#include "GUI/EditorSettings.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

using namespace sana_test;
using StepTable::RowKind;

namespace {
const char* const ANSWER = R"({"proposals": [
    {"name": "Bright", "explanation": "brighter lead",
     "oscillators": [{"layer": 1, "palette": ["Square25", null],
                      "rows": [{"row": "volume", "steps": [15, 12, 9, 6]}]}]},
    {"name": "Soft", "explanation": "soft pad", "effects": {"reverb": {"mix": 20}, "chorus": {"mix": 35}}},
    {"name": "Odd", "explanation": "odd", "layers": {"master": {"volume": 40}},
     "effects": {"echo": {"wobble": 1}}}]})";

String stateOf(PluginProcessor& p) {
  MemoryBlock mb;
  p.getStateInformation(mb);
  return mb.toBase64Encoding();
}

std::vector<int> volumeSteps(PluginProcessor& p) {
  return p.getPatch().snapshot().layers[0].table.row(RowKind::Volume).steps;
}

struct TempFile {
  File file = File::getSpecialLocation(File::tempDirectory)
                  .getChildFile("sana_ai_" + String::toHexString(Random::getSystemRandom().nextInt()) + ".xml");
  ~TempFile() { file.deleteFile(); }
};
}  // namespace

class AiSessionTests : public UnitTest {
 public:
  AiSessionTests() : UnitTest("AI session", "GUI") {}

  void runTest() override {
    beginTest("Auditioning switches between the proposals and the original without touching the undo history");
    {
      PluginProcessor p;
      const auto original = stateOf(p);
      const auto originalVolume = volumeSteps(p);
      const float chorus = getParam(p, "CHORUS_MIX");
      AiSession session(p);
      expect(session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL).isEmpty());
      expectEquals(session.size(), 3);
      expectEquals(session.auditioning(), (int)AiSession::ORIGINAL);
      expectEquals(stateOf(p), original);  // 読んだだけでは変わらない

      session.audition(0);
      expect(volumeSteps(p) == std::vector<int>{15, 12, 9, 6});
      session.audition(1);
      expect(volumeSteps(p) == originalVolume);
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 35.0f, 1e-3f);
      session.audition(2);
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), chorus, 1e-3f);
      session.audition(AiSession::ORIGINAL);
      expectEquals(stateOf(p), original);
      expect(!p.getPatch().undoManager().canUndo());
    }

    beginTest("Only Apply tells the host (auditioning is never recorded as automation)");
    {
      struct HostSpy : AudioProcessorListener {
        int changes = 0;
        void audioProcessorParameterChanged(AudioProcessor*, int, float) override { ++changes; }
        void audioProcessorChanged(AudioProcessor*, const ChangeDetails&) override {}
      } host;
      PluginProcessor p;
      p.addListener(&host);
      AiSession session(p);
      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      session.audition(1);
      session.audition(2);
      session.audition(AiSession::ORIGINAL);
      session.audition(1);
      expectEquals(host.changes, 0);
      session.apply(1);
      expectEquals(host.changes, 2);  // chorus と reverb の量
      p.removeListener(&host);
    }

    beginTest("Apply is one undo step that goes back to the sound before the proposals");
    {
      PluginProcessor p;
      const auto original = stateOf(p);
      AiSession session(p);
      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      session.audition(1);
      session.audition(0);
      const auto auditioned = stateOf(p);
      expect(session.apply(0));
      expect(!session.active());
      expectEquals(stateOf(p), auditioned);
      expect(p.getPatch().undo());
      expectEquals(stateOf(p), original);
      expect(!p.getPatch().undoManager().canUndo());
      expect(p.getPatch().redo());
      expectEquals(stateOf(p), auditioned);
    }

    beginTest("Discarding, or closing while auditioning, puts the original back");
    {
      PluginProcessor p;
      const auto original = stateOf(p);
      {
        AiSession session(p);
        session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
        session.audition(1);
        session.discard();
        expect(!session.active());
        expectEquals(stateOf(p), original);
        session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
        session.audition(2);
        expect(stateOf(p) != original);
      }
      expectEquals(stateOf(p), original);
    }

    beginTest("Knobs touched while auditioning stay when the proposals go away");
    {
      PluginProcessor p;
      AiSession session(p);
      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      session.audition(1);  // Soft: reverb 20 / chorus 35
      setParam(p, "CHORUS_MIX", 60.0f);
      session.audition(AiSession::ORIGINAL);
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 60.0f, 1e-3f);
      expectWithinAbsoluteError(getParam(p, "REVERB_MIX"), defaultOf(p, "REVERB_MIX"), 1e-3f);
      session.audition(1);
      setParam(p, "REVERB_MIX", 70.0f);
      session.discard();
      expectWithinAbsoluteError(getParam(p, "REVERB_MIX"), 70.0f, 1e-3f);
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 60.0f, 1e-3f);
    }

    beginTest("Editing the pattern or loading a preset while auditioning ends it without going back");
    {
      PluginProcessor p;
      AiSession session(p);
      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      session.audition(0);
      expect(!session.overtaken());
      setParam(p, "CHORUS_MIX", 10.0f);
      expect(!session.overtaken(), "a knob alone is not taken as a new sound");

      auto data = p.getPatch().snapshot();
      data.layers[0].table.rows[(size_t)RowKind::Volume].steps = {1, 2, 3};
      p.getPatch().beginTransaction("Edit");
      p.getPatch().setAll(data);
      expect(session.overtaken());
      session.forget();
      expect(!session.active());
      expect(volumeSteps(p) == std::vector<int>{1, 2, 3});

      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      session.audition(1);
      p.loadFactoryPreset(2);
      expect(session.overtaken());

      // エディターの定期処理で案が消え、読んだ音色はそのまま
      sana_gui::AiBar bar(p);
      bar.pasteText(ANSWER);
      expect(bar.session().active());
      p.loadFactoryPreset(4);
      const auto loaded = stateOf(p);
      bar.dropIfOvertaken();
      expect(!bar.session().active());
      expectEquals(stateOf(p), loaded);
    }

    beginTest("The copied prompt describes the original sound, not the auditioned one");
    {
      PluginProcessor p;
      sana_gui::AiBar bar(p);
      bar.setTarget(PresetFormat::SCOPE_ALL, "All");
      const auto before = AiPrompt::build(p, bar.scope());
      bar.pasteText(ANSWER);
      bar.select(1);
      expectEquals(bar.promptText(), before);
      expect(!bar.session().active());
    }

    beginTest("A second paste starts again from the original");
    {
      PluginProcessor p;
      const auto original = stateOf(p);
      AiSession session(p);
      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      session.audition(0);
      expect(session.loadText(R"({"name": "One", "explanation": "x", "effects": {"chorus": {"mix": 10}}})",
                              PresetFormat::SCOPE_ALL)
                 .isEmpty());
      expectEquals(session.size(), 1);
      expectEquals(stateOf(p), original);
      expect(session.loadText("not json", PresetFormat::SCOPE_ALL).isNotEmpty());
      expect(session.loadText(R"({"proposals": []})", PresetFormat::SCOPE_ALL).isNotEmpty());
      expectEquals(session.size(), 1);  // 読めないときは今の案を残す
    }

    beginTest("The diff preview lists the changes per section and the ignored items");
    {
      PluginProcessor p;
      AiSession session(p);
      session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_ALL);
      const auto& bright = session.proposal(0);
      expect(bright.hasChanges(AiSession::SECTION_OSCILLATOR));
      expect(!bright.hasChanges(AiSession::SECTION_EFFECTS));
      const auto brightText = bright.previewText();
      expect(brightText.contains("[Oscillator]") && brightText.contains("L1 Volume") &&
                 brightText.contains("15 12 9 6") && brightText.contains("L1 Wave A") &&
                 brightText.contains("Square25"),
             brightText);

      const auto& soft = session.proposal(1);
      expect(soft.hasChanges(AiSession::SECTION_EFFECTS) && !soft.hasChanges(AiSession::SECTION_OSCILLATOR));
      expectEquals(soft.changes[AiSession::SECTION_EFFECTS].size(), 2);

      const auto oddText = session.proposal(2).previewText();
      expect(oddText.contains("[Layer]") && oddText.contains("[Ignored]") && oddText.contains("rise limited"), oddText);
    }

    beginTest("Proposal lines: only the changed rows are drawn, touching one auditions it");
    {
      PluginProcessor p;
      sana_gui::AiBar bar(p);
      bar.setSize(260, 420);
      bar.setAll(true);
      expect(bar.pasteText(ANSWER).isEmpty());
      auto& session = bar.session();
      expect(session.proposal(0).rows == std::vector<std::pair<int, RowKind>>{{0, RowKind::Volume}});
      expect(session.proposal(1).rows.empty());
      expectEquals(session.proposal(1).changeCount(), 2);
      expect(session.original().layers[0].table.row(RowKind::Volume).steps != std::vector<int>{15, 12, 9, 6});

      auto& lines = bar.proposalLines();
      expect(lines.isVisible() && lines.getHeight() >= sana_gui::ProposalLines::ROW_HEIGHT * 3, String(lines.getHeight()));
      expectGreaterThan(lines.cellsPerRow(), 2);
      const auto second = lines.proposalBounds(1);
      expectEquals(lines.proposalAt(second.getCentre()), 1);
      expect(lines.proposalAt({2, lines.getHeight() + 5}) < 0);
      lines.onPick(1);
      expectEquals(session.auditioning(), 1);
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 35.0f, 1e-3f);
      Image img(Image::ARGB, 260, 420, true);
      Graphics g(img);
      bar.paintEntireComponent(g, true);
      bar.discardAll();
      expect(lines.proposalBounds(0).isEmpty());
    }

    beginTest("The scope chips keep proposals inside the chosen sections");
    {
      PluginProcessor p;
      AiSession session(p);
      expect(session.load(JSON::parse(ANSWER), PresetFormat::SCOPE_EFFECTS).isEmpty());
      // 範囲の外（layer 1・master）だけを変える Bright と Odd は、聴いても同じなので並べない
      expectEquals(session.droppedUnchanged(), 2);
      expectEquals(session.size(), 1);
      expectEquals(session.proposal(0).result.name, String("Soft"));
      session.audition(0);
      expect(volumeSteps(p) != std::vector<int>{15, 12, 9, 6});
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 35.0f, 1e-3f);
      // 範囲の中も変える案は残し、外の部分だけ棄てる
      expect(session.load(JSON::parse(R"({"proposals": [{"name": "Y", "layers": {"master": {"volume": 40}},
                                                         "effects": {"chorus": {"mix": 10}}}]})"),
                          PresetFormat::SCOPE_EFFECTS)
                 .isEmpty());
      expect(session.proposal(0).result.rejected.joinIntoString("\n").contains("outside the scope"));
      // 全部が範囲の外なら、案が無いと答える
      expect(session.load(JSON::parse(R"({"proposals": [{"name": "X", "layers": {"master": {"volume": 40}}}]})"),
                          PresetFormat::SCOPE_EFFECTS)
                 .isNotEmpty());
      expect(!session.active());
    }

    beginTest("The AI bar pastes, selects the first proposal and applies it");
    {
      PluginProcessor p;
      const auto original = stateOf(p);
      sana_gui::AiBar bar(p);
      bar.setSize(260, 420);
      bar.setAll(true);  // 答えは layer 1 とエフェクトをまたぐ
      expect(bar.pasteText(ANSWER).isEmpty());
      expectEquals(bar.session().auditioning(), 0);
      expect(bar.statusText().contains("Bright"), bar.statusText());
      bar.select(AiSession::ORIGINAL);
      expectEquals(stateOf(p), original);
      bar.select(1);
      bar.applySelected();
      expect(!bar.session().active());
      expectWithinAbsoluteError(getParam(p, "CHORUS_MIX"), 35.0f, 1e-3f);
      p.getPatch().undo();
      expectEquals(stateOf(p), original);
      expect(bar.pasteText("{").isNotEmpty());
      expect(!bar.session().active());
    }

    beginTest("The target follows setTarget, All widens it to everything");
    {
      PluginProcessor p;
      sana_gui::AiBar bar(p);
      bool reported = false;
      bar.onAllChanged = [&reported](bool all) { reported = all; };
      expectEquals(bar.scope(), (int)PresetFormat::SCOPE_ALL);  // 既定は音全体
      bar.setAll(false);
      expectEquals(bar.scope(), (int)PresetFormat::SCOPE_LAYER1);
      bar.setTarget(PresetFormat::SCOPE_EFFECTS, "Effects");
      expectEquals(bar.scope(), (int)PresetFormat::SCOPE_EFFECTS);
      expectEquals(bar.targetName(), String("Effects"));
      bar.setTarget(0, "x");
      expectEquals(bar.scope(), 1);
      bar.setTarget(99, "x");
      expectEquals(bar.scope(), (int)PresetFormat::SCOPE_ALL);
      bar.setTarget(PresetFormat::SCOPE_LAYER2, "Layer 2");
      bar.setAll(true);
      expectEquals(bar.scope(), (int)PresetFormat::SCOPE_ALL);
      bar.setAll(false);
      expectEquals(bar.scope(), (int)PresetFormat::SCOPE_LAYER2);
      expect(!reported);
    }

    beginTest("The paste prompt holds the scope, the current sound and the response schema");
    {
      PluginProcessor p;
      const auto prompt = AiPrompt::build(p, PresetFormat::SCOPE_EFFECTS);
      expect(prompt.contains("Change only the effects (effects)."));
      expect(prompt.contains(p.getPresetName()));
      expect(prompt.contains("\"proposals\""));
      expect(prompt.endsWith("Request:\n"));
      expect(prompt.startsWith(AiPrompt::systemPrompt()));
      expect(!prompt.contains("\r"));
      // 今の音色の部分はそのまま JSON として読める
      const auto start = prompt.indexOf("Current sound:\n") + 15;
      const auto end = prompt.indexOf("\n\nRequest:");
      expect(JSON::parse(prompt.substring(start, end)).isObject());
      expectEquals(AiPrompt::scopeText(PresetFormat::SCOPE_LAYER2 | PresetFormat::SCOPE_LAYERS),
                   String("the layer 2 oscillator (oscillators[layer 2]), the layer mixer, voicing and master "
                          "(layers)"));
    }

    beginTest("The editor remembers the scope and Undo while auditioning only goes back to the original");
    {
      TempFile temp;
      PluginProcessor p;
      const auto original = stateOf(p);
      {
        EditorGUI editor(p, temp.file);
        using sana_gui::Box;
        using sana_gui::Screen;
        expect(editor.aiBar().all());  // 既定は音全体
        expectEquals(editor.aiBar().scope(), (int)PresetFormat::SCOPE_ALL);
        editor.aiBar().setAll(false);
        editor.aiBar().onAllChanged(false);
        expect(!sana_gui::EditorSettings::load(temp.file).aiAll);
        expectEquals(editor.aiBar().scope(), (int)PresetFormat::SCOPE_LAYER1);  // 最初は波形の画面の L1
        const std::pair<Box, int> expected[] = {
            {Box::Layer1, PresetFormat::SCOPE_LAYER1},
            {Box::Layer2, PresetFormat::SCOPE_LAYER2},
            {Box::Mixer, PresetFormat::SCOPE_LAYER1 | PresetFormat::SCOPE_LAYER2 | PresetFormat::SCOPE_LAYERS},
            {Box::Circuit, PresetFormat::SCOPE_EFFECTS},
            {Box::Reverb, PresetFormat::SCOPE_EFFECTS},
            {Box::Out, PresetFormat::SCOPE_EFFECTS}};
        for (const auto& [box, scope] : expected) {
          editor.showBox(box);
          expectEquals(editor.aiBar().scope(), scope);
          expectEquals(editor.aiBar().targetName(),
                       sana_gui::aiTargetName(editor.currentScreen(), editor.wavePage().currentLayer()));
        }
        editor.showScreen(Screen::Settings);
        expectEquals(editor.aiBar().scope(), (int)PresetFormat::SCOPE_LAYERS);
        editor.aiBar().setAll(true);
        editor.aiBar().onAllChanged(true);
        expect(editor.settings().aiAll);
      }
      expect(sana_gui::EditorSettings::load(temp.file).aiAll);
      {
        EditorGUI editor(p, temp.file);
        expect(editor.aiBar().all());
        expectEquals(editor.aiBar().scope(), (int)PresetFormat::SCOPE_ALL);
        p.applyPreset(JSON::parse(R"({"effects": {"chorus": {"mix": 12}}})"), false, "Edit");
        const auto edited = stateOf(p);
        editor.aiBar().pasteText(ANSWER);
        expect(stateOf(p) != edited);
        auto* undo = [&editor]() -> TextButton* {
          for (auto* c : editor.getChildComponent(0)->getChildren()) {
            if (auto* b = dynamic_cast<TextButton*>(c); b != nullptr && b->getButtonText() == "Undo") {
              return b;
            }
          }
          return nullptr;
        }();
        expect(undo != nullptr);
        if (undo != nullptr) {
          undo->onClick();
        }
        expect(!editor.aiBar().session().active());
        expectEquals(stateOf(p), edited);  // 聴き比べをやめただけで、手で変えた分は残る
        p.getPatch().undo();
        expectEquals(stateOf(p), original);
      }
    }

    beginTest("With the AI bar, every page still fits: visible parts stay inside their parents");
    {
      TempFile temp;
      PluginProcessor p;
      EditorGUI editor(p, temp.file);
      for (int screen = 0; screen < (int)sana_gui::Screen::Count; ++screen) {
        editor.showScreen((sana_gui::Screen)screen);
        StringArray problems;
        std::function<void(Component&, const String&)> check = [&](Component& parent, const String& path) {
          for (auto* child : parent.getChildren()) {
            if (!child->isVisible()) {
              continue;
            }
            const auto name = path + "/" + (child->getName().isNotEmpty() ? child->getName()
                                                                         : String(typeid(*child).name()));
            if (child->getWidth() > 0 && child->getHeight() > 0 &&
                !parent.getLocalBounds().contains(child->getBounds())) {
              problems.add(name + " " + child->getBounds().toString() + " outside " +
                           parent.getLocalBounds().toString());
            }
            check(*child, name);
          }
        };
        check(*editor.getChildComponent(0), "content");
        expect(problems.isEmpty(), problems.joinIntoString("\n"));
      }
    }

    beginTest("Settings keep the AI All switch (old aiScope values are ignored)");
    {
      sana_gui::EditorSettings s;
      expect(s.aiAll);  // 既定は音全体
      s.aiAll = false;
      expect(!sana_gui::EditorSettings::fromXml(s.toXml().get()).aiAll);
      auto xml = s.toXml();
      xml->setAttribute("aiScope", 15);
      expect(!sana_gui::EditorSettings::fromXml(xml.get()).aiAll);
      // 保存していない古い設定ファイルは音全体になる
      auto old = sana_gui::EditorSettings().toXml();
      old->removeAttribute("aiAll");
      expect(sana_gui::EditorSettings::fromXml(old.get()).aiAll);
    }
  }
};

static AiSessionTests aiSessionTests;
