// 音の基準テスト（V3 計画のステップ 0）。
// ファクトリープリセットを決まった MIDI で描画し、10ms ごとの RMS と零交差数を
// Tests/golden/ の記録と比べる。以降の変更で意図しない音の変化を検出するためのもの。
//
// 記録の作り直し: 環境変数 SANA_UPDATE_GOLDEN=1 を付けて実行する（比較はせず上書きする）。
//   SANA_UPDATE_GOLDEN=1 build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe Golden
#include <JuceHeader.h>

#include <algorithm>
#include <array>
#include <vector>

#include "DSP/FactoryPresets.h"
#include "TestHelpers.h"

using namespace sana_test;
using Fixture = ProcessorFixture;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int kBlockSize = 512;
constexpr int kWindow = 480;  // 10ms

// 許容値: 窓ごとに |差| <= 相対 2% + 絶対 5e-4（RMS、約 -66 dBFS）、零交差数は max(2, 5%)
// 絶対の許容は、音の終わりがプラットフォームの浮動小数点の差で 1 サンプル前後ずれ、
// 境目の窓の RMS が変わる分を通すため（macOS でエコーの写しの終わりが約 1 サンプル早かった）
constexpr float kRmsRel = 0.02f;
constexpr float kRmsAbs = 5e-4f;
constexpr int kZcAbs = 2;
constexpr float kZcRel = 0.05f;

// 音程や明るさが動き続けるプリセットは、macOS の libm（pow / exp）の小さな差で位相がずれ、
// 静かな窓の零交差数が数個ずれる（RMS は合う）。その窓だけ零交差の許容を広げる
constexpr std::array<int, 2> kPhaseDriftPrograms{54, 74};  // Chip Piano, Jump
constexpr int kDriftZcAbs = 6;
constexpr float kDriftZcRel = 0.3f;

// 乱数のノイズ（NoiseWhite / NoiseRough）は種が毎回変わり、10ms の窓では RMS が 3〜4 割揺れる。
// そのプリセットは 100ms ごとの平均の RMS（音量の形）だけを、広い許容値で比べる
constexpr int kNoiseGroup = 10;
constexpr float kNoiseRel = 0.25f;
constexpr float kNoiseAbs = 1e-3f;

struct Frame {
  float rms;
  int zc;
};

struct Case {
  String fileName;
  String title;
  int program;
  bool echo;
};

bool usesRandomNoise(int program) {
  const auto json = JSON::toString(FactoryPresets::getPreset(program));
  return json.contains("NoiseWhite") || json.contains("NoiseRough");
}

// kNoiseGroup 窓ずつの RMS（エネルギーの平均の平方根）
std::vector<float> groupedRms(const std::vector<Frame>& frames) {
  std::vector<float> out;
  for (size_t i = 0; i < frames.size(); i += kNoiseGroup) {
    const auto end = std::min(frames.size(), i + kNoiseGroup);
    double energy = 0.0;
    for (size_t j = i; j < end; ++j) {
      energy += (double)frames[j].rms * (double)frames[j].rms;
    }
    out.push_back((float)std::sqrt(energy / (double)(end - i)));
  }
  return out;
}

std::vector<Case> makeCases() {
  std::vector<Case> cases;
  for (int i = 0; i < NUM_OF_PRESETS; ++i) {
    cases.push_back({"preset_" + String(i).paddedLeft('0', 2) + ".txt", "program " + String(i), i, false});
  }
  // v2 のエコーはボイスの中で鳴っている。V3 でミックス後へ移すので、その前の音を記録しておく
  cases.push_back({"echo.txt", "program 0 + echo", 0, true});
  return cases;
}

// 単音（C4）→ 単音（G4）→ 和音（C4 E4 G4）。リリースの余韻まで含めて 3 秒描画する
std::vector<Fixture::Event> makeEvents(const Fixture& f) {
  return {
      Fixture::noteOn(0, 60, 0.8f),
      Fixture::noteOff(f.seconds(0.6), 60),
      Fixture::noteOn(f.seconds(0.8), 67, 1.0f),
      Fixture::noteOff(f.seconds(1.2), 67),
      Fixture::noteOn(f.seconds(1.4), 60, 0.6f),
      Fixture::noteOn(f.seconds(1.4), 64, 0.6f),
      Fixture::noteOn(f.seconds(1.4), 67, 0.6f),
      Fixture::noteOff(f.seconds(2.0), 60),
      Fixture::noteOff(f.seconds(2.0), 64),
      Fixture::noteOff(f.seconds(2.0), 67),
  };
}

// エコー用: 短い音（リリース 0）で、写しが元の音や次の音と重ならないようにする。
// 重なると打ち消し合いが周波数のわずかな差（プラットフォームの浮動小数点の差）で変わり、RMS が安定しないため
std::vector<Fixture::Event> makeEchoEvents(const Fixture& f) {
  return {
      Fixture::noteOn(0, 60, 0.8f),
      Fixture::noteOff(f.seconds(0.1), 60),
      Fixture::noteOn(f.seconds(1.0), 67, 1.0f),
      Fixture::noteOff(f.seconds(1.1), 67),
      Fixture::noteOn(f.seconds(2.0), 60, 0.6f),
      Fixture::noteOn(f.seconds(2.0), 64, 0.6f),
      Fixture::noteOn(f.seconds(2.0), 67, 0.6f),
      Fixture::noteOff(f.seconds(2.1), 60),
      Fixture::noteOff(f.seconds(2.1), 64),
      Fixture::noteOff(f.seconds(2.1), 67),
  };
}

std::vector<Frame> analyse(const AudioBuffer<float>& out) {
  std::vector<Frame> frames;
  const int n = out.getNumSamples();
  for (int start = 0; start + kWindow <= n; start += kWindow) {
    int zc = 0;
    for (int i = start + 1; i < start + kWindow; ++i) {
      const float a = out.getSample(0, i - 1);
      const float b = out.getSample(0, i);
      if ((a < 0.0f && b >= 0.0f) || (a >= 0.0f && b < 0.0f)) {
        ++zc;
      }
    }
    frames.push_back({rms(out, 0, start, start + kWindow), zc});
  }
  return frames;
}

File goldenDir() { return File(SANA_TESTS_DIR).getChildFile("golden"); }

String toText(const Case& c, const std::vector<Frame>& frames) {
  String s;
  s << "# " << c.title << " / " << String(kSampleRate, 0) << " Hz / window " << kWindow
    << " samples / columns: rms zero_crossings\n";
  for (const auto& fr : frames) {
    s << String(fr.rms, 6) << " " << fr.zc << "\n";
  }
  return s;
}

std::vector<Frame> fromText(const String& text) {
  std::vector<Frame> frames;
  StringArray lines;
  lines.addLines(text);
  for (const auto& line : lines) {
    const auto t = line.trim();
    if (t.isEmpty() || t.startsWithChar('#')) {
      continue;
    }
    const auto parts = StringArray::fromTokens(t, " ", "");
    if (parts.size() == 2) {
      frames.push_back({parts[0].getFloatValue(), parts[1].getIntValue()});
    }
  }
  return frames;
}

}  // namespace

class GoldenRenderTests : public UnitTest {
 public:
  GoldenRenderTests() : UnitTest("Golden render", "Golden") {}

  void runTest() override {
    const bool update = SystemStats::getEnvironmentVariable("SANA_UPDATE_GOLDEN", {}) == "1";

    for (const auto& c : makeCases()) {
      beginTest(c.title);

      Fixture f(kSampleRate, kBlockSize);
      f.processor.setCurrentProgram(c.program);
      if (c.echo) {
        setParam(f.processor, "AMPENV_RELEASE", 0.0f);
        setParam(f.processor, "ECHO_ENABLE", 1.0f);
        setParam(f.processor, "ECHO_DURATION", 0.15f);  // 0.1s の音の写しが 0.15 / 0.30 / 0.45s に重ならずに鳴る
        setParam(f.processor, "ECHO_REPEAT", 3.0f);
        setParam(f.processor, "ECHO_VOLUMEOFFSET", 60.0f);
      }
      const auto out = f.render(f.seconds(3.0), c.echo ? makeEchoEvents(f) : makeEvents(f));
      expect(allFinite(out));
      const auto frames = analyse(out);

      const auto file = goldenDir().getChildFile(c.fileName);
      if (update) {
        goldenDir().createDirectory();
        TemporaryFile tmp(file);
        expect(tmp.getFile().replaceWithText(toText(c, frames), false, false, "\n"));
        expect(tmp.overwriteTargetFileWithTemporary(), "cannot write " + file.getFullPathName());
        continue;
      }

      expect(file.existsAsFile(), "missing " + file.getFullPathName() + " (run with SANA_UPDATE_GOLDEN=1)");
      if (!file.existsAsFile()) {
        continue;
      }
      const auto ref = fromText(file.loadFileAsString());
      expectEquals((int)frames.size(), (int)ref.size(), "frame count");
      if (frames.size() != ref.size()) {
        continue;
      }

      int failures = 0;
      String firstFailure;
      if (!c.echo && usesRandomNoise(c.program)) {
        const auto got = groupedRms(frames);
        const auto want = groupedRms(ref);
        for (size_t i = 0; i < want.size(); ++i) {
          if (std::abs(got[i] - want[i]) > want[i] * kNoiseRel + kNoiseAbs && failures++ == 0) {
            firstFailure << "first at " << String((double)(i * kNoiseGroup) * kWindow / kSampleRate, 2) << "s: rms "
                         << String(got[i], 6) << " (ref " << String(want[i], 6) << ", 100ms average)";
          }
        }
        expect(failures == 0, c.fileName + ": " + String(failures) + " windows differ, " + firstFailure);
        continue;
      }
      for (size_t i = 0; i < ref.size(); ++i) {
        const auto rmsTol = ref[i].rms * kRmsRel + kRmsAbs;
        const bool drift = std::find(kPhaseDriftPrograms.begin(), kPhaseDriftPrograms.end(), c.program) != kPhaseDriftPrograms.end();
        const auto zcTol = drift ? std::max(kDriftZcAbs, (int)std::ceil((float)ref[i].zc * kDriftZcRel))
                                 : std::max(kZcAbs, (int)std::ceil((float)ref[i].zc * kZcRel));
        const bool rmsOk = std::abs(frames[i].rms - ref[i].rms) <= rmsTol;
        const bool zcOk = std::abs(frames[i].zc - ref[i].zc) <= zcTol;
        if (!rmsOk || !zcOk) {
          if (failures++ == 0) {
            firstFailure << "first at " << String((double)i * kWindow / kSampleRate, 2) << "s: rms "
                         << String(frames[i].rms, 6) << " (ref " << String(ref[i].rms, 6) << "), zc "
                         << frames[i].zc << " (ref " << ref[i].zc << ")";
          }
        }
      }
      expect(failures == 0, c.fileName + ": " + String(failures) + " windows differ, " + firstFailure);
    }
  }
};

static GoldenRenderTests goldenRenderTests;
