#include "SimpleSteps.h"

#include <cmath>

namespace SimpleSteps {

namespace {
using StepEdit::Shape;

// 型の中身（Tile と同じ並び）。shape = Count は「なし」（空の行）
struct Recipe {
  Shape shape;
  float strength;
  bool loop;  // 1 回だけの型でも、作った後に setLoops で変えられる
};

const std::vector<Tile> VOLUME_TILES = {
    {"ポン", "Pluck", "鳴ってすぐ消える", "Starts loud and fades out"},
    {"のばす", "Hold", "押している間のばす", "Holds while the key is down"},
    {"ふわっ", "Swell", "ゆっくり大きくなる", "Fades in slowly"},
    {"トレモロ", "Tremolo", "音量が揺れる", "Volume wobbles"}};
const std::vector<Recipe> VOLUME_RECIPES = {
    {Shape::Decay, 1.0f, false}, {Shape::Adsr, 1.0f, false}, {Shape::Swell, 1.0f, false}, {Shape::Tremolo, 0.6f, true}};

const std::vector<Tile> PITCH_TILES = {
    {"なし", "None", "音程は動かない", "Pitch stays put"},
    {"上がる", "Rise", "出だしで音程が上がる", "Pitch rises at the start"},
    {"下がる", "Drop", "出だしで音程が下がる", "Pitch falls at the start"},
    {"ドラム", "Drum", "1 オクターブ一気に落ちる（キック・タム）", "Falls an octave fast (kick, tom)"}};
const std::vector<Recipe> PITCH_RECIPES = {
    {Shape::Count, 0.0f, false}, {Shape::PitchUp, 0.25f, false}, {Shape::PitchDown, 0.25f, false}, {Shape::PitchDown, 1.0f, false}};

const std::vector<Tile> ARP_TILES = {
    {"なし", "None", "和音を分けない", "No arpeggio"},
    {"メジャー", "Major", "明るい和音 (0, 4, 7)", "Major chord (0, 4, 7)"},
    {"マイナー", "Minor", "暗い和音 (0, 3, 7)", "Minor chord (0, 3, 7)"},
    {"オクターブ", "Octave", "1 オクターブ上と行き来", "Jumps an octave up and back"}};
const std::vector<Recipe> ARP_RECIPES = {
    {Shape::Count, 0.0f, true}, {Shape::ArpMajor, 0.0f, true}, {Shape::ArpMinor, 0.0f, true}, {Shape::ArpOctave, 0.0f, true}};

const std::vector<Tile> NO_TILES;

const std::vector<Tile> WAVE_TILES = {
    {"矩形", "Square", "まっすぐなファミコンの音", "Square wave (50 %)"},
    {"細い矩形", "Pulse", "細くて鼻にかかった音", "Pulse wave (25 %)"},
    {"三角", "Triangle", "やわらかいベースの音", "Triangle wave"},
    {"ノコギリ", "Saw", "明るくて太い音", "Saw wave"},
    {"ノイズ", "Noise", "ザーッという音（ドラム）", "Noise (drums)"},
    {"打撃", "Hit", "出だしだけノイズ、あとは矩形", "Noise at the start, then square"}};
constexpr Wave::Shape WAVE_SHAPES[] = {Wave::Shape::Square50, Wave::Shape::Square25, Wave::Shape::Triangle,
                                       Wave::Shape::Saw, Wave::Shape::NoiseLong};
constexpr int HIT_TILE = 5;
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
int stepCount(const Patch::Data& data) {
  int count = 0;
  for (const auto& layer : data.layers) {
    for (const auto& row : layer.table.rows) {
      count = juce::jmax(count, (int)row.steps.size());
    }
  }
  return count;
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

void setStepCount(Patch::Data& data, int count) {
  count = juce::jlimit(1, StepTable::STEP_MAX, count);
  for (auto& layer : data.layers) {
    for (int k = 0; k < StepTable::ROW_COUNT; ++k) {
      const auto kind = (RowKind)k;
      auto& row = layer.table.rows[(size_t)k];
      if (row.isEmpty() || (int)row.steps.size() == count) {
        continue;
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
  }
}

float nextSpeed(float percent, int dir) {
  const int n = (int)std::size(SPEEDS);
  int nearest = 0;
  for (int i = 1; i < n; ++i) {
    if (std::abs(std::log(SPEEDS[i] / percent)) < std::abs(std::log(SPEEDS[nearest] / percent))) {
      nearest = i;
    }
  }
  if (dir > 0 && SPEEDS[nearest] > percent * 1.001f) {
    return SPEEDS[nearest];
  }
  if (dir < 0 && SPEEDS[nearest] < percent * 0.999f) {
    return SPEEDS[nearest];
  }
  return SPEEDS[juce::jlimit(0, n - 1, nearest + dir)];
}

double baseStepsPerSecond(const Patch::Data& data) {
  for (const auto& layer : data.layers) {
    for (const auto& row : layer.table.rows) {
      if (!row.isEmpty()) {
        return row.length.tempoSync ? 0.0 : 1.0 / row.length.seconds(0.0);
      }
    }
  }
  return 1.0 / StepTable::StepLength{}.seconds(0.0);
}

bool loops(const Row& row) { return row.hasLoop(); }

void setLoops(Row& row, RowKind kind, bool loop) {
  if (row.isEmpty()) {
    return;
  }
  if (loop) {
    StepEdit::clearRelease(row);
    StepEdit::setLoop(row, kind, 0, row.lastIndex());
  } else {
    StepEdit::clearLoop(row);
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
  if (recipe.shape == Shape::Count) {
    return row;  // なし
  }
  length = lengthOrDefault(length);
  StepEdit::applyShape(row, kind, recipe.shape, length, recipe.strength);
  if (recipe.loop) {
    // 型のくり返し（アルペジオなら 3 音ずつ）が切れないよう、長さを超えない倍数でループさせる
    const int pattern = juce::jmax(1, row.loopEnd - row.loopStart + 1);
    const int patternSize = recipe.shape == Shape::ArpMajor || recipe.shape == Shape::ArpMinor ? 3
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
    if (recipes[(size_t)i].shape == Shape::Count) {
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
