/*
  ==============================================================================

    StepTable.h
    V3 のステップ表（マクロ）。行のデータ（StepRow）と、ボイスごとの再生位置（StepCursor）。
    設計は docs/V3_AI_PRESET_PLAN.md §2.1。

    再生の決まり:
    - ノートオンで先頭から。ステップは「ステップの長さ」ごとに 1 つ進む
    - リリース点があれば、ノートオフまでリリース点で止まる。ノートオフでリリース点へ飛び、その先を再生する
      （リリース点より前でノートオフしたときも、リリース点へ飛ぶ）
    - ループはリリース点の前（ノートオフまで）か後（ノートオフ後）のどちらか一方にある時だけ働く。
      リリース点がなければ常に働く。リリース点をまたぐループは働かない
    - 最後のステップに来て、働くループがなければそこで止まる（isFinished）
    - 補間「直線」は、今のステップの値から次に進むステップの値へ、ステップの中でなめらかにつなぐ
    - Pitch 行の「累積」は、ステップに入るたびにその値を足していく（直線なら、ステップの中で少しずつ足す）

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <vector>

namespace StepTable {

constexpr int STEP_MAX = 128;           // 1 行のステップ数の上限
constexpr int ACCUMULATED_PITCH_MAX = 12000;  // 累積ピッチの上限（セント。v2 の Sweep の最大 ±10 オクターブ）

enum class RowKind { Volume, Arpeggio, Pitch, Wave, Cutoff };
constexpr int ROW_COUNT = 5;

enum class Interpolation { None, Linear };

// 音程の行のモード（FamiTracker 方式）。ほかの行では使わない
enum class ArpeggioMode { Relative, Fixed };
enum class PitchMode { Absolute, Accumulate };

struct RowRange {
  int min, max, defaultValue;
};

// 行の値の範囲と、ステップが空のときに返す既定値
inline RowRange rangeOf(RowKind kind) {
  switch (kind) {
    case RowKind::Volume:
      return {0, 15, 15};
    case RowKind::Arpeggio:
      return {-24, 24, 0};
    case RowKind::Pitch:
      return {-1200, 1200, 0};
    case RowKind::Wave:
      return {0, 3, 0};  // 波形パレットの A〜D
    case RowKind::Cutoff:
      return {0, 100, 100};
  }
  return {0, 0, 0};
}

// ステップの長さ: ms 指定、またはテンポ同期（division 分音符。16 なら 1/16）
struct StepLength {
  bool tempoSync = false;
  float ms = 1000.0f / 60.0f;  // 既定はチップの 1 フレーム（60 Hz）
  int division = 16;

  static constexpr double FALLBACK_BPM = 120.0;
  static constexpr float MS_MIN = 1.0f;
  static constexpr float MS_MAX = 10000.0f;

  // 1 ステップの秒数。bpm が取れない（0 以下）ときは 120 を使う
  double seconds(double bpm) const {
    if (tempoSync) {
      const double tempo = bpm > 0.0 ? bpm : FALLBACK_BPM;
      return 240.0 / (tempo * (double)juce::jmax(1, division));
    }
    return (double)juce::jlimit(MS_MIN, MS_MAX, ms) / 1000.0;
  }
};

struct Row {
  std::vector<int> steps;  // 空なら既定値を返し、処理もしない
  int loopStart = -1;      // ループ開始・終了（-1 はなし。両方そろって有効）
  int loopEnd = -1;
  int releasePoint = -1;  // -1 はなし
  Interpolation interpolation = Interpolation::None;
  int mode = 0;  // ArpeggioMode / PitchMode の値
  StepLength length;

  bool isEmpty() const { return steps.empty(); }
  int lastIndex() const { return (int)steps.size() - 1; }
  int at(int index) const { return steps[(size_t)index]; }

  bool hasLoop() const { return loopStart >= 0 && loopEnd >= loopStart; }

  // ループが今働くか（リリース前はリリース点より前、リリース後はリリース点以降のループだけ）
  bool isLoopActive(bool released) const {
    if (!hasLoop()) {
      return false;
    }
    if (releasePoint < 0) {
      return true;
    }
    return released ? loopStart >= releasePoint : loopEnd < releasePoint;
  }

  // index で止まるか（リリース点で待つ・最後で終わる）。1 ステップのループは止まらない
  bool stopsAt(int index, bool released) const {
    if (isLoopActive(released) && index == loopEnd) {
      return false;
    }
    return (!released && index == releasePoint) || index >= lastIndex();
  }

  // index の次に進むステップ。止まるなら index
  int nextIndex(int index, bool released) const {
    if (isLoopActive(released) && index == loopEnd) {
      return loopStart;
    }
    return stopsAt(index, released) ? index : index + 1;
  }

  // 範囲外の値・位置を直す（読込や AI の出力の後に呼ぶ）
  void sanitize(RowKind kind) {
    if ((int)steps.size() > STEP_MAX) {
      steps.resize((size_t)STEP_MAX);
    }
    const auto range = rangeOf(kind);
    for (auto& v : steps) {
      v = juce::jlimit(range.min, range.max, v);
    }
    const int last = lastIndex();
    auto fixIndex = [last](int i) { return (i < 0 || i > last) ? -1 : i; };
    loopStart = fixIndex(loopStart);
    loopEnd = fixIndex(loopEnd);
    if (loopStart < 0 || loopEnd < loopStart) {
      loopStart = loopEnd = -1;
    }
    releasePoint = fixIndex(releasePoint);
    if (kind == RowKind::Wave) {
      interpolation = Interpolation::None;  // 波形の枠は段差でしか切り替えない
    }
    if (kind == RowKind::Arpeggio || kind == RowKind::Pitch) {
      mode = juce::jlimit(0, 1, mode);
    } else {
      mode = 0;
    }
    length.ms = juce::jlimit(StepLength::MS_MIN, StepLength::MS_MAX, length.ms);
    length.division = juce::jlimit(1, 64, length.division);
  }
};

struct Table {
  std::array<Row, ROW_COUNT> rows;

  Row& row(RowKind kind) { return rows[(size_t)kind]; }
  const Row& row(RowKind kind) const { return rows[(size_t)kind]; }

  void sanitize() {
    for (int i = 0; i < ROW_COUNT; ++i) {
      rows[(size_t)i].sanitize((RowKind)i);
    }
  }
};

// 波形パレット: Wave 行の A〜D に当てる波形（WaveIndex）。自作の枠はステップ 4 で足す
constexpr int PALETTE_SIZE = 4;
struct WavePalette {
  std::array<int, PALETTE_SIZE> waves{};
};

// 1 行ぶんの再生位置。ボイスごと・行ごとに持つ。行のデータは参照で受け取り、ここには持たない
class Cursor {
 public:
  void start(const Row& row) {
    _index = 0;
    _phase = 0.0;
    _released = false;
    _accumulated = 0;
    if (!row.isEmpty()) {
      enter(row);
    }
  }

  void release(const Row& row) {
    _released = true;
    if (!row.isEmpty() && row.releasePoint >= 0 && _index < row.releasePoint) {
      _index = row.releasePoint;
      _phase = 0.0;
      enter(row);
    }
  }

  // steps ステップぶん進める（1 サンプルなら 1 / (ステップの秒数 × サンプルレート)）
  void advance(const Row& row, double steps) {
    if (row.isEmpty() || steps <= 0.0) {
      return;
    }
    _phase += steps;
    // 1 回で大きく進めても、ステップ数ぶん回れば十分（それ以上は同じ所を回るだけ）
    for (int guard = 0; _phase >= 1.0 && guard < STEP_MAX * 2; ++guard) {
      if (row.stopsAt(_index, _released)) {
        _phase = 0.0;  // リリース点・最後で止まる
        return;
      }
      _index = row.nextIndex(_index, _released);
      _phase -= 1.0;
      enter(row);
    }
    if (_phase >= 1.0) {
      _phase = 0.0;
    }
  }

  // 今の値（行の単位: 音量 0〜15、半音、セント、枠 0〜3、0〜100）
  float value(const Row& row, RowKind kind) const {
    if (row.isEmpty()) {
      return (float)rangeOf(kind).defaultValue;
    }
    const float current = (float)row.at(_index);
    const bool linear = row.interpolation == Interpolation::Linear;
    if (kind == RowKind::Pitch && row.mode == (int)PitchMode::Accumulate) {
      // 直線なら、入った時に足した値をステップの中で少しずつ足したように見せる
      const float base = (float)_accumulated;
      const float sum = linear ? base - current + current * (float)_phase : base;
      const auto lim = (float)ACCUMULATED_PITCH_MAX;
      return juce::jlimit(-lim, lim, sum);
    }
    if (!linear) {
      return current;
    }
    const float next = (float)row.at(row.nextIndex(_index, _released));
    return current + (next - current) * (float)_phase;
  }

  // 最後のステップで止まっている（働くループがない）。空の行は常に終わっている扱い
  bool isFinished(const Row& row) const {
    if (row.isEmpty()) {
      return true;
    }
    const bool holdingAtRelease = !_released && _index == row.releasePoint;
    return !holdingAtRelease && row.stopsAt(_index, _released);
  }

  // 再生中に行が差し替わって短くなったら、位置を行の中へ戻す（オーディオスレッドでブロックの頭に呼ぶ）
  void fit(const Row& row) {
    if (row.isEmpty()) {
      _index = 0;
      _phase = 0.0;
    } else if (_index > row.lastIndex()) {
      _index = row.lastIndex();
      _phase = 0.0;
    }
  }

  bool isReleased() const { return _released; }
  int index() const { return _index; }

 private:
  void enter(const Row& row) {
    _accumulated = juce::jlimit(-ACCUMULATED_PITCH_MAX, ACCUMULATED_PITCH_MAX, _accumulated + row.at(_index));
  }

  int _index = 0;
  double _phase = 0.0;
  bool _released = false;
  int _accumulated = 0;
};

}  // namespace StepTable
