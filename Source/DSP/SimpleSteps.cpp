#include "SimpleSteps.h"

#include <cmath>

namespace SimpleSteps {

namespace {
using StepEdit::Shape;

// 型の中身（Tile と同じ並び）。shape が Count なら pattern（くり返す値）か curve（1 回だけの値）、
// どちらも無ければ「なし」（空の行）
struct Recipe {
  Shape shape;
  float strength;
  bool loop;  // 1 回だけの型でも、作った後に setLoops で変えられる
  std::vector<int> pattern = {};
  int (*curve)(int i, int n) = nullptr;
};

int ramp(double from, double to, int i, int n) {
  return (int)std::lround(from + (to - from) * (double)i / (double)juce::jmax(1, n - 1));
}

// 音量（0〜15）
int staccato(int i, int n) { return i < juce::jmax(1, n / 8) ? 15 : 0; }
int organ(int, int) { return 15; }
int piano(int i, int n) { return (int)std::lround(5.0 + 10.0 * std::exp(-6.0 * (double)i / (double)juce::jmax(1, n - 1))); }
int twice(int i, int n) {
  const int half = juce::jmax(1, n / 2);
  return i < half ? ramp(15.0, 0.0, i, half) : ramp(10.0, 0.0, i - half, n - half);
}
int bounce(int i, int n) {
  constexpr double HEIGHTS[] = {15.0, 10.0, 6.0, 3.0};
  const int part = juce::jmax(1, n / 4);
  const int k = juce::jmin(3, i / part);
  return ramp(HEIGHTS[k], 0.0, i - k * part, part + 1);
}
int hill(int i, int n) {
  const double t = (double)i / (double)juce::jmax(1, n - 1);
  return (int)std::lround(15.0 * (1.0 - std::abs(2.0 * t - 1.0)));
}
// 音程（セント）
int scoop(int i, int n) {
  const int q = juce::jmax(1, n / 4);
  return i < q ? (int)std::lround(-200.0 * (double)(q - i) / (double)q) : 0;
}
int fall(int i, int n) {
  const int start = n * 3 / 4;
  return i < start ? 0 : (int)std::lround(-600.0 * (double)(i - start + 1) / (double)juce::jmax(1, n - start));
}
int laser(int i, int n) { return ramp(1200.0, -1200.0, i, n); }
int coin(int i, int n) { return i < juce::jmax(1, n / 4) ? 0 : 500; }

const std::vector<Tile> VOLUME_TILES = {{"ポン", "Pluck"},    {"のばす", "Hold"},     {"ふわっ", "Swell"},
                                        {"トレモロ", "Tremolo"}, {"ポツ", "Staccato"},   {"ずっと", "Organ"},
                                        {"ピアノ", "Piano"},    {"2 回", "Double"},     {"刻む", "Gate"},
                                        {"はずむ", "Bounce"},   {"山", "Rise and fall"}};
const std::vector<Recipe> VOLUME_RECIPES = {{Shape::Decay, 1.0f, false},
                                            {Shape::Adsr, 1.0f, false},
                                            {Shape::Swell, 1.0f, false},
                                            {Shape::Tremolo, 0.6f, true},
                                            {Shape::Count, 0.0f, false, {}, staccato},
                                            {Shape::Count, 0.0f, false, {}, organ},
                                            {Shape::Count, 0.0f, false, {}, piano},
                                            {Shape::Count, 0.0f, false, {}, twice},
                                            {Shape::Count, 0.0f, true, {15, 15, 0, 0}},
                                            {Shape::Count, 0.0f, false, {}, bounce},
                                            {Shape::Count, 0.0f, false, {}, hill}};

const std::vector<Tile> PITCH_TILES = {{"なし", "None"},     {"上がる", "Rise"},    {"下がる", "Drop"},
                                       {"ドラム", "Drum"},    {"しゃくる", "Scoop"}, {"落とす", "Fall"},
                                       {"ゆれる", "Vibrato"}, {"トリル", "Trill"},   {"レーザー", "Laser"},
                                       {"サイレン", "Siren"}, {"コイン", "Coin"}};
const std::vector<Recipe> PITCH_RECIPES = {{Shape::Count, 0.0f, false},
                                           {Shape::PitchUp, 0.25f, false},
                                           {Shape::PitchDown, 0.25f, false},
                                           {Shape::PitchDown, 1.0f, false},
                                           {Shape::Count, 0.0f, false, {}, scoop},
                                           {Shape::Count, 0.0f, false, {}, fall},
                                           {Shape::Count, 0.0f, true, {0, 25, 40, 25, 0, -25, -40, -25}},
                                           {Shape::Count, 0.0f, true, {0, 0, 200, 200}},
                                           {Shape::Count, 0.0f, false, {}, laser},
                                           {Shape::Count, 0.0f, true, {0, 150, 300, 450, 600, 450, 300, 150}},
                                           {Shape::Count, 0.0f, false, {}, coin}};

const std::vector<Tile> ARP_TILES = {{"なし", "None"},          {"メジャー", "Major"},      {"マイナー", "Minor"},
                                     {"オクターブ", "Octave"},   {"サス 4", "Sus4"},         {"メジャー 7", "Major 7"},
                                     {"マイナー 7", "Minor 7"},  {"ディム", "Diminished"},   {"パワー", "Power"},
                                     {"5 度と 8 度", "Fifth + octave"}, {"上り下り", "Up and down"}};
const std::vector<Recipe> ARP_RECIPES = {{Shape::Count, 0.0f, true},
                                         {Shape::ArpMajor, 0.0f, true},
                                         {Shape::ArpMinor, 0.0f, true},
                                         {Shape::ArpOctave, 0.0f, true},
                                         {Shape::Count, 0.0f, true, {0, 5, 7}},
                                         {Shape::Count, 0.0f, true, {0, 4, 7, 11}},
                                         {Shape::Count, 0.0f, true, {0, 3, 7, 10}},
                                         {Shape::Count, 0.0f, true, {0, 3, 6}},
                                         {Shape::Count, 0.0f, true, {0, 7}},
                                         {Shape::Count, 0.0f, true, {0, 7, 12}},
                                         {Shape::Count, 0.0f, true, {0, 4, 7, 12, 7, 4}}};

const std::vector<Tile> NO_TILES;

const std::vector<Tile> WAVE_TILES = {{"矩形", "Square"},      {"細い矩形", "Pulse 25%"},    {"針の矩形", "Pulse 12.5%"},
                                      {"三角", "Triangle"},    {"段の三角", "Step triangle"}, {"サイン", "Sine"},
                                      {"ノコギリ", "Saw"},     {"ノイズ", "Noise"},          {"金属ノイズ", "Metal noise"},
                                      {"打撃", "Hit"}};
constexpr Wave::Shape WAVE_SHAPES[] = {Wave::Shape::Square50, Wave::Shape::Square25,     Wave::Shape::Square12,
                                       Wave::Shape::Triangle, Wave::Shape::StepTriangle, Wave::Shape::Sine,
                                       Wave::Shape::Saw,      Wave::Shape::NoiseLong,    Wave::Shape::NoiseShort};
constexpr int HIT_TILE = (int)std::size(WAVE_SHAPES);

bool isNone(const Recipe& r) { return r.shape == Shape::Count && r.pattern.empty() && r.curve == nullptr; }
constexpr int HIT_NOISE_STEPS = 2;

const std::vector<Recipe>& recipesFor(RowKind kind) {
  static const std::vector<Recipe> none;
  switch (kind) {
    case RowKind::Volume: return VOLUME_RECIPES;
    case RowKind::Pitch: return PITCH_RECIPES;
    case RowKind::Arpeggio: return ARP_RECIPES;
    case RowKind::Wave:
    case RowKind::Cutoff: break;
  }
  return none;
}

bool sameShape(const Row& a, const Row& b) {
  return a.steps == b.steps && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd && a.releasePoint == b.releasePoint &&
         a.mode == b.mode && a.interpolation == b.interpolation;
}

int lengthOrDefault(int length) { return length > 0 ? juce::jmin(length, StepTable::STEP_MAX) : DEFAULT_STEPS; }

std::vector<int> usedSlots(const Row& wave) {
  std::vector<int> used((size_t)Wave::PALETTE_SIZE, 0);
  if (wave.isEmpty()) {
    used[0] = 1;
  }
  for (int v : wave.steps) {
    used[(size_t)juce::jlimit(0, Wave::PALETTE_SIZE - 1, v)] += 1;
  }
  return used;
}
}  // namespace

//==============================================================================
RowDefault defaultsFor(RowKind kind) {
  switch (kind) {
    case RowKind::Volume: return {16, 30};    // 約 0.5 秒の音量の形
    case RowKind::Pitch: return {16, 60};     // 音程は細かく
    case RowKind::Wave: return {8, 60};       // 形の切り替えは鳴り始めの短い間
    case RowKind::Arpeggio: return {8, 60};   // 1 フレームごとの速いアルペジオ
    case RowKind::Cutoff: break;
  }
  return {DEFAULT_STEPS, 60};
}

namespace {
template <typename T, size_t N>
int nextChoice(const T (&choices)[N], double value, int dir) {
  const int n = (int)N;
  int nearest = 0;
  for (int i = 1; i < n; ++i) {
    if (std::abs(std::log((double)choices[i] / value)) < std::abs(std::log((double)choices[nearest] / value))) {
      nearest = i;
    }
  }
  // 段の間にいるなら、動かす向きの次の段へ
  if (dir > 0 && (double)choices[nearest] > value * 1.001) {
    return (int)choices[nearest];
  }
  if (dir < 0 && (double)choices[nearest] < value * 0.999) {
    return (int)choices[nearest];
  }
  return (int)choices[juce::jlimit(0, n - 1, nearest + dir)];
}
}  // namespace

int stepsPerSecond(const Row& row) { return row.length.tempoSync ? 0 : juce::roundToInt(1.0 / row.length.seconds(0.0)); }

int nextSpeed(int sps, int dir) { return nextChoice(SPEEDS, (double)juce::jmax(1, sps), dir); }

int nextDivision(int division, int dir) { return nextChoice(DIVISIONS, (double)juce::jmax(1, division), dir); }

bool stepRowSpeed(Row& row, int dir) {
  auto& length = row.length;
  if (length.tempoSync) {
    const int next = nextDivision(length.division, dir);
    if (next == length.division) {
      return false;
    }
    length.division = next;
    return true;
  }
  const double now = 1.0 / length.seconds(0.0);
  const int next = nextChoice(SPEEDS, now, dir);
  if (std::abs((double)next - now) < 0.01) {
    return false;
  }
  length.ms = 1000.0f / (float)next;
  return true;
}

void applyDefaultSpeed(Row& row, RowKind kind) {
  row.length = StepTable::StepLength{};
  row.length.ms = 1000.0f / (float)defaultsFor(kind).stepsPerSecond;
}

int nextStepCount(int count, int dir) {
  const int n = (int)std::size(STEP_COUNTS);
  int nearest = 0;
  for (int i = 1; i < n; ++i) {
    if (std::abs(STEP_COUNTS[i] - count) < std::abs(STEP_COUNTS[nearest] - count)) {
      nearest = i;
    }
  }
  // 段の間にいるなら、動かす向きの次の段へ
  if (dir > 0 && STEP_COUNTS[nearest] > count) {
    return STEP_COUNTS[nearest];
  }
  if (dir < 0 && STEP_COUNTS[nearest] < count) {
    return STEP_COUNTS[nearest];
  }
  return STEP_COUNTS[juce::jlimit(0, n - 1, nearest + dir)];
}

void setRowStepCount(Row& row, RowKind kind, int count) {
  count = juce::jlimit(1, StepTable::STEP_MAX, count);
  if (row.isEmpty() || (int)row.steps.size() == count) {
    return;
  }
  const auto length = row.length;
  const bool loop = loops(row);
  const int tile = kind == RowKind::Wave ? -1 : matchTile(kind, row);
  if (tile >= 0) {  // 空の行は飛ばしたので「なし」は来ない
    row = makeTile(kind, tile, count);
    if (loops(row) != loop) {
      setLoops(row, kind, loop);
    }
  } else {
    // 最後のステップをのばすか切る。行全体のループは新しい長さでも行全体にする
    const int oldLast = row.lastIndex();
    StepEdit::setLength(row, kind, count);
    if (loop && row.loopStart == 0 && (row.loopEnd == oldLast || row.loopEnd < 0)) {
      setLoops(row, kind, true);
    }
  }
  row.length = length;
}

bool loops(const Row& row) { return row.hasLoop(); }

void setLoops(Row& row, RowKind kind, bool loop) {
  if (row.isEmpty()) {
    return;
  }
  if (!loop) {
    StepEdit::clearLoop(row);
  } else if (row.releasePoint > 0) {
    StepEdit::setLoop(row, kind, 0, row.releasePoint - 1);  // 押している間はリリース点の手前をくり返す
  } else {
    StepEdit::clearRelease(row);
    StepEdit::setLoop(row, kind, 0, row.lastIndex());
  }
}

int releaseStep(const Row& row) { return row.isEmpty() ? -1 : row.releasePoint; }

void setRelease(Row& row, RowKind kind, int step) {
  if (row.isEmpty()) {
    return;
  }
  const bool loop = loops(row);
  if (step < 0 || step > row.lastIndex()) {
    StepEdit::clearRelease(row);
  } else {
    StepEdit::setRelease(row, kind, step);
  }
  if (loop) {
    setLoops(row, kind, true);
  }
}

//==============================================================================
const std::vector<Tile>& tilesFor(RowKind kind) {
  switch (kind) {
    case RowKind::Volume: return VOLUME_TILES;
    case RowKind::Pitch: return PITCH_TILES;
    case RowKind::Arpeggio: return ARP_TILES;
    case RowKind::Wave: return WAVE_TILES;
    case RowKind::Cutoff: break;
  }
  return NO_TILES;
}

Row makeTile(RowKind kind, int index, int length) {
  Row row;
  const auto& recipes = recipesFor(kind);
  if (index < 0 || index >= (int)recipes.size()) {
    return row;
  }
  const auto& recipe = recipes[(size_t)index];
  if (isNone(recipe)) {
    return row;  // なし
  }
  length = lengthOrDefault(length);
  if (recipe.shape != Shape::Count) {
    StepEdit::applyShape(row, kind, recipe.shape, length, recipe.strength);
  } else {
    row.steps.resize((size_t)length);
    for (int i = 0; i < length; ++i) {
      row.steps[(size_t)i] = recipe.curve != nullptr ? recipe.curve(i, length)
                                                     : recipe.pattern[(size_t)i % recipe.pattern.size()];
    }
    row.mode = kind == RowKind::Pitch      ? (int)StepTable::PitchMode::Absolute
               : kind == RowKind::Arpeggio ? (int)StepTable::ArpeggioMode::Relative
                                           : 0;
  }
  if (recipe.loop) {
    // 型のくり返し（アルペジオなら 3 音ずつ）が切れないよう、長さを超えない倍数でループさせる
    const int pattern = juce::jmax(1, row.loopEnd - row.loopStart + 1);
    const int patternSize = !recipe.pattern.empty()                                              ? (int)recipe.pattern.size()
                            : recipe.shape == Shape::ArpMajor || recipe.shape == Shape::ArpMinor ? 3
                            : recipe.shape == Shape::ArpOctave                                  ? 2
                            : recipe.shape == Shape::Tremolo                                    ? 4
                                                                                                : pattern;
    StepEdit::setLength(row, kind, length);
    const int loopEnd = juce::jmax(patternSize, (length / patternSize) * patternSize) - 1;
    StepEdit::setLoop(row, kind, 0, juce::jmin(loopEnd, row.lastIndex()));
  } else {
    StepEdit::setLength(row, kind, length);
    StepEdit::clearLoop(row);
  }
  row.sanitize(kind);
  return row;
}

int matchTile(RowKind kind, const Row& row) {
  const auto& recipes = recipesFor(kind);
  for (int i = 0; i < (int)recipes.size(); ++i) {
    if (isNone(recipes[(size_t)i])) {
      if (row.isEmpty()) {
        return i;
      }
      continue;
    }
    if (!row.isEmpty()) {
      auto made = makeTile(kind, i, (int)row.steps.size());
      // 1 回だけ／くり返すは別に切り替えられるので、ループの有無は比べない
      if (loops(row) != loops(made)) {
        setLoops(made, kind, loops(row));
      }
      if (sameShape(made, row)) {
        return i;
      }
    }
  }
  return -1;
}

//==============================================================================
const std::vector<Tile>& waveTiles() { return WAVE_TILES; }
int waveTileCount() { return (int)std::size(WAVE_SHAPES); }
Wave::Shape waveTileShape(int index) { return WAVE_SHAPES[juce::jlimit(0, waveTileCount() - 1, index)]; }

void applyWaveTile(Patch::Layer& layer, int index, int length) {
  if (index < 0 || index >= (int)WAVE_TILES.size()) {
    return;
  }
  length = lengthOrDefault(length);
  auto& row = layer.table.rows[(size_t)RowKind::Wave];
  const auto timing = row.length;
  row = Row{};
  row.length = timing;
  if (index == HIT_TILE) {
    layer.palette.slots[0] = Wave::Slot::builtin(Wave::Shape::Square50);
    layer.palette.slots[1] = Wave::Slot::builtin(Wave::Shape::NoiseLong);
    row.steps.assign((size_t)length, 0);
    std::fill(row.steps.begin(), row.steps.begin() + juce::jmin(length, HIT_NOISE_STEPS), 1);
  } else {
    layer.palette.slots[0] = Wave::Slot::builtin(WAVE_SHAPES[index]);
    row.steps.assign((size_t)length, 0);
  }
  row.sanitize(RowKind::Wave);
}

const Wave::Slot& slotAt(const Patch::Layer& layer, int step) {
  const auto& row = layer.table.row(RowKind::Wave);
  if (row.isEmpty()) {
    return layer.palette.slots[0];
  }
  const int v = row.at(juce::jlimit(0, row.lastIndex(), step));
  return layer.palette.slots[(size_t)juce::jlimit(0, Wave::PALETTE_SIZE - 1, v)];
}

int matchWaveTile(const Patch::Layer& layer) {
  const auto& row = layer.table.row(RowKind::Wave);
  const int n = juce::jmax(1, (int)row.steps.size());
  for (int t = 0; t < waveTileCount(); ++t) {
    bool all = true;
    for (int i = 0; i < n && all; ++i) {
      all = slotAt(layer, i) == Wave::Slot::builtin(WAVE_SHAPES[t]);
    }
    if (all) {
      return t;
    }
  }
  if ((int)row.steps.size() > HIT_NOISE_STEPS) {
    bool hit = true;
    for (int i = 0; i < n && hit; ++i) {
      const auto shape = i < HIT_NOISE_STEPS ? Wave::Shape::NoiseLong : Wave::Shape::Square50;
      hit = slotAt(layer, i) == Wave::Slot::builtin(shape);
    }
    if (hit) {
      return HIT_TILE;
    }
  }
  return -1;
}

bool paintWave(Patch::Layer& layer, int step, Wave::Shape shape, int length) {
  auto& row = layer.table.rows[(size_t)RowKind::Wave];
  length = lengthOrDefault(juce::jmax(length, (int)row.steps.size()));
  if (step < 0 || step >= length) {
    return false;
  }
  const auto wanted = Wave::Slot::builtin(shape);
  int slot = -1;
  for (int i = 0; i < Wave::PALETTE_SIZE && slot < 0; ++i) {
    if (layer.palette.slots[(size_t)i] == wanted) {
      slot = i;
    }
  }
  if (slot < 0) {
    // 行で使っていない枠（今塗るステップだけが使っている枠も含む）を書き換える
    auto used = usedSlots(row);
    if (!row.isEmpty() && step < (int)row.steps.size()) {
      used[(size_t)juce::jlimit(0, Wave::PALETTE_SIZE - 1, row.at(step))] -= 1;
    }
    for (int i = 0; i < Wave::PALETTE_SIZE && slot < 0; ++i) {
      if (used[(size_t)i] == 0) {
        slot = i;
      }
    }
    if (slot < 0) {
      return false;
    }
    layer.palette.slots[(size_t)slot] = wanted;
  }
  if (row.isEmpty()) {
    row.steps.assign((size_t)length, 0);  // 空の行は A のまま並べてから塗る
  }
  StepEdit::setStep(row, RowKind::Wave, step, slot);
  row.sanitize(RowKind::Wave);
  return true;
}

//==============================================================================
int brightness(const Row& cutoff) {
  if (cutoff.isEmpty()) {
    return 100;
  }
  for (int v : cutoff.steps) {
    if (v != cutoff.steps.front()) {
      return -1;
    }
  }
  return cutoff.steps.front();
}

void setBrightness(Row& cutoff, int value, int length) {
  value = juce::jlimit(0, 100, value);
  const auto timing = cutoff.length;
  cutoff = Row{};
  cutoff.length = timing;
  if (value < 100) {
    cutoff.steps.assign((size_t)lengthOrDefault(length), value);
  }
}

}  // namespace SimpleSteps
