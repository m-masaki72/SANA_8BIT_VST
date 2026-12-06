#include "LineEditor.h"

#include <algorithm>
#include <iterator>

#include "../DSP/StepEdit.h"
#include "SequenceList.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr float KEY_RADIUS = 4.5f;
constexpr float HIT_RADIUS = 8.0f;
constexpr float MARKER_HIT = 6.0f;
constexpr int BUTTON_WIDTH = 48;

String formatMs(float ms) {
  return ms >= 1000.0f ? String(ms / 1000.0f, 2) + " s" : String(roundToInt(ms)) + " ms";
}
}  // namespace

LineEditor::LineEditor() {
  _steps.setTooltip("Make every step a point");
  _steps.onClick = [this] { setAllSteps(); };
  _menu.setTooltip("Length, step speed, smoothing, templates, copy and paste");
  _menu.onClick = [this] {
    if (onMenu) {
      onMenu(_menu);
    }
  };
  _table.setTooltip("Edit every row as a table of steps");
  _table.onClick = [this] {
    if (onShowTable) {
      onShowTable();
    }
  };
  for (auto* b : {&_steps, &_menu, &_table}) {
    addAndMakeVisible(*b);
  }
}

void LineEditor::setRow(int layer, RowKind kind, const Row& row) {
  const bool sameRow = layer == _layer && kind == _kind;
  if (!sameRow && !_keys.empty()) {
    _remembered[{_layer, (int)_kind}] = _keys;
  }
  _layer = layer;
  _kind = kind;
  _row = row;
  const int length = (int)row.steps.size();
  // 今の点（別の行なら前に覚えた点）でこの行になるなら、それを使う
  auto candidate = sameRow ? _keys : std::vector<Key>{};
  if (!sameRow) {
    const auto found = _remembered.find({layer, (int)kind});
    if (found != _remembered.end()) {
      candidate = found->second;
    }
  }
  if (!candidate.empty() && StepCurve::render(candidate, length, kind) == row.steps &&
      candidate.back().step == length - 1) {
    _keys = candidate;
  } else {
    _keys = StepCurve::fromSteps(row.steps, kind);
  }
  repaint();
}

//==============================================================================
void LineEditor::commitRow(bool newGesture) {
  _row.sanitize(_kind);
  if (onChange) {
    onChange(_row, newGesture);
  }
  repaint();
}

void LineEditor::commitKeys(bool newGesture) {
  const int length = _keys.empty() ? 0 : _keys.back().step + 1;
  _row.steps = StepCurve::render(_keys, length, _kind);
  commitRow(newGesture);
}

void LineEditor::moveKey(int index, int step, int value, bool newGesture) {
  if (index < 0 || index >= (int)_keys.size()) {
    return;
  }
  const auto range = StepTable::rangeOf(_kind);
  auto& key = _keys[(size_t)index];
  key.value = jlimit(range.min, range.max, value);
  // 最初と最後の点は行の端に留める。間の点は隣の点を越えない
  if (index > 0 && index < (int)_keys.size() - 1) {
    key.step = jlimit(_keys[(size_t)index - 1].step + 1, _keys[(size_t)index + 1].step - 1, step);
  }
  commitKeys(newGesture);
}

void LineEditor::addKey(int step, int value) {
  const auto range = StepTable::rangeOf(_kind);
  value = jlimit(range.min, range.max, value);
  const auto segment = StepCurve::holdsOnly(_kind) ? Segment::Step : Segment::Linear;
  if (_keys.empty()) {
    // 空の行: 16 ステップの平らな線から始める
    _keys = {{0, value, segment}, {NEW_ROW_LENGTH - 1, value, segment}};
    commitKeys(true);
    return;
  }
  const int last = _keys.back().step;
  step = jlimit(0, StepTable::STEP_MAX - 1, step);
  if (step > last) {
    _keys.push_back({step, value, segment});  // 後ろに足すと行が伸びる
  } else {
    for (const auto& key : _keys) {
      if (key.step == step) {
        return;
      }
    }
    auto at = std::find_if(_keys.begin(), _keys.end(), [step](const Key& k) { return k.step > step; });
    const auto before = at == _keys.begin() ? segment : std::prev(at)->segment;
    _keys.insert(at, {step, value, before});
  }
  commitKeys(true);
}

void LineEditor::removeKey(int index) {
  // 最初と最後の点は消さない（行の長さが変わってしまう）
  if (index <= 0 || index >= (int)_keys.size() - 1) {
    return;
  }
  _keys.erase(_keys.begin() + index);
  commitKeys(true);
}

void LineEditor::setSegment(int index, Segment segment) {
  if (index < 0 || index >= (int)_keys.size() - 1 || StepCurve::holdsOnly(_kind)) {
    return;
  }
  _keys[(size_t)index].segment = segment;
  commitKeys(true);
}

void LineEditor::setAllSteps() {
  _keys = StepCurve::everyStep(_row.steps, _kind);
  repaint();  // 行は変わらない（点が増えるだけ）
}

void LineEditor::setLoop(int start, int end) {
  if (_row.isEmpty()) {
    return;
  }
  StepEdit::setLoop(_row, _kind, start, end);
  commitRow(true);
}

void LineEditor::setRelease(int index) {
  if (_row.isEmpty()) {
    return;
  }
  StepEdit::setRelease(_row, _kind, index);
  commitRow(true);
}

void LineEditor::clearLoop() {
  StepEdit::clearLoop(_row);
  commitRow(true);
}

void LineEditor::clearRelease() {
  StepEdit::clearRelease(_row);
  commitRow(true);
}

//==============================================================================
Rectangle<float> LineEditor::plotBounds() const { return _plot.toFloat().reduced(KEY_RADIUS + 1.0f); }

float LineEditor::stepX(float step) const {
  const auto plot = plotBounds();
  const int length = std::max(1, (int)_row.steps.size());
  return plot.getX() + plot.getWidth() * (step + 0.5f) / (float)length;
}

float LineEditor::valueY(float value) const {
  const auto plot = plotBounds();
  const auto range = StepTable::rangeOf(_kind);
  const float t = (value - (float)range.min) / (float)std::max(1, range.max - range.min);
  return plot.getBottom() - plot.getHeight() * jlimit(0.0f, 1.0f, t);
}

int LineEditor::stepAt(float x) const {
  const auto plot = plotBounds();
  const int length = _row.isEmpty() ? NEW_ROW_LENGTH : (int)_row.steps.size();
  return jlimit(0, StepTable::STEP_MAX - 1, (int)std::floor((x - plot.getX()) / plot.getWidth() * (float)length));
}

int LineEditor::valueAt(float y) const {
  const auto plot = plotBounds();
  const auto range = StepTable::rangeOf(_kind);
  const float t = (plot.getBottom() - y) / std::max(1.0f, plot.getHeight());
  return jlimit(range.min, range.max, range.min + roundToInt(t * (float)(range.max - range.min)));
}

Point<float> LineEditor::keyPosition(int index) const {
  const auto& key = _keys[(size_t)index];
  return {stepX((float)key.step), valueY((float)key.value)};
}

int LineEditor::keyAt(Point<float> position) const {
  int best = -1;
  float bestDistance = HIT_RADIUS;
  for (int i = 0; i < (int)_keys.size(); ++i) {
    const float d = keyPosition(i).getDistanceFrom(position);
    if (d <= bestDistance) {
      best = i;
      bestDistance = d;
    }
  }
  return best;
}

LineEditor::Marker LineEditor::markerAt(float x) const {
  const auto plot = plotBounds();
  const float stepWidth = plot.getWidth() / (float)std::max<size_t>(1, _row.steps.size());
  auto near = [&](int step, bool atEnd) {
    return step >= 0 && std::abs(x - (plot.getX() + stepWidth * (float)(step + (atEnd ? 1 : 0)))) <= MARKER_HIT;
  };
  if (near(_row.releasePoint, false)) {
    return Marker::Release;
  }
  if (_row.hasLoop() && near(_row.loopStart, false)) {
    return Marker::LoopStart;
  }
  if (_row.hasLoop() && near(_row.loopEnd, true)) {
    return Marker::LoopEnd;
  }
  return Marker::None;
}

String LineEditor::summary() const {
  if (_row.isEmpty()) {
    return "Empty - double-click to start a line";
  }
  const int length = (int)_row.steps.size();
  const float stepMs = _row.length.tempoSync ? -1.0f : _row.length.ms;
  auto duration = [&](int steps) {
    return stepMs < 0.0f ? String(steps) + " x 1/" + String(_row.length.division) : formatMs(stepMs * (float)steps);
  };
  if (_kind == RowKind::Volume) {
    const auto peak = std::max_element(_row.steps.begin(), _row.steps.end());
    const int attack = (int)std::distance(_row.steps.begin(), peak);
    const int hold = _row.releasePoint >= 0 ? _row.releasePoint
                     : _row.hasLoop()        ? _row.loopStart
                                             : length - 1;
    const int sustain = roundToInt(100.0f * (float)_row.at(hold) / 15.0f);
    String text = "Attack " + duration(attack) + "  /  Sustain " + String(sustain) + " %";
    if (_row.hasLoop()) {
      text << " (Loop)";
    }
    if (_row.releasePoint >= 0) {
      text << "  /  Release " << duration(length - 1 - _row.releasePoint);
    }
    return text;
  }
  String text = String(length) + " steps  /  " + duration(1) + " each";
  if (_row.hasLoop()) {
    text << "  /  Loop " << (_row.loopStart + 1) << "-" << (_row.loopEnd + 1);
  }
  if (_row.releasePoint >= 0) {
    text << "  /  Release from " << (_row.releasePoint + 1);
  }
  return text;
}

//==============================================================================
void LineEditor::paint(Graphics& g) {
  const auto outline = colourOf(*this, panelOutlineColourId);
  const auto text = findColour(Label::textColourId);
  const auto line = colourOf(*this, layerColourId(_layer));
  const auto accent = colourOf(*this, accentColourId);
  g.setColour(outline);
  g.drawRect(getLocalBounds(), 1);

  g.setColour(line);
  g.setFont(Font(FontOptions(14.0f, Font::bold)));
  g.drawText("L" + String(_layer + 1) + "  " + SequenceList::rowName(_kind), _header.reduced(6, 0),
             Justification::centredLeft, false);

  const auto plot = plotBounds();
  g.setColour(outline.withAlpha(0.5f));
  g.drawRect(_plot.toFloat(), 1.0f);
  if (_row.isEmpty()) {
    g.setColour(text.withMultipliedAlpha(0.6f));
    g.setFont(Font(FontOptions(12.0f)));
    g.drawText(summary(), _plot, Justification::centred, false);
    return;
  }

  const int length = (int)_row.steps.size();
  const float stepWidth = plot.getWidth() / (float)length;
  auto stepLeft = [&](int s) { return plot.getX() + stepWidth * (float)s; };

  // 上の帯: Attack / Sustain (Loop) / Release
  {
    const auto band = _band.toFloat();
    const int attackEnd = _row.hasLoop() ? _row.loopStart : (_row.releasePoint >= 0 ? _row.releasePoint : length);
    auto region = [&](int from, int to, const String& name, float alpha) {
      if (to <= from) {
        return;
      }
      const Rectangle<float> r(stepLeft(from), band.getY(), stepLeft(to) - stepLeft(from), band.getHeight());
      g.setColour(line.withAlpha(alpha));
      g.fillRect(r.reduced(0.5f, 1.0f));
      g.setColour(text.withMultipliedAlpha(0.8f));
      g.setFont(Font(FontOptions(10.0f)));
      g.drawFittedText(name, r.toNearestInt(), Justification::centred, 1, 0.7f);
    };
    region(0, attackEnd, "Attack", 0.12f);
    if (_row.hasLoop()) {
      region(_row.loopStart, _row.loopEnd + 1, "Sustain (Loop)", 0.3f);
    }
    if (_row.releasePoint >= 0) {
      region(_row.releasePoint, length, "Release", 0.2f);
    }
  }

  // 後ろの薄い階段（実際に鳴る値）とループの範囲
  if (_row.hasLoop()) {
    g.setColour(line.withAlpha(0.08f));
    g.fillRect(Rectangle<float>(stepLeft(_row.loopStart), plot.getY(),
                                stepWidth * (float)(_row.loopEnd - _row.loopStart + 1), plot.getHeight()));
  }
  g.setColour(line.withAlpha(0.18f));
  for (int s = 0; s < length; ++s) {
    const float y = valueY((float)_row.at(s));
    g.fillRect(Rectangle<float>(stepLeft(s) + 1.0f, y, std::max(1.0f, stepWidth - 2.0f), plot.getBottom() - y));
  }
  if (_row.releasePoint >= 0) {
    g.setColour(accent.withAlpha(0.6f));
    g.drawVerticalLine(roundToInt(stepLeft(_row.releasePoint)), (float)_band.getY(), plot.getBottom());
  }

  // 線（点の間を埋めた結果）と点
  Path path;
  path.startNewSubPath(stepX(0.0f), valueY((float)_row.at(0)));
  for (int s = 1; s < length; ++s) {
    if (StepCurve::holdsOnly(_kind)) {
      path.lineTo(stepX((float)s), valueY((float)_row.at(s - 1)));
    }
    path.lineTo(stepX((float)s), valueY((float)_row.at(s)));
  }
  g.setColour(line);
  g.strokePath(path, PathStrokeType(2.0f));
  for (int i = 0; i < (int)_keys.size(); ++i) {
    const auto p = keyPosition(i);
    g.setColour(i == _dragKey ? text : accent);
    g.fillEllipse(Rectangle<float>(KEY_RADIUS * 2.0f, KEY_RADIUS * 2.0f).withCentre(p));
  }

  g.setColour(text.withMultipliedAlpha(0.75f));
  g.setFont(Font(FontOptions(12.0f)));
  g.drawText(summary(), _summary.reduced(6, 0), Justification::centredLeft, true);
}

void LineEditor::resized() {
  auto area = getLocalBounds().reduced(1);
  _header = area.removeFromTop(HEADER_HEIGHT);
  auto buttons = _header;
  _table.setBounds(buttons.removeFromRight(BUTTON_WIDTH).reduced(2));
  _menu.setBounds(buttons.removeFromRight(BUTTON_WIDTH).reduced(2));
  _steps.setBounds(buttons.removeFromRight(BUTTON_WIDTH).reduced(2));
  _summary = area.removeFromBottom(SUMMARY_HEIGHT);
  _band = area.removeFromTop(BAND_HEIGHT);
  _plot = area.reduced(2, 2);
}

//==============================================================================
void LineEditor::mouseDown(const MouseEvent& e) {
  _dragKey = -1;
  _dragMarker = Marker::None;
  _dragStarted = false;
  const auto pos = e.position;
  if (_band.toFloat().contains(pos)) {
    if (e.mods.isPopupMenu()) {
      showBandMenu(stepAt(pos.x));
    } else {
      _dragMarker = markerAt(pos.x);
    }
    return;
  }
  const int key = keyAt(pos);
  if (e.mods.isPopupMenu()) {
    if (key >= 0) {
      showKeyMenu(key);
    } else if (!_keys.empty()) {
      // 線の上: その区間の始まりの点の埋め方
      const int step = stepAt(pos.x);
      int index = 0;
      while (index + 1 < (int)_keys.size() - 1 && _keys[(size_t)index + 1].step <= step) {
        ++index;
      }
      showKeyMenu(index);
    }
    return;
  }
  _dragKey = key;
  repaint();
}

void LineEditor::mouseDrag(const MouseEvent& e) {
  const auto pos = e.position;
  if (_dragKey >= 0) {
    moveKey(_dragKey, stepAt(pos.x), valueAt(pos.y), !_dragStarted);
    _dragStarted = true;
    return;
  }
  if (_dragMarker == Marker::None || _row.isEmpty()) {
    return;
  }
  const auto plot = plotBounds();
  const int length = (int)_row.steps.size();
  const int boundary = jlimit(0, length, roundToInt((pos.x - plot.getX()) / plot.getWidth() * (float)length));
  auto row = _row;
  switch (_dragMarker) {
    case Marker::LoopStart: StepEdit::setLoop(row, _kind, std::min(boundary, row.loopEnd), row.loopEnd); break;
    case Marker::LoopEnd: StepEdit::setLoop(row, _kind, row.loopStart, std::max(row.loopStart, boundary - 1)); break;
    case Marker::Release: StepEdit::setRelease(row, _kind, std::min(boundary, length - 1)); break;
    case Marker::None: break;
  }
  if (row.loopStart != _row.loopStart || row.loopEnd != _row.loopEnd || row.releasePoint != _row.releasePoint) {
    _row = row;
    commitRow(!_dragStarted);
    _dragStarted = true;
  }
}

void LineEditor::mouseUp(const MouseEvent&) {
  _dragKey = -1;
  _dragMarker = Marker::None;
  _dragStarted = false;
  repaint();
}

void LineEditor::mouseDoubleClick(const MouseEvent& e) {
  const auto pos = e.position;
  if (!_plot.toFloat().contains(pos)) {
    return;
  }
  const int key = keyAt(pos);
  if (key >= 0) {
    removeKey(key);
  } else {
    addKey(stepAt(pos.x), valueAt(pos.y));
  }
}

void LineEditor::showKeyMenu(int index) {
  PopupMenu menu;
  auto safe = Component::SafePointer<LineEditor>(this);
  if (!StepCurve::holdsOnly(_kind) && index < (int)_keys.size() - 1) {
    for (const auto segment : {Segment::Linear, Segment::Curve, Segment::Step}) {
      menu.addItem(String("To next: ") + StepCurve::segmentName(segment), true,
                   _keys[(size_t)index].segment == segment, [safe, index, segment] {
                     if (safe != nullptr) {
                       safe->setSegment(index, segment);
                     }
                   });
    }
    menu.addSeparator();
  }
  menu.addItem("Delete point", index > 0 && index < (int)_keys.size() - 1, false, [safe, index] {
    if (safe != nullptr) {
      safe->removeKey(index);
    }
  });
  menu.showMenuAsync(PopupMenu::Options().withMousePosition());
}

void LineEditor::showBandMenu(int step) {
  if (_row.isEmpty()) {
    return;
  }
  step = jlimit(0, (int)_row.steps.size() - 1, step);
  auto safe = Component::SafePointer<LineEditor>(this);
  const int last = (int)_row.steps.size() - 1;
  const int loopEnd = _row.hasLoop() ? std::max(_row.loopEnd, step) : last;
  const int loopStart = _row.hasLoop() ? std::min(_row.loopStart, step) : step;
  PopupMenu menu;
  menu.addItem("Loop from here", [safe, step, loopEnd] {
    if (safe != nullptr) {
      safe->setLoop(step, loopEnd);
    }
  });
  menu.addItem("Loop to here", [safe, step, loopStart] {
    if (safe != nullptr) {
      safe->setLoop(std::min(loopStart, step), step);
    }
  });
  menu.addItem("Release from here", [safe, step] {
    if (safe != nullptr) {
      safe->setRelease(step);
    }
  });
  menu.addSeparator();
  menu.addItem("Clear loop", _row.hasLoop(), false, [safe] {
    if (safe != nullptr) {
      safe->clearLoop();
    }
  });
  menu.addItem("Clear release", _row.releasePoint >= 0, false, [safe] {
    if (safe != nullptr) {
      safe->clearRelease();
    }
  });
  menu.showMenuAsync(PopupMenu::Options().withMousePosition());
}

}  // namespace sana_gui
