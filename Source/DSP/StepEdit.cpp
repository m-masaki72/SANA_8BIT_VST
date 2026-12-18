#include "StepEdit.h"

#include <cmath>

namespace StepEdit {

using StepTable::STEP_MAX;

namespace {
struct ShapeInfo {
  const char* label;
  const char* key;
};
const ShapeInfo SHAPES[] = {
#define SANA_STEP_SHAPE_INFO(id, label, key) {label, key},
    SANA_STEP_SHAPES(SANA_STEP_SHAPE_INFO)
#undef SANA_STEP_SHAPE_INFO
};

int roundToStep(double v) { return (int)std::lround(v); }

// 長さを pattern の倍数に切り上げる（上限 STEP_MAX 以下の倍数）
int roundUpToMultiple(int length, int pattern) {
  const int maxLength = STEP_MAX / pattern * pattern;
  return juce::jlimit(pattern, maxLength, (length + pattern - 1) / pattern * pattern);
}

// pattern を length まで繰り返し、全体をループにする
void fillLoop(Row& row, const std::vector<int>& pattern, int length) {
  const int n = roundUpToMultiple(length, (int)pattern.size());
  row.steps.resize((size_t)n);
  for (int i = 0; i < n; ++i) {
    row.steps[(size_t)i] = pattern[(size_t)(i % (int)pattern.size())];
  }
  row.loopStart = 0;
  row.loopEnd = n - 1;
}

// from から to まで length ステップで直線に変える
void fillRamp(Row& row, double from, double to, int length) {
  row.steps.resize((size_t)length);
  for (int i = 0; i < length; ++i) {
    const double t = length > 1 ? (double)i / (double)(length - 1) : 0.0;
    row.steps[(size_t)i] = roundToStep(from + (to - from) * t);
  }
}
}  // namespace

const char* rowName(RowKind kind) {
  switch (kind) {
    case RowKind::Volume: return "Volume";
    case RowKind::Arpeggio: return "Arpeggio";
    case RowKind::Pitch: return "Pitch";
    case RowKind::Wave: return "Wave";
    case RowKind::Cutoff: return "Cutoff";
  }
  return "";
}

void setLength(Row& row, RowKind kind, int length) {
  length = juce::jlimit(0, STEP_MAX, length);
  if (length == 0) {
    row.steps.clear();
  } else {
    const int fill = row.isEmpty() ? StepTable::rangeOf(kind).defaultValue : row.steps.back();
    row.steps.resize((size_t)length, fill);
  }
  row.sanitize(kind);
}

void setStep(Row& row, RowKind kind, int index, int value) {
  if (index < 0 || index >= STEP_MAX) {
    return;
  }
  if (index >= (int)row.steps.size()) {
    setLength(row, kind, index + 1);
  }
  const auto range = StepTable::rangeOf(kind);
  row.steps[(size_t)index] = juce::jlimit(range.min, range.max, value);
}

void drawLine(Row& row, RowKind kind, int i0, int v0, int i1, int v1) {
  if (i0 == i1) {
    setStep(row, kind, i1, v1);
    return;
  }
  const int step = i1 > i0 ? 1 : -1;
  for (int i = i0;; i += step) {
    const double t = (double)(i - i0) / (double)(i1 - i0);
    setStep(row, kind, i, roundToStep((double)v0 + (double)(v1 - v0) * t));
    if (i == i1) {
      break;
    }
  }
}

std::vector<int> copyRange(const Row& row, int from, int to) {
  if (row.isEmpty()) {
    return {};
  }
  if (from > to) {
    std::swap(from, to);
  }
  from = juce::jlimit(0, row.lastIndex(), from);
  to = juce::jlimit(0, row.lastIndex(), to);
  return {row.steps.begin() + from, row.steps.begin() + to + 1};
}

void paste(Row& row, RowKind kind, int at, const std::vector<int>& values) {
  at = juce::jmax(0, at);
  for (size_t k = 0; k < values.size() && at + (int)k < STEP_MAX; ++k) {
    setStep(row, kind, at + (int)k, values[k]);
  }
}

void setLoop(Row& row, RowKind kind, int start, int end) {
  row.loopStart = juce::jmin(start, end);
  row.loopEnd = juce::jmax(start, end);
  row.sanitize(kind);
}

void clearLoop(Row& row) { row.loopStart = row.loopEnd = -1; }

void setRelease(Row& row, RowKind kind, int index) {
  row.releasePoint = index;
  row.sanitize(kind);
}

void clearRelease(Row& row) { row.releasePoint = -1; }

const char* shapeLabel(Shape shape) {
  const int i = (int)shape;
  return i >= 0 && i < SHAPE_COUNT ? SHAPES[i].label : "";
}

const char* shapeKey(Shape shape) {
  const int i = (int)shape;
  return i >= 0 && i < SHAPE_COUNT ? SHAPES[i].key : "";
}

bool shapeFromKey(const juce::String& key, Shape& shape) {
  for (int i = 0; i < SHAPE_COUNT; ++i) {
    if (key == SHAPES[i].key) {
      shape = (Shape)i;
      return true;
    }
  }
  return false;
}

std::vector<Shape> shapesFor(RowKind kind) {
  switch (kind) {
    case RowKind::Volume:
      return {Shape::Adsr, Shape::Decay, Shape::Swell, Shape::Tremolo, Shape::DelayedStart};
    case RowKind::Arpeggio:
      return {Shape::ArpMajor, Shape::ArpMinor, Shape::ArpOctave};
    case RowKind::Pitch:
      return {Shape::PitchUp, Shape::PitchDown};
    case RowKind::Cutoff:
      return {Shape::Wah, Shape::Decay, Shape::Swell, Shape::Adsr};
    case RowKind::Wave:
      break;
  }
  return {};
}

void applyShape(Row& row, RowKind kind, Shape shape, int length, float strength) {
  length = juce::jlimit(1, STEP_MAX, length);
  const double s = (double)juce::jlimit(0.0f, 1.0f, strength);
  const auto range = StepTable::rangeOf(kind);
  const double top = (double)range.max * s;  // 強さ = 高さ（Volume なら 15 × 強さ）

  row.steps.clear();
  row.loopStart = row.loopEnd = row.releasePoint = -1;

  switch (shape) {
    case Shape::Adsr: {
      // 立ち上がり 1/8、減衰 1/4 で 6 割まで下げてリリース点で保ち、残りで 0 まで下げる
      length = juce::jmax(4, length);
      const int attack = juce::jmax(1, length / 8);
      const int decay = juce::jmax(1, length / 4);
      const int rest = length - attack - decay;
      const double sustain = top * 0.6;
      for (int i = 0; i < attack; ++i) {
        row.steps.push_back(roundToStep(top * (double)(i + 1) / (double)attack));
      }
      for (int j = 1; j <= decay; ++j) {
        row.steps.push_back(roundToStep(top + (sustain - top) * (double)j / (double)decay));
      }
      row.releasePoint = (int)row.steps.size() - 1;
      for (int k = 1; k <= rest; ++k) {
        row.steps.push_back(roundToStep(sustain * (1.0 - (double)k / (double)rest)));
      }
      break;
    }
    case Shape::Decay:
      fillRamp(row, top, 0.0, length);
      break;
    case Shape::Swell:
      fillRamp(row, 0.0, top, length);
      break;
    case Shape::Tremolo: {
      // 強さ = 揺れの深さ。最大から (1 − 強さ) 倍までを 4 ステップで往復する
      const double hi = (double)range.max;
      const double lo = hi * (1.0 - s);
      const int mid = roundToStep((hi + lo) / 2.0);
      fillLoop(row, {roundToStep(hi), mid, roundToStep(lo), mid}, length);
      break;
    }
    case Shape::DelayedStart: {
      // 強さ = 遅れの長さ（最大で長さの半分）。遅れの間は最小、その後は最大
      const int delay = juce::jlimit(1, juce::jmax(1, length - 1), roundToStep((double)length * 0.5 * s));
      row.steps.assign((size_t)juce::jmax(length, delay + 1), range.max);
      std::fill(row.steps.begin(), row.steps.begin() + delay, range.min);
      break;
    }
    case Shape::ArpMajor:
    case Shape::ArpMinor:
    case Shape::ArpOctave: {
      // 強さが半分以上なら 1 オクターブ上を足す
      std::vector<int> pattern = shape == Shape::ArpMajor   ? std::vector<int>{0, 4, 7}
                                 : shape == Shape::ArpMinor ? std::vector<int>{0, 3, 7}
                                                            : std::vector<int>{0, 12};
      if (s >= 0.5) {
        pattern.push_back(pattern.back() + (shape == Shape::ArpOctave ? 12 : 5));
      }
      fillLoop(row, pattern, length);
      row.mode = (int)StepTable::ArpeggioMode::Relative;
      break;
    }
    case Shape::PitchUp:
    case Shape::PitchDown: {
      // 強さ = 動く幅（最大 ±1200 セント = 1 オクターブ）
      const double cents = 1200.0 * s * (shape == Shape::PitchUp ? 1.0 : -1.0);
      fillRamp(row, 0.0, cents, length);
      row.mode = (int)StepTable::PitchMode::Absolute;
      break;
    }
    case Shape::Wah: {
      // 強さ = 開閉の深さ。最大と (1 − 強さ) 倍の間を 8 ステップの三角で往復する
      const double hi = (double)range.max;
      const double lo = hi * (1.0 - s);
      std::vector<int> pattern;
      for (int i = 0; i < 8; ++i) {
        const double t = i < 4 ? (double)i / 4.0 : (double)(8 - i) / 4.0;
        pattern.push_back(roundToStep(lo + (hi - lo) * t));
      }
      fillLoop(row, pattern, length);
      break;
    }
    case Shape::Count:
      break;
  }
  row.sanitize(kind);
}

}  // namespace StepEdit
