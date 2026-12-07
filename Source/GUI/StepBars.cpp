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

Rectangle<float> StepBars::barArea() const { return getLocalBounds().toFloat().reduced(4.0f, 6.0f); }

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
  g.strokePath(path, PathStrokeType(1.5f));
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

  g.setColour(colourOf(*this, panelOutlineColourId));
  g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 4.0f, 1.0f);
  const float zeroY = area.getBottom() - area.getHeight() * (0.0f - (float)range.min) / span;
  if (centred(_kind)) {
    g.setColour(grid);
    g.drawHorizontalLine(roundToInt(zeroY), area.getX(), area.getRight());
  }
  // ループの範囲は下に細い帯で
  if (!empty && row.hasLoop()) {
    g.setColour(accent.withAlpha(0.35f));
    g.fillRect(area.getX() + cellWidth * (float)row.loopStart, area.getBottom() + 2.0f,
               cellWidth * (float)(row.loopEnd - row.loopStart + 1), 3.0f);
  }

  for (int i = 0; i < n; ++i) {
    auto cell = Rectangle<float>(area.getX() + cellWidth * (float)i, area.getY(), cellWidth, area.getHeight())
                    .reduced(cellWidth > 8.0f ? GAP * 0.5f : 0.0f, 0.0f);
    const bool playing = i == _playStep;
    g.setColour(grid.withAlpha(playing ? 0.9f : 0.35f));
    g.fillRect(cell);
    const auto colour = (empty ? accent.withAlpha(0.35f) : accent).brighter(playing ? 0.5f : 0.0f);
    if (_kind == RowKind::Wave) {
      paintWaveCell(g, cell, empty ? 0 : i, colour);
      continue;
    }
    const float y = area.getBottom() - area.getHeight() * (float)(valueOf(i) - range.min) / span;
    g.setColour(colour);
    if (centred(_kind)) {
      g.fillRect(Rectangle<float>::leftTopRightBottom(cell.getX(), std::min(y, zeroY), cell.getRight(), std::max(y, zeroY) + 1.0f));
    } else {
      g.fillRect(Rectangle<float>::leftTopRightBottom(cell.getX(), y, cell.getRight(), area.getBottom()));
    }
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
  edit(e.position, true);
}

void StepBars::mouseDrag(const MouseEvent& e) { edit(e.position, false); }

void StepBars::mouseUp(const MouseEvent&) { _lastStep = -1; }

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
