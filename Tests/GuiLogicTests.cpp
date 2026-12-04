#include <JuceHeader.h>

#include "TestHelpers.h"
#include "GUI/ParametersComponent.h"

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
    beginTest("parseWaveformText reads up to 32 values and clamps to 0..15");
    {
      PluginProcessor p;
      auto& wm = p.waveformMemoryParameters;
      String text;
      for (int i = 0; i < 40; ++i) {
        text << (i % 2 == 0 ? String(i) : String(-i)) << (i % 3 == 0 ? "\n" : " ");
      }
      expectEquals(parseWaveformText(text, wm), (int)WAVESAMPLE_LENGTH);
      expectEquals(wm.WaveSamplesArray[0]->get(), 0);
      expectEquals(wm.WaveSamplesArray[1]->get(), 0);   // -1 → 0
      expectEquals(wm.WaveSamplesArray[2]->get(), 2);
      expectEquals(wm.WaveSamplesArray[14]->get(), 14);
      expectEquals(wm.WaveSamplesArray[16]->get(), 15);  // 16 → 15
      expectEquals(wm.WaveSamplesArray[31]->get(), 0);   // -31 → 0
    }

    beginTest("parseWaveformText with fewer values leaves the rest untouched");
    {
      PluginProcessor p;
      auto& wm = p.waveformMemoryParameters;
      *wm.WaveSamplesArray[5] = 7;
      expectEquals(parseWaveformText("1,2,3", wm), 3);
      expectEquals(wm.WaveSamplesArray[0]->get(), 1);
      expectEquals(wm.WaveSamplesArray[2]->get(), 3);
      expectEquals(wm.WaveSamplesArray[5]->get(), 7);
      expectEquals(parseWaveformText("", wm), 0);
      expectEquals(parseWaveformText("   \r\n\t ", wm), 0);
    }

    beginTest("waveformToText and parseWaveformText round-trip");
    {
      PluginProcessor a;
      PluginProcessor b;
      for (int i = 0; i < WAVESAMPLE_LENGTH; ++i) {
        *a.waveformMemoryParameters.WaveSamplesArray[i] = (i * 7) % 16;
      }
      const auto text = waveformToText(a.waveformMemoryParameters);
      expectEquals(parseWaveformText(text, b.waveformMemoryParameters), (int)WAVESAMPLE_LENGTH);
      bool same = true;
      for (int i = 0; i < WAVESAMPLE_LENGTH; ++i) {
        same = same && a.waveformMemoryParameters.WaveSamplesArray[i]->get() ==
                           b.waveformMemoryParameters.WaveSamplesArray[i]->get();
      }
      expect(same);
    }

    beginTest("parseWaveformText notifies the host inside a gesture");
    {
      PluginProcessor p;
      GestureCounter counter;
      p.addListener(&counter);
      parseWaveformText("1 2 3 4", p.waveformMemoryParameters);
      p.removeListener(&counter);
      expectEquals(counter.begins, 4);
      expectEquals(counter.ends, 4);
      expectEquals(counter.changes, 4);
    }

    beginTest("loadWaveformFile checks the extension and existence");
    {
      PluginProcessor p;
      auto& wm = p.waveformMemoryParameters;
      expect(!loadWaveformFile(File(), wm));

      TemporaryFile wfm(".wfm");
      expect(wfm.getFile().replaceWithText("15 14 13"));
      expect(loadWaveformFile(wfm.getFile(), wm));
      expectEquals(wm.WaveSamplesArray[0]->get(), 15);
      expectEquals(wm.WaveSamplesArray[2]->get(), 13);

      TemporaryFile txt(".txt");
      expect(txt.getFile().replaceWithText("1 1 1"));
      expect(!loadWaveformFile(txt.getFile(), wm));
      expectEquals(wm.WaveSamplesArray[0]->get(), 15);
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

    beginTest("positionToStep maps coordinates to (step, level)");
    {
      const auto f = [](float x, float y) {
        return StepSliders::positionToStep({x, y}, 320.0f, 160.0f, 32, 16);
      };
      expect(f(0.0f, 0.0f) == std::make_pair(0, 15));
      expect(f(319.9f, 159.9f) == std::make_pair(31, 0));
      expect(f(10.0f, 80.0f) == std::make_pair(1, 7));
      // 範囲外はクランプ
      expect(f(-50.0f, -50.0f) == std::make_pair(0, 15));
      expect(f(1000.0f, 1000.0f) == std::make_pair(31, 0));
      // サイズ 0 でもゼロ除算しない
      expect(StepSliders::positionToStep({5.0f, 5.0f}, 0.0f, 0.0f, 32, 16) == std::make_pair(0, 0));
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
