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
