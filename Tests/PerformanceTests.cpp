// 重い設定（8 ボイス × 2 レイヤー、フィルタ・ビブラート・全エフェクト）で実時間より十分速く描画できるかを測る。
// 計測値は標準出力に出す。CI の遅いマシンでも落ちないよう、合格の線は実時間の 50% に緩めてある。
#include <JuceHeader.h>

#include <chrono>
#include <iostream>

#include "TestHelpers.h"

using sana_test::ProcessorFixture;

namespace {
constexpr double SECONDS = 10.0;

struct Result {
  double load = 0.0;  // 1 コアに対する割合
  bool finite = false;
  float level = 0.0f;
};

Result measure(bool effects) {
  ProcessorFixture f(48000.0, 256);
  auto& p = f.processor;
  for (const auto* prefix : {"", "L2_"}) {
    const String pre(prefix);
    sana_test::setParam(p, pre + "LAYER_ENABLE", 1.0f);
    sana_test::setParam(p, pre + "LAYER_FILTER_TYPE", 0.0f);
    sana_test::setParam(p, pre + "LAYER_RESONANCE", 50.0f);
    sana_test::setParam(p, pre + "LAYER_CUTOFF_KEYTRACK", 50.0f);
  }
  sana_test::setParam(p, "L2_LAYER_DETUNE_CENT", 10.0f);
  sana_test::setParam(p, "VIBRATO_ENABLE", 1.0f);
  sana_test::setParam(p, "L2_VIBRATO_ENABLE", 1.0f);
  if (effects) {
    sana_test::setParam(p, "CIRCUIT_TYPE", 4.0f);  // C64（レゾナンス付きローパス）
    sana_test::setParam(p, "CIRCUIT_BITS", 6.0f);
    sana_test::setParam(p, "CIRCUIT_RATE", 22050.0f);
    sana_test::setParam(p, "CHORUS_MIX", 50.0f);
    sana_test::setParam(p, "CHORUS_DETUNE", 15.0f);
    sana_test::setParam(p, "ECHO_ENABLE", 1.0f);
    sana_test::setParam(p, "ECHO_REPEAT", 4.0f);
    sana_test::setParam(p, "ECHO_PINGPONG", 1.0f);
    sana_test::setParam(p, "REVERB_MIX", 30.0f);
  }

  std::vector<ProcessorFixture::Event> notes;
  for (int i = 0; i < 8; ++i) {
    notes.push_back(ProcessorFixture::noteOn(0, 48 + i * 3));
  }
  const int len = f.seconds(SECONDS);
  f.render(f.seconds(0.5), notes);  // 立ち上がり（キャッシュ・遅延線）を計測から外す

  const auto t0 = std::chrono::steady_clock::now();
  const auto out = f.render(len);
  const auto t1 = std::chrono::steady_clock::now();
  Result r;
  r.load = std::chrono::duration<double>(t1 - t0).count() / SECONDS;
  r.finite = sana_test::allFinite(out);
  r.level = sana_test::rms(out, 0, 0, len);
  return r;
}
}  // namespace

class PerformanceTests : public UnitTest {
 public:
  PerformanceTests() : UnitTest("Performance", "Performance") {}

  void runTest() override {
    beginTest("8 voices x 2 layers with every effect renders faster than real time");
    {
      const auto voices = measure(false);
      const auto all = measure(true);
      std::cout << "    [Performance] load of one core: voices only " << voices.load * 100.0 << " %, with every effect "
                << all.load * 100.0 << " %\n";
      expect(voices.finite && all.finite);
      expect(all.level > 1e-3f, "notes are still sounding");
      expectLessThan(all.load, 0.5);
    }
  }
};

static PerformanceTests performanceTests;
