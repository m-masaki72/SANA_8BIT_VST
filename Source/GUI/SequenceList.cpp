#include "SequenceList.h"

#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int CAPTION_HEIGHT = 16;
constexpr int HEADER_HEIGHT = 15;
constexpr int NAME_WIDTH = 44;
constexpr int POLL_HZ = 30;
constexpr float LINE_INSET = 3.0f;
}  // namespace

String SequenceList::rowName(RowKind kind) {
  switch (kind) {
    case RowKind::Volume: return "Volume";
    case RowKind::Arpeggio: return "Arp";
    case RowKind::Pitch: return "Pitch";
    case RowKind::Wave: return "Wave";
    case RowKind::Cutoff: return "Cutoff";
  }
  return {};
}

SequenceList::SequenceList(PlayMonitor& monitor) : _monitor(monitor) {
  for (auto& layer : _steps) {
    layer.fill(-1);
  }
}

SequenceList::~SequenceList() { stopTimer(); }

void SequenceList::setTable(int layer, const StepTable::Table& table) {
  if (layer < 0 || layer >= Patch::LAYER_COUNT) {
    return;
  }
  _tables[(size_t)layer] = table;
  repaint();
}

void SequenceList::setSelected(int layer, RowKind kind) {
  _layer = jlimit(0, Patch::LAYER_COUNT - 1, layer);
  _row = kind;
  repaint();
}

Rectangle<int> SequenceList::rowBounds(int layer, RowKind kind) const {
  if (layer < 0 || layer >= Patch::LAYER_COUNT) {
    return {};
  }
  return _rows[(size_t)layer][(size_t)kind];
}

Rectangle<float> SequenceList::lineBounds(int layer, RowKind kind) const {
  return rowBounds(layer, kind).withTrimmedLeft(NAME_WIDTH).toFloat().reduced(LINE_INSET, LINE_INSET);
}

std::vector<Point<float>> SequenceList::linePoints(int layer, RowKind kind) const {
  std::vector<Point<float>> points;
  if (layer < 0 || layer >= Patch::LAYER_COUNT) {
    return points;
  }
  const auto& row = _tables[(size_t)layer].row(kind);
  if (row.isEmpty()) {
    return points;
  }
  const auto area = lineBounds(layer, kind);
  const auto range = StepTable::rangeOf(kind);
  const auto span = (float)std::max(1, range.max - range.min);
  const auto count = (float)row.steps.size();
  points.reserve(row.steps.size());
  for (size_t i = 0; i < row.steps.size(); ++i) {
    const float x = area.getX() + area.getWidth() * ((float)i + 0.5f) / count;
    const float t = jlimit(0.0f, 1.0f, (float)(row.steps[i] - range.min) / span);
    points.push_back({x, area.getBottom() - area.getHeight() * t});
  }
  return points;
}

float SequenceList::playheadX(int layer, RowKind kind) const {
  if (layer < 0 || layer >= Patch::LAYER_COUNT) {
    return -1.0f;
  }
  const int step = _steps[(size_t)layer][(size_t)kind];
  const auto& row = _tables[(size_t)layer].row(kind);
  if (step < 0 || row.isEmpty()) {
    return -1.0f;
  }
  const auto area = lineBounds(layer, kind);
  const int index = std::min(step, row.lastIndex());
  return area.getX() + area.getWidth() * ((float)index + 0.5f) / (float)row.steps.size();
}

void SequenceList::poll() {
  bool changed = false;
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    for (int r = 0; r < StepTable::ROW_COUNT; ++r) {
      const int step = _monitor.step(layer, r);
      auto& current = _steps[(size_t)layer][(size_t)r];
      if (current != step) {
        current = step;
        changed = true;
      }
    }
  }
  if (changed) {
    repaint();
  }
}

void SequenceList::visibilityChanged() {
  if (isShowing()) {
    startTimerHz(POLL_HZ);
  } else {
    stopTimer();
  }
}

void SequenceList::paint(Graphics& g) {
  const auto outline = colourOf(*this, panelOutlineColourId);
  const auto text = findColour(Label::textColourId);
  const auto accent = colourOf(*this, accentColourId);
  g.setColour(outline);
  g.drawRect(getLocalBounds(), 1);

  g.setColour(text.withMultipliedAlpha(0.6f));
  g.setFont(Font(FontOptions(11.0f, Font::bold)));
  g.drawText("SEQUENCE", getLocalBounds().removeFromTop(CAPTION_HEIGHT).reduced(6, 0), Justification::centredLeft,
             false);

  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    const auto line = colourOf(*this, layerColourId(layer));
    g.setColour(layer == _layer ? line : line.withMultipliedAlpha(0.6f));
    g.setFont(Font(FontOptions(12.0f, Font::bold)));
    g.drawText("L" + String(layer + 1), _headers[(size_t)layer].reduced(6, 0), Justification::centredLeft, false);

    for (const auto kind : ORDER) {
      const auto bounds = rowBounds(layer, kind);
      const bool selected = layer == _layer && kind == _row;
      if (selected) {
        g.setColour(accent.withAlpha(0.15f));
        g.fillRect(bounds);
      }
      g.setColour(selected ? text : text.withMultipliedAlpha(0.7f));
      g.setFont(Font(FontOptions(11.0f)));
      g.drawText(rowName(kind), bounds.withWidth(NAME_WIDTH).reduced(6, 0), Justification::centredLeft, false);

      const auto area = lineBounds(layer, kind);
      const auto points = linePoints(layer, kind);
      if (points.empty()) {
        // 空の行: 真ん中に点線
        Path flat;
        flat.startNewSubPath(area.getX(), area.getCentreY());
        flat.lineTo(area.getRight(), area.getCentreY());
        Path dashed;
        const float dashes[] = {2.0f, 3.0f};
        PathStrokeType(1.0f).createDashedStroke(dashed, flat, dashes, 2);
        g.setColour(outline);
        g.fillPath(dashed);
        continue;
      }
      // 1 ステップ = 1 段の階段（直線補間の行は点を結ぶ）
      const auto& row = _tables[(size_t)layer].row(kind);
      const float stepWidth = area.getWidth() / (float)points.size();
      Path path;
      if (row.interpolation == StepTable::Interpolation::Linear || points.size() == 1) {
        path.startNewSubPath(area.getX(), points.front().y);
        for (const auto& p : points) {
          path.lineTo(p);
        }
        path.lineTo(area.getRight(), points.back().y);
      } else {
        path.startNewSubPath(area.getX(), points.front().y);
        for (size_t i = 0; i < points.size(); ++i) {
          const float left = area.getX() + stepWidth * (float)i;
          path.lineTo(left, points[i].y);
          path.lineTo(left + stepWidth, points[i].y);
        }
      }
      if (row.hasLoop()) {
        g.setColour(line.withAlpha(0.12f));
        g.fillRect(Rectangle<float>(area.getX() + stepWidth * (float)row.loopStart, area.getY(),
                                    stepWidth * (float)(row.loopEnd - row.loopStart + 1), area.getHeight()));
      }
      g.setColour(line);
      g.strokePath(path, PathStrokeType(1.5f));

      const float x = playheadX(layer, kind);
      if (x >= 0.0f) {
        g.setColour(accent);
        g.drawLine(x, area.getY() - 1.0f, x, area.getBottom() + 1.0f, 1.5f);
      }
    }
  }
}

void SequenceList::resized() {
  auto area = getLocalBounds().reduced(1);
  area.removeFromTop(CAPTION_HEIGHT);
  const int groupHeight = area.getHeight() / Patch::LAYER_COUNT;
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    auto group = area.removeFromTop(groupHeight);
    _headers[(size_t)layer] = group.removeFromTop(HEADER_HEIGHT);
    const int rowHeight = group.getHeight() / StepTable::ROW_COUNT;
    for (const auto kind : ORDER) {
      _rows[(size_t)layer][(size_t)kind] = group.removeFromTop(rowHeight);
    }
  }
}

void SequenceList::mouseDown(const MouseEvent& e) {
  const auto pos = e.getPosition();
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    for (const auto kind : ORDER) {
      if (rowBounds(layer, kind).contains(pos)) {
        setSelected(layer, kind);
        if (onSelect) {
          onSelect(layer, kind);
        }
        return;
      }
    }
  }
}

}  // namespace sana_gui
