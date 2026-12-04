#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/AmpEnvelope.h"
#include "DSP/ColorEnvelope.h"

using State = AmpEnvelope::AMPENV_STATE;

namespace {
// 状態が変わるまで（最大 limit サンプル）進め、かかったサンプル数を返す
int cycleUntil(AmpEnvelope& env, State target, float sampleRate, int limit) {
  for (int i = 0; i < limit; ++i) {
    if (env.getState() == target) {
      return i;
    }
    env.cycle(sampleRate);
  }
  return env.getState() == target ? limit : -1;
}
}  // namespace

class AmpEnvelopeTests : public UnitTest {
 public:
  AmpEnvelopeTests() : UnitTest("AmpEnvelope", "DSP") {}

  void runTest() override {
    const float sr = 1000.0f;

    beginTest("Starts in WAIT and stays silent");
    {
      AmpEnvelope env(0.01f, 0.01f, 0.5f, 0.01f, 1.0f);
      expect(env.getState() == State::WAIT);
      expectEquals(env.getValue(), 0.0f);
      expect(env.isReleaseEnded());
      expect(!env.isHolding());
    }

    beginTest("Attack rises monotonically to 1 within the attack time");
    {
      AmpEnvelope env(0.02f, 0.02f, 0.5f, 0.02f, 0.0f);
      env.attackStart();
      expect(env.getState() == State::ATTACK);
      float prev = -1.0f;
      bool monotonic = true;
      int samples = 0;
      while (env.getState() == State::ATTACK && samples < 1000) {
        env.cycle(sr);
        if (env.getState() == State::ATTACK) {
          monotonic = monotonic && env.getValue() >= prev;
          prev = env.getValue();
        }
        ++samples;
      }
      expect(monotonic, "attack is not monotonic");
      expect(std::abs(samples - 20) <= 1, "attack took " + String(samples) + " samples");
      expectEquals(env.getValue(), 1.0f);
      expect(env.getState() == State::DECAY);
    }

    beginTest("Decay settles on the sustain level");
    {
      AmpEnvelope env(0.01f, 0.03f, 0.4f, 0.01f, 0.0f);
      env.attackStart();
      expect(cycleUntil(env, State::SUSTAIN, sr, 1000) > 0);
      expectWithinAbsoluteError(env.getValue(), 0.4f, 1e-6f);
      for (int i = 0; i < 100; ++i) {
        env.cycle(sr);
      }
      expect(env.getState() == State::SUSTAIN);
      expectWithinAbsoluteError(env.getValue(), 0.4f, 1e-6f);
      expect(env.isHolding());
    }

    beginTest("Release falls from the current level to zero");
    {
      AmpEnvelope env(0.01f, 0.01f, 0.6f, 0.05f, 0.0f);
      env.attackStart();
      cycleUntil(env, State::SUSTAIN, sr, 1000);
      env.releaseStart();
      expect(env.isReleasing());
      env.cycle(sr);
      expectWithinAbsoluteError(env.getValue(), 0.6f, 1e-4f);
      const int n = cycleUntil(env, State::WAIT, sr, 1000);
      expect(std::abs(n - 50) <= 2, "release took " + String(n) + " samples");
      expectEquals(env.getValue(), 0.0f);
      expect(env.isReleaseEnded());
    }

    beginTest("releaseStart while not holding is ignored");
    {
      AmpEnvelope env(0.01f, 0.01f, 0.6f, 0.05f, 0.0f);
      env.releaseStart();
      expect(env.getState() == State::WAIT);
    }

    beginTest("Re-attack during release continues from the current level");
    {
      AmpEnvelope env(0.1f, 0.01f, 1.0f, 0.1f, 0.0f);
      env.attackStart();
      cycleUntil(env, State::SUSTAIN, sr, 10000);
      env.releaseStart();
      for (int i = 0; i < 30; ++i) {
        env.cycle(sr);
      }
      const float before = env.getValue();
      expect(before > 0.1f && before < 0.9f, "unexpected release level " + String(before));
      env.attackStart();
      env.cycle(sr);
      expectWithinAbsoluteError(env.getValue(), before, 0.02f);
      expect(env.getState() == State::ATTACK);
    }

    beginTest("Attack from silence starts at zero");
    {
      AmpEnvelope env(0.1f, 0.01f, 1.0f, 0.1f, 0.0f);
      env.attackStart();
      env.cycle(sr);
      expectEquals(env.getValue(), 0.0f);
    }

    beginTest("WAIT turns into ECHO after the echo time");
    {
      AmpEnvelope env(0.01f, 0.01f, 1.0f, 0.01f, 0.25f);
      expect(!env.isEchoEnded());
      const int n = cycleUntil(env, State::ECHO, sr, 10000);
      expect(std::abs(n - 250) <= 1, "echo wait took " + String(n) + " samples");
      expect(env.isEchoEnded());
    }

    beginTest("Zero times are clamped to a minimum (no division by zero)");
    {
      AmpEnvelope env(0.0f, 0.0f, 0.5f, 0.0f, 0.0f);
      env.attackStart();
      const int toSustain = cycleUntil(env, State::SUSTAIN, sr, 100);
      expect(toSustain > 0 && toSustain <= 4, "took " + String(toSustain));
      expect(std::isfinite(env.getValue()));
      env.releaseStart();
      const int toWait = cycleUntil(env, State::WAIT, sr, 100);
      expect(toWait > 0 && toWait <= 3);
    }

    beginTest("Sustain is clamped to [0, 1]");
    {
      AmpEnvelope hi(0.001f, 0.001f, 3.0f, 0.001f, 0.0f);
      hi.attackStart();
      cycleUntil(hi, State::SUSTAIN, sr, 100);
      expectEquals(hi.getValue(), 1.0f);

      AmpEnvelope lo(0.001f, 0.001f, -1.0f, 0.001f, 0.0f);
      lo.attackStart();
      cycleUntil(lo, State::SUSTAIN, sr, 100);
      expectEquals(lo.getValue(), 0.0f);
    }

    beginTest("Values stay within [0, 1] through a full cycle");
    {
      AmpEnvelope env(0.013f, 0.021f, 0.37f, 0.017f, 0.01f);
      bool ok = true;
      env.attackStart();
      for (int i = 0; i < 200; ++i) {
        env.cycle(sr);
        ok = ok && env.getValue() >= 0.0f && env.getValue() <= 1.0f;
        if (i == 60) {
          env.releaseStart();
        }
      }
      expect(ok);
    }
  }
};

class ColorEnvelopeTests : public UnitTest {
 public:
  ColorEnvelopeTests() : UnitTest("ColorEnvelope", "DSP") {}

  void runTest() override {
    PluginProcessor processor;
    auto& osc = processor.chipOscParameters;
    const float sr = 1000.0f;
    *osc.ColorDuration = 0.0095f;  // 1kHz で10サンプルごとに次のステップ（浮動小数の累積誤差に余裕を持たせる）

    auto stepsOf = [&](const String& type, int steps) {
      *osc.ColorType = OSC_COLOR_TYPES.indexOf(type);
      ColorEnvelope env(&osc);
      env.clear();
      std::vector<float> values;
      for (int s = 0; s < steps; ++s) {
        values.push_back(env.getManipulateAngle());
        for (int i = 0; i < 10; ++i) {
          env.cycle(sr);
        }
      }
      return values;
    };
    auto semitone = [](float d) { return std::pow(2.0f, d / 12.0f) - 1.0f; };

    beginTest("NONE never changes the pitch");
    {
      bool ok = true;
      for (auto v : stepsOf("NONE", 30)) {
        ok = ok && v == 0.0f;
      }
      expect(ok);
    }

    beginTest("ARP_Octave alternates between +12 and 0 semitones");
    {
      const auto v = stepsOf("ARP_Octave", 6);
      expectWithinAbsoluteError(v[0], 1.0f, 1e-6f);
      expectEquals(v[1], 0.0f);
      expectWithinAbsoluteError(v[2], 1.0f, 1e-6f);
      expectEquals(v[3], 0.0f);
    }

    beginTest("ARP_4th / ARP_5th use 5 and 7 semitones");
    {
      expectWithinAbsoluteError(stepsOf("ARP_4th", 1)[0], semitone(5), 1e-5f);
      expectWithinAbsoluteError(stepsOf("ARP_5th", 1)[0], semitone(7), 1e-5f);
    }

    beginTest("ARP_Major cycles 4, 7, 0");
    {
      const auto v = stepsOf("ARP_Major", 6);
      expectWithinAbsoluteError(v[0], semitone(4), 1e-5f);
      expectWithinAbsoluteError(v[1], semitone(7), 1e-5f);
      expectEquals(v[2], 0.0f);
      expectWithinAbsoluteError(v[3], semitone(4), 1e-5f);
    }

    beginTest("ARP_Major7th cycles 4, 7, 11, 0");
    {
      const auto v = stepsOf("ARP_Major7th", 5);
      expectWithinAbsoluteError(v[0], semitone(4), 1e-5f);
      expectWithinAbsoluteError(v[1], semitone(7), 1e-5f);
      expectWithinAbsoluteError(v[2], semitone(11), 1e-5f);
      expectEquals(v[3], 0.0f);
    }

    beginTest("Looping ARP keeps going after 12 steps");
    {
      const auto v = stepsOf("ARP_Octave", 30);
      expectWithinAbsoluteError(v[24], 1.0f, 1e-6f);
      expectEquals(v[25], 0.0f);
    }

    beginTest("ORC_HIT types play once and do not loop");
    {
      const auto hit = stepsOf("ORC_HIT", 40);
      expectWithinAbsoluteError(hit[0], semitone(12), 1e-5f);
      bool rest = true;
      for (size_t i = 1; i < hit.size(); ++i) {
        rest = rest && hit[i] == 0.0f;
      }
      expect(rest, "ORC_HIT looped");

      const auto hit2 = stepsOf("ORC_HIT2", 40);
      expectWithinAbsoluteError(hit2[0], semitone(24), 1e-4f);
      expectWithinAbsoluteError(hit2[1], semitone(12), 1e-5f);
      expectEquals(hit2[39], 0.0f);

      const auto hit3 = stepsOf("ORC_HIT3", 40);
      expectWithinAbsoluteError(hit3[0], semitone(-2), 1e-5f);
      expectWithinAbsoluteError(hit3[1], semitone(-1), 1e-5f);
      expectEquals(hit3[39], 0.0f);
    }

    beginTest("clear() restarts the sequence");
    {
      *osc.ColorType = OSC_COLOR_TYPES.indexOf("ARP_Octave");
      ColorEnvelope env(&osc);
      env.clear();
      for (int i = 0; i < 10; ++i) {
        env.cycle(sr);
      }
      expectEquals(env.getManipulateAngle(), 0.0f);
      env.clear();
      expectWithinAbsoluteError(env.getManipulateAngle(), 1.0f, 1e-6f);
    }
  }
};

static AmpEnvelopeTests ampEnvelopeTests;
static ColorEnvelopeTests colorEnvelopeTests;
