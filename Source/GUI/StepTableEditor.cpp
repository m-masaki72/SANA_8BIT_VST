#include "StepTableEditor.h"

#include "Theme.h"

namespace sana_gui {

using StepTable::Row;
using StepTable::RowKind;

namespace {
bool isBipolar(RowKind kind) { return kind == RowKind::Arpeggio || kind == RowKind::Pitch; }

constexpr float FRAME_MS = 1000.0f / 60.0f;

// テンプレートを選ぶ小さなダイアログ（形・長さ・強さだけを聞く）
class ShapeDialog : public Component {
 public:
  ShapeDialog(RowKind kind, std::function<void(StepEdit::Shape, int, float)> onInsert)
      : _shapes(StepEdit::shapesFor(kind)), _onInsert(std::move(onInsert)) {
    for (size_t i = 0; i < _shapes.size(); ++i) {
      _shape.addItem(StepEdit::shapeLabel(_shapes[i]), (int)i + 1);
    }
    _shape.setSelectedItemIndex(0, dontSendNotification);
    _length.setRange(1.0, 64.0, 1.0);
    _length.setValue(StepEdit::DEFAULT_LENGTH, dontSendNotification);
    _strength.setRange(0.0, 100.0, 1.0);
    _strength.setValue(100.0, dontSendNotification);
    _strength.setTextValueSuffix(" %");
    for (auto* s : {&_length, &_strength}) {
      s->setSliderStyle(Slider::LinearHorizontal);
      s->setTextBoxStyle(Slider::TextBoxRight, false, 56, 20);
    }
    _lengthLabel.attachToComponent(&_length, true);
    _strengthLabel.attachToComponent(&_strength, true);
    _insert.onClick = [this] {
      const int index = _shape.getSelectedItemIndex();
      if (index >= 0 && index < (int)_shapes.size() && _onInsert) {
        _onInsert(_shapes[(size_t)index], (int)_length.getValue(), (float)_strength.getValue() / 100.0f);
      }
      if (auto* box = findParentComponentOfClass<CallOutBox>()) {
        box->dismiss();
      }
    };
    for (auto* c : std::initializer_list<Component*>{&_shape, &_length, &_strength, &_insert}) {
      addAndMakeVisible(c);
    }
    setSize(280, 124);
  }

  void resized() override {
    auto area = getLocalBounds().reduced(4);
    _shape.setBounds(area.removeFromTop(24));
    area.removeFromTop(6);
    _length.setBounds(area.removeFromTop(24).withTrimmedLeft(64));
    area.removeFromTop(4);
    _strength.setBounds(area.removeFromTop(24).withTrimmedLeft(64));
    area.removeFromTop(6);
    _insert.setBounds(area.removeFromTop(26).withSizeKeepingCentre(100, 26));
  }

 private:
  std::vector<StepEdit::Shape> _shapes;
  std::function<void(StepEdit::Shape, int, float)> _onInsert;
  ComboBox _shape;
  Slider _length, _strength;
  Label _lengthLabel{{}, "Length"}, _strengthLabel{{}, "Strength"};
  TextButton _insert{"Insert"};
};
}  // namespace

// ---------------------------------------------------------------------------
// StepRowEditor

StepRowEditor::StepRowEditor(RowKind kind, StepToolState& tools) : _kind(kind), _tools(tools) {
  setWantsKeyboardFocus(true);
}

void StepRowEditor::setRow(const Row& row) {
  if (_stroking || _dragging != Marker::None) {
    return;
  }
  _row = row;
  if (_selection.second >= columns()) {
    _selection = {-1, -1};
  }
  repaint();
}

int StepRowEditor::columns() const { return _row.isEmpty() ? StepEdit::DEFAULT_LENGTH : (int)_row.steps.size(); }

Rectangle<float> StepRowEditor::plotArea() const {
  return getLocalBounds().toFloat().withTrimmedTop((float)MARKER_HEIGHT);
}

int StepRowEditor::stepAt(float x) const {
  const auto area = plotArea();
  if (area.getWidth() <= 0.0f) {
    return 0;
  }
  const int n = columns();
  return jlimit(0, n - 1, (int)std::floor((x - area.getX()) / area.getWidth() * (float)n));
}

int StepRowEditor::valueAt(float y) const {
  const auto area = plotArea();
  const auto range = StepTable::rangeOf(_kind);
  if (area.getHeight() <= 0.0f) {
    return range.defaultValue;
  }
  const float t = (area.getBottom() - y) / area.getHeight();
  if (_kind == RowKind::Wave) {
    // 枠は 4 段の帯（描画と同じ区切り）
    return jlimit(range.min, range.max, (int)std::floor(t * 4.0f));
  }
  return jlimit(range.min, range.max, roundToInt((float)range.min + t * (float)(range.max - range.min)));
}

float StepRowEditor::yOf(float value) const {
  const auto area = plotArea();
  const auto range = StepTable::rangeOf(_kind);
  const float t = (value - (float)range.min) / (float)(range.max - range.min);
  return area.getBottom() - t * area.getHeight();
}

void StepRowEditor::emit(bool newGesture) {
  repaint();
  if (onChange) {
    onChange(_row, newGesture);
  }
}

void StepRowEditor::beginStroke(Point<float> pos) {
  const int i = stepAt(pos.x);
  const int v = valueAt(pos.y);
  _stroking = true;
  if (_tools.tool == StepTool::Select) {
    _selection = {i, i};
    repaint();
    return;
  }
  if (_row.isEmpty()) {
    StepEdit::setLength(_row, _kind, columns());
  }
  _strokeOrigin = _row;
  StepEdit::setStep(_row, _kind, i, v);
  _startStep = _lastStep = i;
  _startValue = _lastValue = v;
  emit(true);
}

void StepRowEditor::continueStroke(Point<float> pos) {
  if (!_stroking) {
    return;
  }
  const int i = stepAt(pos.x);
  const int v = valueAt(pos.y);
  switch (_tools.tool) {
    case StepTool::Select:
      _selection.second = i;
      repaint();
      return;
    case StepTool::Pen:
      // ドラッグが速くても、前の点から直線で埋めて隙間を作らない
      StepEdit::drawLine(_row, _kind, _lastStep, _lastValue, i, v);
      _lastStep = i;
      _lastValue = v;
      break;
    case StepTool::Line:
      _row = _strokeOrigin;
      StepEdit::drawLine(_row, _kind, _startStep, _startValue, i, v);
      break;
  }
  emit(false);
}

void StepRowEditor::endStroke() {
  _stroking = false;
  if (_selection.first > _selection.second) {
    std::swap(_selection.first, _selection.second);
  }
}

StepRowEditor::Marker StepRowEditor::markerAt(Point<float> pos) const {
  if (pos.y >= (float)MARKER_HEIGHT || _row.isEmpty()) {
    return Marker::None;
  }
  const int step = stepAt(pos.x);
  if (_row.releasePoint == step) {
    return Marker::Release;
  }
  if (_row.hasLoop() && _row.loopStart == step) {
    return Marker::LoopStart;
  }
  if (_row.hasLoop() && _row.loopEnd == step) {
    return Marker::LoopEnd;
  }
  return Marker::None;
}

void StepRowEditor::beginMarkerDrag(Marker marker) {
  _dragging = marker;
  _markerMoved = false;
}

void StepRowEditor::dragMarkerTo(float x) {
  if (_dragging == Marker::None) {
    return;
  }
  const int step = stepAt(x);
  const auto before = _row;
  switch (_dragging) {
    case Marker::LoopStart:
      StepEdit::setLoop(_row, _kind, jmin(step, _row.loopEnd), _row.loopEnd);
      break;
    case Marker::LoopEnd:
      StepEdit::setLoop(_row, _kind, _row.loopStart, jmax(step, _row.loopStart));
      break;
    case Marker::Release:
      StepEdit::setRelease(_row, _kind, step);
      break;
    case Marker::None:
      return;
  }
  if (before.loopStart != _row.loopStart || before.loopEnd != _row.loopEnd ||
      before.releasePoint != _row.releasePoint) {
    emit(!_markerMoved);
    _markerMoved = true;
  }
}

void StepRowEditor::endMarkerDrag() { _dragging = Marker::None; }

void StepRowEditor::setSelection(int from, int to) {
  const int last = columns() - 1;
  _selection = {jlimit(0, last, jmin(from, to)), jlimit(0, last, jmax(from, to))};
  repaint();
}

bool StepRowEditor::copySelection() {
  if (_selection.first < 0 || _row.isEmpty()) {
    return false;
  }
  _tools.clipboard = StepEdit::copyRange(_row, _selection.first, _selection.second);
  return !_tools.clipboard.empty();
}

bool StepRowEditor::pasteAtSelection() {
  if (_tools.clipboard.empty()) {
    return false;
  }
  const int at = _selection.first >= 0 ? _selection.first : 0;
  const auto values = _tools.clipboard;
  edit([this, at, values](Row& r) { StepEdit::paste(r, _kind, at, values); });
  return true;
}

void StepRowEditor::edit(const std::function<void(Row&)>& change) {
  change(_row);
  _row.sanitize(_kind);
  emit(true);
}

void StepRowEditor::showMarkerMenu(int step) {
  PopupMenu menu;
  auto safe = Component::SafePointer<StepRowEditor>(this);
  auto act = [safe](std::function<void(Row&)> change) {
    return [safe, change] {
      if (safe != nullptr) {
        safe->edit(change);
      }
    };
  };
  const auto kind = _kind;
  const bool empty = _row.isEmpty();
  const bool loop = _row.hasLoop();
  const int loopStart = _row.loopStart, loopEnd = _row.loopEnd;
  menu.addItem("Loop start here", !empty, false, act([=](Row& r) {
                 StepEdit::setLoop(r, kind, step, loop ? jmax(step, loopEnd) : r.lastIndex());
               }));
  menu.addItem("Loop end here", !empty, false,
               act([=](Row& r) { StepEdit::setLoop(r, kind, loop ? jmin(step, loopStart) : 0, step); }));
  menu.addItem("Release here", !empty, false, act([=](Row& r) { StepEdit::setRelease(r, kind, step); }));
  menu.addSeparator();
  menu.addItem("Clear loop", loop, false, act([](Row& r) { StepEdit::clearLoop(r); }));
  menu.addItem("Clear release", _row.releasePoint >= 0, false, act([](Row& r) { StepEdit::clearRelease(r); }));
  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this));
}

void StepRowEditor::mouseDown(const MouseEvent& e) {
  if (e.position.y < (float)MARKER_HEIGHT) {
    if (e.mods.isPopupMenu()) {
      showMarkerMenu(stepAt(e.position.x));
      return;
    }
    beginMarkerDrag(markerAt(e.position));
    return;
  }
  if (_tools.tool == StepTool::Select) {
    grabKeyboardFocus();
  }
  beginStroke(e.position);
}

void StepRowEditor::mouseDrag(const MouseEvent& e) {
  if (_dragging != Marker::None) {
    dragMarkerTo(e.position.x);
  } else {
    continueStroke(e.position);
  }
}

void StepRowEditor::mouseUp(const MouseEvent&) {
  endMarkerDrag();
  endStroke();
}

bool StepRowEditor::keyPressed(const KeyPress& key) {
  if (key == KeyPress('c', ModifierKeys::commandModifier, 0)) {
    return copySelection();
  }
  if (key == KeyPress('v', ModifierKeys::commandModifier, 0)) {
    return pasteAtSelection();
  }
  return false;
}

void StepRowEditor::paint(Graphics& g) {
  const auto accent = colourOf(*this, accentColourId);
  const auto grid = colourOf(*this, gridColourId);
  const auto title = colourOf(*this, panelTitleColourId);
  g.fillAll(colourOf(*this, backgroundColourId).darker(0.5f));

  const auto area = plotArea();
  const int n = columns();
  const float colW = area.getWidth() / (float)n;
  auto columnX = [&](int i) { return area.getX() + colW * (float)i; };

  if (_row.hasLoop()) {
    g.setColour(accent.withAlpha(0.18f));
    g.fillRect(columnX(_row.loopStart), 0.0f, colW * (float)(_row.loopEnd - _row.loopStart + 1), (float)getHeight());
  }
  if (_selection.first >= 0) {
    const int a = jmin(_selection.first, _selection.second), b = jmax(_selection.first, _selection.second);
    g.setColour(Colours::white.withAlpha(0.2f));
    g.fillRect(columnX(a), area.getY(), colW * (float)(b - a + 1), area.getHeight());
  }

  // 目盛り: 4 ステップごとに濃く
  for (int i = 1; i < n; ++i) {
    if (colW < 4.0f && i % 4 != 0) {
      continue;
    }
    g.setColour(grid.withAlpha(i % 4 == 0 ? 0.45f : 0.15f));
    g.drawVerticalLine(roundToInt(columnX(i)), area.getY(), area.getBottom());
  }
  if (isBipolar(_kind)) {
    g.setColour(grid.withAlpha(0.6f));
    g.drawHorizontalLine(roundToInt(yOf(0.0f)), area.getX(), area.getRight());
  }

  if (_row.isEmpty()) {
    // 空の行は既定値を返すだけ（処理もしない）
    g.setColour(grid.withAlpha(0.6f));
    const float y = _kind == RowKind::Wave ? area.getBottom() - area.getHeight() / 4.0f
                                           : yOf((float)StepTable::rangeOf(_kind).defaultValue);
    const float dashes[] = {4.0f, 4.0f};
    g.drawDashedLine({area.getX(), y, area.getRight(), y}, dashes, 2, 1.0f);
    g.setFont(FontOptions(12.0f));
    g.drawText("empty (draw to start)", area.reduced(4.0f), Justification::centredLeft);
  } else {
    for (int i = 0; i < n; ++i) {
      const int v = _row.at(i);
      Rectangle<float> bar;
      if (_kind == RowKind::Wave) {
        const float top = area.getBottom() - area.getHeight() * (float)(v + 1) / 4.0f;
        bar = {columnX(i), top, colW, area.getBottom() - top};
        g.setColour(accent.withRotatedHue((float)v * 0.25f));
      } else {
        const float base = isBipolar(_kind) ? yOf(0.0f) : area.getBottom();
        const float y = yOf((float)v);
        bar = {columnX(i), jmin(base, y), colW, jmax(1.5f, std::abs(base - y))};
        g.setColour(accent);
      }
      g.fillRect(bar.reduced(colW > 6.0f ? 1.0f : 0.0f, 0.0f));
    }
    if (_row.interpolation == StepTable::Interpolation::Linear) {
      Path p;
      for (int i = 0; i < n; ++i) {
        const Point<float> pt(columnX(i) + colW / 2.0f, yOf((float)_row.at(i)));
        i == 0 ? p.startNewSubPath(pt) : p.lineTo(pt);
      }
      g.setColour(title);
      g.strokePath(p, PathStrokeType(1.5f));
    }
  }

  // 上の帯の印
  g.setColour(colourOf(*this, backgroundColourId));
  g.fillRect(0.0f, 0.0f, (float)getWidth(), (float)MARKER_HEIGHT);
  const float h = (float)MARKER_HEIGHT;
  if (_row.hasLoop()) {
    const float x0 = columnX(_row.loopStart), x1 = columnX(_row.loopEnd + 1);
    g.setColour(accent);
    g.fillRect(x0, h - 3.0f, x1 - x0, 3.0f);
    Path start, end;
    start.addTriangle(x0, 0.0f, x0, h, x0 + jmin(colW, h), h / 2.0f);
    end.addTriangle(x1, 0.0f, x1, h, x1 - jmin(colW, h), h / 2.0f);
    g.fillPath(start);
    g.fillPath(end);
  }
  if (_row.releasePoint >= 0) {
    const float x = columnX(_row.releasePoint);
    g.setColour(title);
    g.fillRect(x, 0.0f, jmax(2.0f, colW), h);
    g.drawVerticalLine(roundToInt(x), area.getY(), area.getBottom());
  }

  g.setColour(colourOf(*this, panelOutlineColourId).withAlpha(0.6f));
  g.drawRect(getLocalBounds());
}

// ---------------------------------------------------------------------------
// StepTablePanel

StepTablePanel::StepTablePanel() {
  for (int k = 0; k < StepTable::ROW_COUNT; ++k) {
    const auto kind = (RowKind)k;
    auto editor = std::make_unique<StepRowEditor>(kind, _tools);
    editor->onChange = [this, kind](const Row& row, bool newGesture) {
      _table.row(kind) = row;
      if (onChange) {
        onChange(_table, newGesture);
      }
    };
    addAndMakeVisible(*editor);
    _rows[(size_t)k] = std::move(editor);

    auto button = std::make_unique<TextButton>(StepEdit::rowName(kind));
    button->setTooltip("Length, step speed, interpolation, mode and templates");
    button->onClick = [this, kind] { showRowMenu(kind); };
    addAndMakeVisible(*button);
    _rowButtons[(size_t)k] = std::move(button);
  }

  const std::pair<TextButton*, StepTool> tools[] = {
      {&_penButton, StepTool::Pen}, {&_lineButton, StepTool::Line}, {&_selectButton, StepTool::Select}};
  for (const auto& [button, tool] : tools) {
    button->setClickingTogglesState(true);
    button->setRadioGroupId(1, dontSendNotification);
    button->onClick = [this, t = tool] { setTool(t); };
    addAndMakeVisible(*button);
  }
  setTool(StepTool::Pen);
}

void StepTablePanel::setTable(const StepTable::Table& table) {
  _table = table;
  for (int k = 0; k < StepTable::ROW_COUNT; ++k) {
    _rows[(size_t)k]->setRow(_table.rows[(size_t)k]);
  }
}

void StepTablePanel::setTool(StepTool tool) {
  _tools.tool = tool;
  _penButton.setToggleState(tool == StepTool::Pen, dontSendNotification);
  _lineButton.setToggleState(tool == StepTool::Line, dontSendNotification);
  _selectButton.setToggleState(tool == StepTool::Select, dontSendNotification);
}

void StepTablePanel::applyShape(RowKind kind, StepEdit::Shape shape, int length, float strength) {
  rowEditor(kind).edit([=](Row& r) { StepEdit::applyShape(r, kind, shape, length, strength); });
}

void StepTablePanel::paint(Graphics&) {}

void StepTablePanel::resized() {
  constexpr int TOOLBAR_HEIGHT = 24;
  constexpr int LABEL_WIDTH = 76;
  auto area = getLocalBounds();
  {
    auto bar = area.removeFromTop(TOOLBAR_HEIGHT);
    for (auto* b : {&_penButton, &_lineButton, &_selectButton}) {
      b->setBounds(bar.removeFromLeft(60).reduced(1));
    }
  }
  const int rowHeight = area.getHeight() / StepTable::ROW_COUNT;
  for (int k = 0; k < StepTable::ROW_COUNT; ++k) {
    auto row = area.removeFromTop(rowHeight).reduced(0, 1);
    _rowButtons[(size_t)k]->setBounds(row.removeFromLeft(LABEL_WIDTH).reduced(1, 0));
    _rows[(size_t)k]->setBounds(row);
  }
}

void StepTablePanel::showRowMenu(RowKind kind, Component* target) {
  _menuTarget = target != nullptr ? target : _rowButtons[(size_t)kind].get();
  const auto& row = _table.row(kind);
  auto safe = Component::SafePointer<StepTablePanel>(this);
  auto act = [safe, kind](std::function<void(Row&)> change) {
    return [safe, kind, change] {
      if (safe != nullptr) {
        safe->rowEditor(kind).edit(change);
      }
    };
  };

  PopupMenu length;
  for (int n : {4, 8, 16, 32, 64, 128}) {
    length.addItem(String(n) + " steps", true, (int)row.steps.size() == n,
                   act([kind, n](Row& r) { StepEdit::setLength(r, kind, n); }));
  }
  length.addSeparator();
  length.addItem("Clear row", !row.isEmpty(), false, act([kind](Row& r) { StepEdit::setLength(r, kind, 0); }));

  PopupMenu speed;
  for (int frames : {1, 2, 3, 4, 8}) {
    const float ms = FRAME_MS * (float)frames;
    speed.addItem(String(frames) + (frames == 1 ? " frame (" : " frames (") + String(ms, 1) + " ms)", true,
                  !row.length.tempoSync && std::abs(row.length.ms - ms) < 0.01f, act([ms](Row& r) {
                    r.length.tempoSync = false;
                    r.length.ms = ms;
                  }));
  }
  speed.addSeparator();
  for (int division : {8, 16, 32}) {
    speed.addItem("1/" + String(division) + " (tempo sync)", true,
                  row.length.tempoSync && row.length.division == division, act([division](Row& r) {
                    r.length.tempoSync = true;
                    r.length.division = division;
                  }));
  }

  PopupMenu menu;
  menu.addSubMenu("Length", length);
  menu.addSubMenu("Step speed", speed);
  if (kind != RowKind::Wave) {
    const bool linear = row.interpolation == StepTable::Interpolation::Linear;
    menu.addItem("Smooth (linear)", true, linear, act([linear](Row& r) {
                   r.interpolation = linear ? StepTable::Interpolation::None : StepTable::Interpolation::Linear;
                 }));
  }
  if (kind == RowKind::Arpeggio) {
    const bool fixed = row.mode == (int)StepTable::ArpeggioMode::Fixed;
    menu.addItem("Fixed notes", true, fixed, act([fixed](Row& r) {
                   r.mode = (int)(fixed ? StepTable::ArpeggioMode::Relative : StepTable::ArpeggioMode::Fixed);
                 }));
  }
  if (kind == RowKind::Pitch) {
    const bool accumulate = row.mode == (int)StepTable::PitchMode::Accumulate;
    menu.addItem("Accumulate", true, accumulate, act([accumulate](Row& r) {
                   r.mode = (int)(accumulate ? StepTable::PitchMode::Absolute : StepTable::PitchMode::Accumulate);
                 }));
  }
  menu.addSeparator();
  if (!StepEdit::shapesFor(kind).empty()) {
    menu.addItem("Template...", [safe, kind] {
      if (safe != nullptr) {
        safe->showShapeDialog(kind);
      }
    });
  }
  auto& editor = rowEditor(kind);
  menu.addItem("Copy selection", editor.selection().first >= 0, false, [safe, kind] {
    if (safe != nullptr) {
      safe->rowEditor(kind).copySelection();
    }
  });
  menu.addItem("Paste", !_tools.clipboard.empty(), false, [safe, kind] {
    if (safe != nullptr) {
      safe->rowEditor(kind).pasteAtSelection();
    }
  });
  menu.addSeparator();
  menu.addItem("Clear loop", row.hasLoop(), false, act([](Row& r) { StepEdit::clearLoop(r); }));
  menu.addItem("Clear release", row.releasePoint >= 0, false, act([](Row& r) { StepEdit::clearRelease(r); }));

  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(_menuTarget.getComponent()));
}

void StepTablePanel::showShapeDialog(RowKind kind) {
  auto safe = Component::SafePointer<StepTablePanel>(this);
  auto dialog = std::make_unique<ShapeDialog>(kind, [safe, kind](StepEdit::Shape shape, int length, float strength) {
    if (safe != nullptr) {
      safe->applyShape(kind, shape, length, strength);
    }
  });
  Component* button = _menuTarget != nullptr ? _menuTarget.getComponent() : _rowButtons[(size_t)kind].get();
  CallOutBox::launchAsynchronously(std::move(dialog), button->getScreenBounds(), nullptr);
}

}  // namespace sana_gui
