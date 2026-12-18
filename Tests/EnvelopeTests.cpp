#include <JuceHeader.h>

#include "TestHelpers.h"
#include "DSP/AmpEnvelope.h"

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
      AmpEnvelope env(0.01f, 0.01f, 0.5f, 0.01f);
      expect(env.getState() == State::WAIT);
      expectEquals(env.getValue(), 0.0f);
      expect(env.isReleaseEnded());
      expect(!env.isHolding());
    }

    beginTest("Attack rises monotonically to 1 within the attack time");
    {
      AmpEnvelope env(0.02f, 0.02f, 0.5f, 0.02f);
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
      AmpEnvelope env(0.01f, 0.03f, 0.4f, 0.01f);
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
      AmpEnvelope env(0.01f, 0.01f, 0.6f, 0.05f);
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
      AmpEnvelope env(0.01f, 0.01f, 0.6f, 0.05f);
      env.releaseStart();
      expect(env.getState() == State::WAIT);
    }

    beginTest("Re-attack during release continues from the current level");
    {
      AmpEnvelope env(0.1f, 0.01f, 1.0f, 0.1f);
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
      AmpEnvelope env(0.1f, 0.01f, 1.0f, 0.1f);
      env.attackStart();
      env.cycle(sr);
      expectEquals(env.getValue(), 0.0f);
    }

    beginTest("Zero times are clamped to a minimum (no division by zero)");
    {
      AmpEnvelope env(0.0f, 0.0f, 0.5f, 0.0f);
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
      AmpEnvelope hi(0.001f, 0.001f, 3.0f, 0.001f);
      hi.attackStart();
      cycleUntil(hi, State::SUSTAIN, sr, 100);
      expectEquals(hi.getValue(), 1.0f);

      AmpEnvelope lo(0.001f, 0.001f, -1.0f, 0.001f);
      lo.attackStart();
      cycleUntil(lo, State::SUSTAIN, sr, 100);
      expectEquals(lo.getValue(), 0.0f);
    }

    beginTest("Values stay within [0, 1] through a full cycle");
    {
      AmpEnvelope env(0.013f, 0.021f, 0.37f, 0.017f);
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

static AmpEnvelopeTests ampEnvelopeTests;
