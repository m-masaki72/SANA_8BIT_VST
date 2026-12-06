#include "StepCurve.h"

#include <algorithm>
#include <cmath>

namespace StepCurve {

namespace {
using StepTable::RowKind;

// a から b へ、t（0〜1）の位置の値
int segmentValue(Segment segment, int a, int b, double t) {
  switch (segment) {
    case Segment::Step: return a;
    case Segment::Curve: return a + (int)std::lround((double)(b - a) * (1.0 - (1.0 - t) * (1.0 - t)));
    case Segment::Linear: break;
  }
  return a + (int)std::lround((double)(b - a) * t);
}

// steps[from..to] を from と to の点の間の埋め方で作れるか
bool fits(const std::vector<int>& steps, int from, int to, Segment segment) {
  const int a = steps[(size_t)from];
  const int b = steps[(size_t)to];
  const double span = (double)(to - from);
  for (int s = from + 1; s < to; ++s) {
    if (segmentValue(segment, a, b, (double)(s - from) / span) != steps[(size_t)s]) {
      return false;
    }
  }
  return true;
}

// from から、その埋め方で届くいちばん遠い点
int reach(const std::vector<int>& steps, int from, Segment segment) {
  int best = from + 1;
  for (int to = from + 2; to < (int)steps.size(); ++to) {
    if (fits(steps, from, to, segment)) {
      best = to;
    } else if (segment == Segment::Step) {
      break;  // 段は途中で値が変わったらそれ以上は届かない
    }
  }
  return best;
}
}  // namespace

bool holdsOnly(RowKind kind) { return kind == RowKind::Arpeggio || kind == RowKind::Wave; }

const char* segmentName(Segment segment) {
  switch (segment) {
    case Segment::Linear: return "Linear";
    case Segment::Curve: return "Curve";
    case Segment::Step: return "Step";
  }
  return "";
}

std::vector<int> render(const std::vector<Key>& keys, int length, RowKind kind) {
  std::vector<int> steps;
  if (keys.empty() || length <= 0) {
    return steps;
  }
  auto sorted = keys;
  std::stable_sort(sorted.begin(), sorted.end(), [](const Key& a, const Key& b) { return a.step < b.step; });
  const auto range = StepTable::rangeOf(kind);
  const bool hold = holdsOnly(kind);
  steps.resize((size_t)length);
  size_t k = 0;
  for (int s = 0; s < length; ++s) {
    while (k + 1 < sorted.size() && sorted[k + 1].step <= s) {
      ++k;
    }
    const auto& a = sorted[k];
    int v = a.value;
    if (s > a.step && k + 1 < sorted.size()) {
      const auto& b = sorted[k + 1];
      const double t = (double)(s - a.step) / (double)(b.step - a.step);
      v = segmentValue(hold ? Segment::Step : a.segment, a.value, b.value, t);
    } else if (s < a.step) {
      v = a.value;  // 最初の点より前
    }
    steps[(size_t)s] = std::clamp(v, range.min, range.max);
  }
  return steps;
}

std::vector<Key> fromSteps(const std::vector<int>& steps, RowKind kind) {
  std::vector<Key> keys;
  const int n = (int)steps.size();
  if (n == 0) {
    return keys;
  }
  const bool hold = holdsOnly(kind);
  int i = 0;
  while (i < n - 1) {
    // いちばん遠くまで届く埋め方を選ぶ（同じなら Linear → Curve → Step）
    Segment best = Segment::Step;
    int bestTo = reach(steps, i, Segment::Step);
    if (!hold) {
      for (const auto segment : {Segment::Curve, Segment::Linear}) {
        const int to = reach(steps, i, segment);
        if (to >= bestTo) {
          bestTo = to;
          best = segment;
        }
      }
    }
    keys.push_back({i, steps[(size_t)i], best});
    i = bestTo;
  }
  keys.push_back({n - 1, steps[(size_t)(n - 1)], hold ? Segment::Step : Segment::Linear});
  return keys;
}

std::vector<Key> everyStep(const std::vector<int>& steps, RowKind kind) {
  std::vector<Key> keys;
  const auto segment = holdsOnly(kind) ? Segment::Step : Segment::Linear;
  for (size_t i = 0; i < steps.size(); ++i) {
    keys.push_back({(int)i, steps[i], segment});
  }
  return keys;
}

}  // namespace StepCurve
