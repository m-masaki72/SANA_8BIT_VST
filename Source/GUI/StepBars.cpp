#include "StepBars.h"

#include <array>

#include "../DSP/SimpleSteps.h"
#include "../DSP/Waveforms.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int PLAY_HZ = 30;
constexpr float GAP = 2.0f;
constexpr int WAVE_POINTS = 24;
constexpr float DRAG_START = 4.0f;    // 波形の行: これより動いたら塗り始める
constexpr float WHEEL_STEP = 0.1f;    // ホイール 1 目盛りの量（JUCE の deltaY）
constexpr float VALUE_MIN_CELL = 14.0f;  // これより細いマスには数字を書かない
constexpr float VALUE_ROW = 18.0f;       // E4: 上に値の行（破線の下）
constexpr float NUMBER_ROW = 14.0f;      // E4: 下にステップの番号
constexpr float SEGMENT_MIN = 6.0f;      // 棒の 1 区切りの最小の高さ（値の幅が広い行はいくつかまとめる）
constexpr float SEGMENT_GHOST = 0.09f;   // 消えている区切りの濃さ（液晶の焼け）

// 液晶の棒を区切りで描く: base から to まで、1 区切り unit px（すき間つき）
void fillSegments(Graphics& g, Rectangle<float> cell, float base, float to, float unit) {
  const float gap = unit >= 8.0f ? 2.0f : 1.0f;
  const float dir = to < base ? -1.0f : 1.0f;
  const int count = (int)std::ceil(std::abs(to - base) / unit - 0.01f);
  for (int k = 0; k < count; ++k) {
    const float a = base + dir * unit * (float)k;
    const float next = base + dir * unit * (float)(k + 1);
    const float b = dir > 0.0f ? std::min(next, to) : std::max(next, to);  // 最後の区切りは to で切る
    g.fillRect(Rectangle<float>::leftTopRightBottom(cell.getX(), std::min(a, b) + gap * 0.5f, cell.getRight(),
                                                    std::max(a, b) - gap * 0.5f));
  }
}

using StepTable::RowKind;

bool centred(RowKind kind) { return kind == RowKind::Pitch || kind == RowKind::Arpeggio; }

// 形ごとの小さな絵の点（-1..1）。作るのは形ごとに 1 回
const std::vector<float>& wavePoints(const Wave::Slot& slot) {
  static std::array<std::vector<float>, Wave::SHAPE_COUNT> cache;
  auto& points = cache[(size_t)slot.shape];
  if (points.empty() || slot.shape == Wave::Shape::Custom) {
    Waveforms waves;
    waves.setSampleRate(48000.0);
    points.assign((size_t)WAVE_POINTS, 0.0f);
    const float delta = MathConstants<float>::twoPi / (float)WAVE_POINTS;
    for (int i = 0; i < WAVE_POINTS; ++i) {
      points[(size_t)i] = jlimit(-1.0f, 1.0f, waves.render(slot, delta * (float)i, delta));
    }
  }
  return points;
}
}  // namespace

StepBars::StepBars(PlayMonitor& monitor) : _monitor(monitor) {
  setName("StepBars");
  setRepaintsOnMouseActivity(false);
}

StepBars::~StepBars() { stopTimer(); }

void StepBars::setContent(int layer, RowKind kind, const Patch::Layer& data, int displayCount) {
  _layer = layer;
  _kind = kind;
  _data = data;
  _displayCount = jlimit(1, StepTable::STEP_MAX, displayCount);
  repaint();
}

int StepBars::count() const {
  const auto& row = _data.table.row(_kind);
  return row.isEmpty() ? _displayCount : (int)row.steps.size();
}

Rectangle<float> StepBars::barArea() const {
  return getLocalBounds().toFloat().withTrimmedTop(VALUE_ROW + 4.0f).withTrimmedBottom(NUMBER_ROW).reduced(2.0f, 0.0f);
}

Rectangle<float> StepBars::numberArea() const {
  const auto area = barArea();
  return {area.getX(), area.getBottom(), area.getWidth(), (float)getHeight() - area.getBottom()};
}

Rectangle<float> StepBars::cellBounds(int step) const {
  const auto area = barArea();
  const float cellWidth = area.getWidth() / (float)count();
  return {area.getX() + cellWidth * (float)step, area.getY(), cellWidth, area.getHeight()};
}

int StepBars::stepAt(float x) const {
  const auto area = barArea();
  const int n = count();
  return jlimit(0, n - 1, (int)std::floor((x - area.getX()) / area.getWidth() * (float)n));
}

int StepBars::valueAt(float y) const {
  const auto range = StepTable::rangeOf(_kind);
  const auto area = barArea();
  const float ratio = jlimit(0.0f, 1.0f, (area.getBottom() - y) / area.getHeight());
  if (_kind == RowKind::Pitch) {
    // 音程は 10 セント刻み（細かすぎると狙えない）
    const float cents = (float)range.min + ratio * (float)(range.max - range.min);
    return jlimit(range.min, range.max, roundToInt(cents / 10.0f) * 10);
  }
  return jlimit(range.min, range.max, range.min + roundToInt(ratio * (float)(range.max - range.min)));
}

int StepBars::valueOf(int step) const {
  const auto& row = _data.table.row(_kind);
  if (row.isEmpty()) {
    return StepTable::rangeOf(_kind).defaultValue;
  }
  return row.at(jlimit(0, row.lastIndex(), step));
}

void StepBars::paintWaveCell(Graphics& g, Rectangle<float> cell, int step, Colour colour) const {
  const auto& points = wavePoints(SimpleSteps::slotAt(_data, step));
  const auto box = cell.reduced(jmin(4.0f, cell.getWidth() * 0.15f), cell.getHeight() * 0.3f);
  Path path;
  for (int i = 0; i < (int)points.size(); ++i) {
    const float x = box.getX() + box.getWidth() * (float)i / (float)(points.size() - 1);
    const float y = box.getCentreY() - box.getHeight() * 0.5f * points[(size_t)i];
    if (i == 0) {
      path.startNewSubPath(x, y);
    } else {
      path.lineTo(x, y);
    }
  }
  g.setColour(colour);
  g.strokePath(path, PathStrokeType(2.0f, PathStrokeType::mitered, PathStrokeType::square));
}

void StepBars::paint(Graphics& g) {
  const auto area = barArea();
  const auto& row = _data.table.row(_kind);
  const bool empty = row.isEmpty();
  const int n = count();
  const auto accent = colourOf(*this, layerColourId(_layer));
  const auto grid = colourOf(*this, gridColourId);
  const auto range = StepTable::rangeOf(_kind);
  const float span = (float)std::max(1, range.max - range.min);
  const float cellWidth = area.getWidth() / (float)n;
  // E4: 上の破線（行のタブとの境）
  g.setColour(colourOf(*this, lightFaintColourId));
  for (float x = 0.0f; x < (float)getWidth(); x += 6.0f) {
    g.fillRect(x, 0.0f, 3.0f, 1.0f);
  }
  if (area.getHeight() < 1.0f || area.getWidth() < 1.0f) {
    return;  // 縮めすぎて棒の場所がない（区切りの計算が 0 割りになる）
  }
  const float valueHeight = area.getHeight() / span;
  const float unit = valueHeight * std::ceil(SEGMENT_MIN / valueHeight);
  const float zeroY = area.getBottom() - area.getHeight() * (0.0f - (float)range.min) / span;
  // ループの範囲は下に細い帯で
  if (!empty && row.hasLoop()) {
    g.setColour(accent.withAlpha(0.35f));
    g.fillRect(area.getX() + cellWidth * (float)row.loopStart, area.getBottom() + 2.0f,
               cellWidth * (float)(row.loopEnd - row.loopStart + 1), 3.0f);
  }

  const bool showValues = _kind != RowKind::Wave && cellWidth >= VALUE_MIN_CELL;
  g.setFont(smallFont(FONT_SMALL));
  for (int i = 0; i < n; ++i) {
    auto cell = Rectangle<float>(area.getX() + cellWidth * (float)i, area.getY(), cellWidth, area.getHeight())
                    .reduced(cellWidth > 8.0f ? GAP * 0.5f : 0.0f, 0.0f);
    const bool playing = i == _playStep;
    if (playing || _kind == RowKind::Wave) {
      g.setColour(grid.withAlpha(playing ? 0.9f : 0.35f));
      g.fillRect(cell);
    }
    // 下にステップの番号（4 つごとに明るく）
    if (cellWidth >= 9.0f) {
      g.setColour(i % 4 == 0 ? colourOf(*this, lightTextColourId) : colourOf(*this, lightColourId).withMultipliedAlpha(0.75f));
      g.setFont(dotFont(cellWidth >= 14.0f ? 10.0f : 8.0f));
      g.drawText(String(i + 1), cell.withY(area.getBottom() + 2.0f).withHeight(NUMBER_ROW - 2.0f).expanded(2.0f, 0.0f), Justification::centred, false);
    }
    // 空の行（まだ作っていない）は薄く。波形の線は細くて見えにくいので薄くしすぎない
    const float emptyAlpha = _kind == RowKind::Wave ? 0.6f : 0.35f;
    const auto colour = (empty ? accent.withAlpha(emptyAlpha) : accent).brighter(playing ? 0.5f : 0.0f);
    if (_kind == RowKind::Wave) {
      paintWaveCell(g, cell, empty ? 0 : i, colour);
      continue;
    }
    const int value = valueOf(i);
    const float y = area.getBottom() - area.getHeight() * (float)(value - range.min) / span;
    // 消えている区切りも薄く見せる（液晶の焼け）
    g.setColour(accent.withAlpha(SEGMENT_GHOST));
    if (centred(_kind)) {
      fillSegments(g, cell, zeroY, area.getY(), unit);
      fillSegments(g, cell, zeroY, area.getBottom(), unit);
    } else {
      fillSegments(g, cell, area.getBottom(), area.getY(), unit);
    }
    g.setColour(colour);
    if (centred(_kind)) {
      fillSegments(g, cell, zeroY, y, unit);
      if (value == 0) {
        // 0 も空のマスと見分けられるよう、軸の上に印を置く
        g.fillRect(cell.withTop(zeroY - 1.5f).withHeight(3.0f));
      }
    } else {
      fillSegments(g, cell, area.getBottom(), y, unit);
      // 0 でも見えるように底に印を残す
      g.setColour(colour.withMultipliedAlpha(0.5f));
      g.fillRect(cell.withTop(area.getBottom() - 2.0f));
    }
    if (showValues) {
      // E4: 値は上の行にそろえる。音程・アルペジオは 0 の線の、棒と反対側
      auto label = cell.withHeight(14.0f).expanded(2.0f, 0.0f);
      if (centred(_kind)) {
        label = label.withY(value > 0 ? zeroY + 2.0f : zeroY - 16.0f);
      } else {
        label = label.withY(area.getY() - VALUE_ROW);
      }
      g.setFont(dotFont(10.0f));
      g.setColour(colourOf(*this, lightColourId).withMultipliedAlpha(empty ? 0.5f : 1.0f));
      const auto text = _kind == RowKind::Pitch && value != 0 ? String(value) : (value > 0 && centred(_kind) ? "+" + String(value) : String(value));
      g.drawFittedText(text, label.toNearestInt(), Justification::centred, 1, 0.7f);
    }
  }
  // 音量の行のリリース点: 破線と、番号の段の札（離すとここから先へ進む）
  if (_kind == RowKind::Volume && !empty && row.releasePoint >= 0 && row.releasePoint < n) {
    const float x = std::round(area.getX() + cellWidth * (float)row.releasePoint);
    const auto light = colourOf(*this, lightTextColourId);
    g.setColour(light.withAlpha(0.85f));
    for (float y = area.getY(); y < area.getBottom(); y += 6.0f) {
      g.fillRect(x - 1.0f, y, 2.0f, std::min(3.0f, area.getBottom() - y));
    }
    const auto tag = Rectangle<float>(x - 1.0f, area.getBottom() + 1.0f, std::max(cellWidth, 12.0f), NUMBER_ROW - 1.0f);
    g.fillRect(tag);
    g.setColour(colourOf(*this, lcdColourId));
    g.setFont(dotFont(cellWidth >= 14.0f ? 10.0f : 8.0f));
    g.drawText(String(row.releasePoint + 1), tag, Justification::centred, false);
  }
  if (centred(_kind)) {
    // ゼロの線は目盛りより明るく、マスを塗った後に描く（格子に消されない）
    g.setColour(colourOf(*this, flowLineColourId).withAlpha(0.8f));
    g.drawHorizontalLine(roundToInt(zeroY), area.getX(), area.getRight());
  }
}

void StepBars::edit(Point<float> position, bool first) {
  if (!onEdit) {
    return;
  }
  const int step = stepAt(position.x);
  const int value = valueAt(position.y);
  if (first || _lastStep < 0) {
    onEdit(step, value, true);
  } else {
    // 速くなぞって飛んだステップも埋める
    const int from = _lastStep;
    const int dir = step >= from ? 1 : -1;
    for (int s = from + dir; dir > 0 ? s <= step : s >= step; s += dir) {
      const float t = step == from ? 1.0f : (float)(s - from) / (float)(step - from);
      onEdit(s, roundToInt((float)_lastValue + t * (float)(value - _lastValue)), false);
    }
    if (step == from) {
      onEdit(step, value, false);
    }
  }
  _lastStep = step;
  _lastValue = value;
}

void StepBars::mouseDown(const MouseEvent& e) {
  _lastStep = -1;
  _dragging = false;
  _releasing = false;
  const auto& row = _data.table.row(_kind);
  if (_kind == RowKind::Volume && onRelease && !row.isEmpty() && numberArea().contains(e.position)) {
    // 番号の段: そこをリリース点に。すでに印のある番号なら、動かさずに離したとき外す
    _releasing = true;
    _releaseStep = stepAt(e.position.x);
    _releaseMoved = _releaseStep != row.releasePoint;
    if (_releaseMoved) {
      onRelease(_releaseStep, true);
    }
    return;
  }
  if (_kind != RowKind::Wave) {
    edit(e.position, true);
  }
}

void StepBars::mouseDrag(const MouseEvent& e) {
  if (_releasing) {
    const int step = stepAt(e.position.x);
    if (step != _releaseStep) {
      onRelease(step, !_releaseMoved);
      _releaseMoved = true;
      _releaseStep = step;
    }
    return;
  }
  if (_kind == RowKind::Wave && !_dragging) {
    // 波形の行は少し動かしてから塗り始める（その場で離せば形を選ぶメニュー）
    if (e.getDistanceFromDragStart() < (int)DRAG_START) {
      return;
    }
    _dragging = true;
    edit(e.mouseDownPosition, true);
  }
  edit(e.position, false);
}

void StepBars::mouseUp(const MouseEvent& e) {
  if (_releasing) {
    if (!_releaseMoved && onRelease) {
      onRelease(-1, true);
    }
    _releasing = false;
    return;
  }
  if (_kind == RowKind::Wave && !_dragging && onStepClick && barArea().expanded(0.0f, 6.0f).contains(e.position)) {
    const int step = stepAt(e.position.x);
    onStepClick(step, cellBounds(step).toNearestInt());
  }
  _lastStep = -1;
  _dragging = false;
}

void StepBars::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
  if (_kind != RowKind::Wave || !onStepWheel) {
    Component::mouseWheelMove(e, wheel);
    return;
  }
  _wheel += wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
  if (std::abs(_wheel) < WHEEL_STEP) {
    return;
  }
  // 上へ回すと次の形
  onStepWheel(stepAt(e.position.x), _wheel > 0.0f ? 1 : -1);
  _wheel = 0.0f;
}

void StepBars::visibilityChanged() {
  if (isVisible()) {
    startTimerHz(PLAY_HZ);
  } else {
    stopTimer();
    _playStep = -1;
  }
}

void StepBars::timerCallback() {
  const int step = _monitor.step(_layer, (int)_kind);
  if (step != _playStep) {
    _playStep = step;
    repaint();
  }
}

}  // namespace sana_gui
