#include "LegacyConversion.h"

#include <cmath>

namespace LegacyConversion {

using StepTable::Interpolation;
using StepTable::Row;
using StepTable::RowKind;

namespace {
// v2 の AmpEnvelope の下限（これより短い A・D・R は同じ音だった）
constexpr double ADSR_TIME_MIN = 0.001;
// ADSR 全体を何ステップ程度で描くか（STEP_MAX に収まり、端数の分を残す）
constexpr double ADSR_STEPS = 120.0;
constexpr int VOLUME_MAX = 15;

void clearRow(Row& row) {
  row.steps.clear();  // capacity は残る（確保し直さない）
  row.loopStart = row.loopEnd = row.releasePoint = -1;
  row.interpolation = Interpolation::None;
  row.mode = 0;
  row.length = StepTable::StepLength{};
}

void setLengthSeconds(Row& row, double seconds) {
  row.length.tempoSync = false;
  row.length.ms = (float)(seconds * 1000.0);
}

int roundToInt(double v) { return (int)std::lround(v); }

// ADSR → Volume 行。全体の長さを約 120 ステップに割り、各区間はステップ数で長さを近づける。
// 立ち上がり 0→15、減衰 15→S、S でリリース点（ノートオフまで待つ）、リリースで S→0。
// v2 はリリースをノートオフ時の音量から始めたが、こちらはリリース点（S）へ飛んでから下げる（段差はボイスがつなぐ）
void convertAdsr(const Knobs& k, Row& row) {
  clearRow(row);
  const double a = std::max(ADSR_TIME_MIN, (double)k.attack);
  const double d = std::max(ADSR_TIME_MIN, (double)k.decay);
  const double r = std::max(ADSR_TIME_MIN, (double)k.release);
  const double len = std::max(ADSR_TIME_MIN, (a + d + r) / ADSR_STEPS);
  const int attackSteps = roundToInt(a / len);
  const int decaySteps = roundToInt(d / len);
  const int releaseSteps = std::max(1, roundToInt(r / len));
  const int sustain = roundToInt(VOLUME_MAX * juce::jlimit(0.0, 1.0, (double)k.sustain));

  // v2 の曲線（2 次）をステップの頭で標本化し、間は直線でつなぐ
  //   立ち上がり t(2-t)、減衰 (1-S)(1-t)^2 + S、リリース S(1-t)^2（t は区間の中の 0〜1）
  const double s = juce::jlimit(0.0, 1.0, (double)k.sustain);
  auto push = [&row](double value01) { row.steps.push_back(roundToInt(VOLUME_MAX * value01)); };
  for (int i = 0; i < attackSteps; ++i) {
    const double t = (double)i / attackSteps;
    push(t * (2.0 - t));
  }
  for (int i = 0; i < decaySteps; ++i) {
    const double t = (double)i / decaySteps;
    push((1.0 - s) * (1.0 - t) * (1.0 - t) + s);
  }
  row.releasePoint = (int)row.steps.size();
  row.steps.push_back(sustain);
  for (int i = 1; i <= releaseSteps; ++i) {
    const double t = (double)i / releaseSteps;
    push(s * (1.0 - t) * (1.0 - t));
  }
  row.interpolation = Interpolation::Linear;
  setLengthSeconds(row, len);
}

// Sweep → Pitch 行（累積）。1 ステップのループで毎ステップ同じセントを足す。
// 1 ステップ ≒ 1/60 秒で、v2 と同じ速さ（1200 セント / Sweep-Time 秒）になるようステップの長さを合わせる
void convertSweep(const Knobs& k, Row& row) {
  clearRow(row);
  if (k.sweep != SWEEP_POSITIVE && k.sweep != SWEEP_NEGATIVE) {
    return;
  }
  const double sweepTime = std::max(0.001, (double)k.sweepTime);
  const int cents = juce::jlimit(1, 1200, roundToInt(1200.0 * (1.0 / 60.0) / sweepTime));
  row.steps.push_back(k.sweep == SWEEP_POSITIVE ? cents : -cents);
  row.loopStart = row.loopEnd = 0;
  row.interpolation = Interpolation::Linear;
  row.mode = (int)StepTable::PitchMode::Accumulate;
  setLengthSeconds(row, cents * sweepTime / 1200.0);
}

// Color → Arpeggio 行（半音、相対）。v2 の ColorEnvelope の表と同じ並び
void convertColor(const Knobs& k, Row& row) {
  clearRow(row);
  bool loop = true;
  auto push = [&row](std::initializer_list<int> values) {
    for (auto v : values) {
      row.steps.push_back(v);
    }
  };
  switch (k.colorType) {
    case COLOR_ARP_OCTAVE:   push({12, 0}); break;
    case COLOR_ARP_4TH:      push({5, 0}); break;
    case COLOR_ARP_5TH:      push({7, 0}); break;
    case COLOR_ARP_MAJOR:    push({4, 7, 0}); break;
    case COLOR_ARP_MAJOR7TH: push({4, 7, 11, 0}); break;
    case COLOR_ORC_HIT:      push({12, 0}); loop = false; break;
    case COLOR_ORC_HIT2:     push({24, 12, 0}); loop = false; break;
    case COLOR_ORC_HIT3:     push({-2, -1, 0}); loop = false; break;
    default: return;
  }
  if (loop) {
    row.loopStart = 0;
    row.loopEnd = row.lastIndex();
  }
  row.mode = (int)StepTable::ArpeggioMode::Relative;
  setLengthSeconds(row, (double)k.colorDuration);
}

// Wave Pattern → Wave 行 + パレット。v2 はパターンの値 v で WaveTypes[3 - v] を鳴らしたので、
// パレットの枠 s = WaveTypes[s]、ステップの値 = 3 - v にする
void convertWave(const Knobs& k, Row& row, Wave::Palette& palette, bool& dcBlock) {
  clearRow(row);
  dcBlock = false;
  if (!k.patternEnabled) {
    palette.slots.fill(slotFromLegacyWave(k.oscWave, k.memory, dcBlock));
    return;
  }
  static_assert(WAVEPATTERN_TYPES == Wave::PALETTE_SIZE, "パレットの枠数は v2 の Wave Pattern と同じ");
  for (int s = 0; s < Wave::PALETTE_SIZE; ++s) {
    bool nes = false;
    palette.slots[(size_t)s] = slotFromLegacyWave(k.patternWaves[(size_t)s], k.memory, nes);
    // 鳴らさない枠の NES は数えない
    for (auto v : k.pattern) {
      if ((WAVEPATTERN_TYPES - 1) - juce::jlimit(0, WAVEPATTERN_TYPES - 1, v) == s) {
        dcBlock = dcBlock || nes;
        break;
      }
    }
  }
  for (auto v : k.pattern) {
    row.steps.push_back((WAVEPATTERN_TYPES - 1) - juce::jlimit(0, WAVEPATTERN_TYPES - 1, v));
  }
  if (k.patternLoop) {
    row.loopStart = 0;
    row.loopEnd = row.lastIndex();
  }
  setLengthSeconds(row, (double)k.patternStepTime);  // 0 は sanitize で 1 ms になる
}
}  // namespace

bool Knobs::operator==(const Knobs& o) const {
  using juce::exactlyEqual;
  return exactlyEqual(attack, o.attack) && exactlyEqual(decay, o.decay) && exactlyEqual(sustain, o.sustain) &&
         exactlyEqual(release, o.release) && colorType == o.colorType &&
         exactlyEqual(colorDuration, o.colorDuration) && sweep == o.sweep && exactlyEqual(sweepTime, o.sweepTime) &&
         oscWave == o.oscWave && patternEnabled == o.patternEnabled && patternLoop == o.patternLoop &&
         exactlyEqual(patternStepTime, o.patternStepTime) && pattern == o.pattern && patternWaves == o.patternWaves &&
         memory == o.memory;
}

Wave::Slot slotFromLegacyWave(int waveIndex, const Wave::CustomSamples& memory, bool& nesSquare) {
  using Wave::Shape;
  using Wave::Slot;
  nesSquare = false;
  switch (waveIndex) {
    case WAVE_NES_SQUARE:      nesSquare = true; return Slot::builtin(Shape::Square50);
    case WAVE_NES_SQUARE25:    nesSquare = true; return Slot::builtin(Shape::Square25);
    case WAVE_NES_SQUARE125:   nesSquare = true; return Slot::builtin(Shape::Square12);
    case WAVE_NES_TRIANGLE:    return Slot::builtin(Shape::StepTriangle);
    case WAVE_NES_LONG_NOISE:  return Slot::builtin(Shape::NoiseLong);
    case WAVE_NES_SHORT_NOISE: return Slot::builtin(Shape::NoiseShort);
    case WAVE_SQUARE:          return Slot::builtin(Shape::Square50);
    case WAVE_SQUARE25:        return Slot::builtin(Shape::Square25);
    case WAVE_SQUARE125:       return Slot::builtin(Shape::Square12);
    case WAVE_TRIANGLE:        return Slot::builtin(Shape::Triangle);
    case WAVE_SINE:            return Slot::builtin(Shape::Sine);
    case WAVE_SAW:             return Slot::builtin(Shape::Saw);
    case WAVE_NOISE:           return Slot::builtin(Shape::NoiseWhite);
    case WAVE_ROUGH_SINE:      return Slot::customOf(Wave::roughSineTemplate());
    case WAVE_ROUGH_SAW:       return Slot::customOf(Wave::roughSawTemplate());
    case WAVE_ROUGH_NOISE:     return Slot::builtin(Shape::NoiseRough);
    case WAVE_MEMORY:          return Slot::customOf(memory);
    default:                   return Slot::builtin(Shape::Square50);
  }
}

Knobs read(const ChipOscillatorParameters& osc, const SweepParameters& sweep, const WavePatternParameters& pattern,
           const WaveformMemoryParameters& memory) {
  Knobs k;
  k.attack = osc.Attack->get();
  k.decay = osc.Decay->get();
  k.sustain = osc.Sustain->get();
  k.release = osc.Release->get();
  k.colorType = osc.ColorType->getIndex();
  k.colorDuration = osc.ColorDuration->get();
  k.oscWave = osc.OscWaveType->getIndex();
  k.sweep = sweep.SweepSwitch->getIndex();
  k.sweepTime = sweep.SweepTime->get();
  k.patternEnabled = pattern.PatternEnabled->get();
  k.patternLoop = pattern.LoopEnabled->get();
  k.patternStepTime = pattern.StepTime->get();
  for (size_t i = 0; i < k.pattern.size(); ++i) {
    k.pattern[i] = pattern.WavePatternArray[i]->get();
  }
  for (size_t i = 0; i < k.patternWaves.size(); ++i) {
    k.patternWaves[i] = pattern.WaveTypes[i]->getIndex();
  }
  for (size_t i = 0; i < k.memory.size(); ++i) {
    k.memory[i] = memory.WaveSamplesArray[i]->get();
  }
  return k;
}

void reserve(StepTable::Table& table) {
  for (auto& row : table.rows) {
    row.steps.reserve((size_t)StepTable::STEP_MAX);
  }
}

void convert(const Knobs& knobs, StepTable::Table& table, Wave::Palette& palette, bool& dcBlock) {
  convertAdsr(knobs, table.row(RowKind::Volume));
  convertColor(knobs, table.row(RowKind::Arpeggio));
  convertSweep(knobs, table.row(RowKind::Pitch));
  convertWave(knobs, table.row(RowKind::Wave), palette, dcBlock);
  clearRow(table.row(RowKind::Cutoff));
  table.sanitize();
}

}  // namespace LegacyConversion
