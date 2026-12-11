#include "Pages.h"

#include "../DSP/SimpleSteps.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int MARGIN = SP_S;
constexpr int BAR_HEIGHT = CONTROL_H + 2 * SP_XS;  // レイヤー・ステップ・速さの段
constexpr int TAB_HEIGHT = CONTROL_H + 2 * SP_XS;  // 行のタブの段
constexpr int HINT_HEIGHT = 18;
constexpr int LABEL_WIDTH = 84;
constexpr int LAYER_KNOB_H = 84;     // Layer 画面のつまみ（2 枚のパネルとフィルターを縦に入れる）
constexpr int LAYER_SWITCH_W = 68;   // Layer 画面でつまみの左に置くスイッチの幅
constexpr int SETTINGS_KNOB_H = 96;  // Settings 画面のつまみ
constexpr int CARD_TITLE_HEIGHT = 26;
constexpr int EFFECT_CARD_HEIGHT = 48;
constexpr int TYPE_WIDTH = 112;
constexpr int LAYER_BUTTON_WIDTH = 40;
constexpr int GROUP_GAP = 16;  // ステップと速さの組の間（くっつくと押し間違える）
constexpr int ENABLE_LAYER_WIDTH = 180;
constexpr int MIX_INDEX = 1;  // CHORUS / REVERB のパネルで「混ぜる」の位置

using StepTable::RowKind;

struct Entry {
  RangedAudioParameter* param;
  String label;
  String unit;
};

// パネルを作り、つまみの場所を Places へ登録する
std::unique_ptr<ParameterListPanel> makeList(Places& places, ParamPlace base, const String& title,
                                             const std::vector<Entry>& entries) {
  std::vector<ParameterListPanel::Item> items;
  for (const auto& e : entries) {
    items.push_back({e.param, e.label.toStdString(), e.unit.toStdString()});
    auto place = base;
    place.group = title;
    place.label = e.label;
    places.add(e.param, place);
  }
  auto panel = std::make_unique<ParameterListPanel>(title, items);
  panel->setLabelWidth(LABEL_WIDTH);
  return panel;
}

// 混ぜる量（Mix）が 0 なら、Mix 以外は効かないので暗くする
void dimUnlessMixed(ParameterListPanel& panel, AudioParameterFloat* mix) {
  for (int i = 0; i < panel.itemCount(); ++i) {
    if (i != MIX_INDEX) {
      panel.setCondition(i, [mix] { return mix->get() > 0.0f; });
    }
  }
}

String rowTitle(RowKind kind) {
  switch (kind) {
    case RowKind::Volume: return L("音量", "Volume");
    case RowKind::Pitch: return L("音程", "Pitch");
    case RowKind::Wave: return L("形", "Shape");  // タブの「波形をつくる」と分ける
    case RowKind::Arpeggio: return L("アルペジオ", "Arpeggio");
    case RowKind::Cutoff: return L("明るさ", "Brightness");
  }
  return {};
}

String layerName(int layer) { return "L" + String(layer + 1); }

void setOn(TextButton& button, bool on) {
  button.setClickingTogglesState(false);
  setButtonRole(button, ButtonRole::Toggle);
  button.setToggleState(on, dontSendNotification);
}
}  // namespace

//==============================================================================
void Places::add(const AudioProcessorParameter* param, ParamPlace place) {
  if (param != nullptr) {
    _items.emplace_back(param, std::move(place));
  }
}

const ParamPlace* Places::find(const AudioProcessorParameter* param) const {
  for (const auto& [p, place] : _items) {
    if (p == param) {
      return &place;
    }
  }
  return nullptr;
}

int Places::count(const AudioProcessorParameter* param) const {
  int n = 0;
  for (const auto& item : _items) {
    n += item.first == param ? 1 : 0;
  }
  return n;
}

String Places::describe(const ParamPlace& place) {
  const String sep = String::fromUTF8(" \xe2\x80\xba ");
  StringArray parts;
  parts.add(place.screen == Screen::Count ? L("プリセット", "Preset") : screenTitle(place.screen));
  if (place.layer >= 0) {
    parts.add(layerName(place.layer));
  }
  if (place.group.isNotEmpty() && place.group != place.label) {
    parts.add(place.group);
  }
  parts.add(place.label);
  return parts.joinIntoString(sep);
}

//==============================================================================
Stepper::Stepper(String caption) {
  _caption.setText(caption, dontSendNotification);
  _caption.setJustificationType(Justification::centredLeft);
  _caption.setBorderSize(BorderSize<int>(0));
  _caption.setFont(dotFont(FONT_DOT));
  _value.setJustificationType(Justification::centred);
  _value.setBorderSize(BorderSize<int>(0));
  _value.setFont(dotFont(FONT_DOT));
  _minus.onClick = [this] {
    if (onStep) {
      onStep(-1);
    }
  };
  _plus.onClick = [this] {
    if (onStep) {
      onStep(1);
    }
  };
  addAndMakeVisible(_caption);
  addAndMakeVisible(_value);
  addAndMakeVisible(_minus);
  addAndMakeVisible(_plus);
}

void Stepper::setText(const String& text) { _value.setText(text, dontSendNotification); }

// 見出し・−・値・＋を 1 つの枠で囲み、隣の組と見分ける
void Stepper::paint(Graphics& g) {
  drawPixelFrame(g, getLocalBounds().toFloat(), colourOf(*this, panelOutlineColourId));
}

int Stepper::captionWidth() const {
  return (int)std::ceil(GlyphArrangement::getStringWidth(_caption.getFont(), _caption.getText())) + SP_M;
}

void Stepper::resized() {
  auto area = getLocalBounds().reduced(SP_XS);
  const int button = std::min(CONTROL_H, area.getHeight());
  area.removeFromLeft(SP_S);
  _caption.setBounds(area.removeFromLeft(std::min(captionWidth(), area.getWidth() / 2)));
  _minus.setBounds(area.removeFromLeft(button));
  _plus.setBounds(area.removeFromRight(button));
  _value.setBounds(area);
}

//==============================================================================
WavePage::WavePage(PluginProcessor& p, Places& places)
    : _processor(p),
      _patch(p.getPatch()),
      _tree(p.getPatch().tree()),
      _steps(L("ステップ", "Steps")),
      _speed(L("速さ", "Speed")),
      _bars(p.getPlayMonitor()) {
  setName("WavePage");
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    auto& button = _layerButtons[(size_t)layer];
    button.setButtonText(layerName(layer));
    button.setTooltip(L("編集するレイヤー", "Layer to edit"));
    button.onClick = [this, layer] {
      showLayer(layer);
      if (onLayerChanged) {
        onLayerChanged(layer);
      }
    };
    addAndMakeVisible(button);
  }
  for (int i = 0; i < SimpleSteps::ROW_TAB_COUNT; ++i) {
    auto& button = _rowButtons[(size_t)i];
    button.setButtonText(rowTitle(SimpleSteps::ROWS[i]));
    button.onClick = [this, i] { selectRow(SimpleSteps::ROWS[i]); };
    addAndMakeVisible(button);
  }
  _loop.setButtonText(L("くり返す", "Repeat"));
  _loop.setTooltip(L("この行を最後まで行ったら最初へ戻る", "Loop this row while the note is held"));
  _loop.onClick = [this] { setLoops(true); };
  _once.setButtonText(L("1回だけ", "Once"));
  _once.setTooltip(L("この行を 1 回だけ進めて最後の値で止まる", "Play this row once and hold the last value"));
  _once.onClick = [this] { setLoops(false); };
  addAndMakeVisible(_loop);
  addAndMakeVisible(_once);
  _enableLayer.setTooltip(L("このレイヤーはオフなので、今は鳴りませんの", "This layer is off, so you won't hear it"));
  _enableLayer.onClick = [this] {
    auto* enable = _processor.layerParameters()[(size_t)_layer]->Enable;
    _patch.beginTransaction(layerName(_layer) + " On");
    _patch.setParameter(*enable, 1.0f);
    status(layerName(_layer) + L(" をオン", " on"));
    refreshLayerEnabled();
  };
  addChildComponent(_enableLayer);

  _steps.onStep = [this](int dir) { changeStepCount(dir); };
  _steps.minus().setTooltip(L("ステップを減らす（全部の行）", "Fewer steps (every row)"));
  _steps.plus().setTooltip(L("ステップを増やす（全部の行）", "More steps (every row)"));
  _speed.onStep = [this](int dir) { changeSpeed(dir); };
  addAndMakeVisible(_steps);
  addAndMakeVisible(_speed);
  places.add(p.voicingParameters.StepSpeed, {Screen::Wave, Box::Count, -1, L("ステップ", "Steps"), L("速さ", "Speed")});

  _bars.onEdit = [this](int step, int value, bool first) { editStep(step, value, first); };
  _bars.onStepClick = [this](int step, Rectangle<int> cell) { showShapeMenu(step, cell); };
  _bars.onStepWheel = [this](int step, int dir) { cycleStepShape(step, dir); };
  addAndMakeVisible(_bars);
  _tiles.onPick = [this](int index) { pickTile(index); };
  addAndMakeVisible(_tiles);

  _tree.addListener(this);
  startTimerHz(5);
  showLayer(0);
}

WavePage::~WavePage() {
  _tree.removeListener(this);
  cancelPendingUpdate();
  stopTimer();
}

void WavePage::showLayer(int layer) {
  _layer = jlimit(0, Patch::LAYER_COUNT - 1, layer);
  refreshFromPatch();
  refreshLayerEnabled();
}

void WavePage::refreshLayerEnabled() {
  const bool off = !_processor.layerParameters()[(size_t)_layer]->Enable->get();
  const auto text = layerName(_layer) + L(" をオンにする", ": turn on");
  if (_enableLayer.getButtonText() != text) {
    _enableLayer.setButtonText(text);
  }
  if (_enableLayer.isVisible() != off) {
    _enableLayer.setVisible(off);
    resized();
  }
}

void WavePage::selectRow(RowKind kind) {
  _row = kind;
  refreshFromPatch();
}

int WavePage::length() const {
  const int count = SimpleSteps::stepCount(_data);
  return count > 0 ? count : SimpleSteps::DEFAULT_STEPS;
}

void WavePage::refreshFromPatch() {
  _data = _patch.snapshot();
  const auto& layer = _data.layers[(size_t)_layer];
  const auto& row = layer.table.row(_row);
  _bars.setContent(_layer, _row, layer, length());
  refreshTiles(layer);

  for (int i = 0; i < Patch::LAYER_COUNT; ++i) {
    setOn(_layerButtons[(size_t)i], i == _layer);
  }
  for (int i = 0; i < SimpleSteps::ROW_TAB_COUNT; ++i) {
    setOn(_rowButtons[(size_t)i], SimpleSteps::ROWS[i] == _row);
  }
  const bool empty = row.isEmpty();
  const bool loop = !empty && SimpleSteps::loops(row);
  setOn(_loop, loop);
  setOn(_once, !empty && !loop);
  _loop.setEnabled(!empty);
  _once.setEnabled(!empty);

  // 棒に見えている数（この行の長さ。空の行なら全体の長さ）
  const int count = row.isEmpty() ? SimpleSteps::stepCount(_data) : _bars.count();
  _steps.setText(count > 0 ? String(count) : String("-"));
  refreshSpeed();
  repaint(_hint);
}

void WavePage::refreshTiles(const Patch::Layer& layer) {
  const bool wave = _row == RowKind::Wave;
  if ((int)_row != _tileKind) {
    _tileKind = (int)_row;
    StringArray names, tips;
    for (const auto& tile : wave ? SimpleSteps::waveTiles() : SimpleSteps::tilesFor(_row)) {
      names.add(L(tile.ja, tile.en));
      tips.add(L(tile.tipJa, tile.tipEn));
    }
    _tiles.setTitle(wave ? L("全部のマスをこの形に", "Set every step to") : L("型", "Pattern"));
    _tiles.setTiles(names, tips);
  }
  _tiles.setCurrent(wave ? SimpleSteps::matchWaveTile(layer) : SimpleSteps::matchTile(_row, layer.table.row(_row)));
}

void WavePage::refreshSpeed() {
  const float percent = _processor.voicingParameters.StepSpeed->get();
  const double base = SimpleSteps::baseStepsPerSecond(_data);
  if (base > 0.0) {
    _speed.setText(String(roundToInt(base * (double)percent / 100.0)) + L(" 歩/秒", " steps/s"));
  } else {
    _speed.setText(String(roundToInt(percent)) + " %");
  }
}

void WavePage::status(const String& what) {
  if (onStatus) {
    const String sep = String::fromUTF8(" \xe2\x80\xba ");
    onStatus(screenTitle(Screen::Wave) + sep + layerName(_layer) + sep + rowTitle(_row) + sep + what);
  }
}

void WavePage::pickTile(int index) {
  auto data = _patch.snapshot();
  auto& layer = data.layers[(size_t)_layer];
  if (_row == RowKind::Wave) {
    const auto& tiles = SimpleSteps::waveTiles();
    if (index < 0 || index >= (int)tiles.size()) {
      return;
    }
    SimpleSteps::applyWaveTile(layer, index, length());
    if (index < SimpleSteps::waveTileCount()) {
      _brush = index;
    }
    const auto name = L(tiles[(size_t)index].ja, tiles[(size_t)index].en);
    _patch.beginTransaction("Wave: " + name);
    _patch.setLayerTable(_layer, layer.table);
    _patch.setLayerPalette(_layer, layer.palette);
    status(L("型 = ", "Pattern = ") + name);
  } else {
    const auto& tiles = SimpleSteps::tilesFor(_row);
    if (index < 0 || index >= (int)tiles.size()) {
      return;
    }
    auto& row = layer.table.rows[(size_t)_row];
    const auto timing = row.length;
    row = SimpleSteps::makeTile(_row, index, length());
    row.length = timing;
    const auto name = L(tiles[(size_t)index].ja, tiles[(size_t)index].en);
    _patch.beginTransaction("Pattern: " + name);
    _patch.setLayerTable(_layer, layer.table);
    status(L("型 = ", "Pattern = ") + name);
  }
  refreshFromPatch();
}

void WavePage::setLoops(bool loop) {
  auto data = _patch.snapshot();
  auto& table = data.layers[(size_t)_layer].table;
  auto& row = table.rows[(size_t)_row];
  if (row.isEmpty() || SimpleSteps::loops(row) == loop) {
    return;
  }
  SimpleSteps::setLoops(row, _row, loop);
  _patch.beginTransaction(loop ? "Repeat row" : "Play row once");
  _patch.setLayerTable(_layer, table);
  status(loop ? L("くり返す", "Repeat") : L("1回だけ", "Once"));
  refreshFromPatch();
}

void WavePage::changeStepCount(int dir) {
  auto data = _patch.snapshot();
  if (SimpleSteps::stepCount(data) == 0) {
    return;  // 全部の行が空（伸ばす行が無い）
  }
  // 見えている行の数から 1 段動かし、全部の行をその数にそろえる
  const auto& shown = data.layers[(size_t)_layer].table.row(_row);
  const int current = shown.isEmpty() ? SimpleSteps::stepCount(data) : (int)shown.steps.size();
  const int next = SimpleSteps::nextStepCount(current, dir);
  if (next == current && SimpleSteps::stepCount(data) == current) {
    return;
  }
  SimpleSteps::setStepCount(data, next);
  _patch.beginTransaction("Steps: " + String(next));
  _patch.setAll(data);
  if (onStatus) {
    onStatus(screenTitle(Screen::Wave) + String::fromUTF8(" \xe2\x80\xba ") + L("ステップ = ", "Steps = ") + String(next));
  }
  refreshFromPatch();
}

void WavePage::changeSpeed(int dir) {
  auto* param = _processor.voicingParameters.StepSpeed;
  const float next = SimpleSteps::nextSpeed(param->get(), dir);
  if (exactlyEqual(next, param->get())) {
    return;
  }
  setParameter(param, next);  // 「いま触っている」はパラメータのジェスチャーから出る
  refreshSpeed();
}

void WavePage::editStep(int step, int value, bool first) {
  auto data = _patch.snapshot();
  auto& layer = data.layers[(size_t)_layer];
  auto& row = layer.table.rows[(size_t)_row];
  const int n = length();
  if (_row == RowKind::Wave) {
    if (!SimpleSteps::paintWave(layer, step, SimpleSteps::waveTileShape(_brush), n)) {
      status(L("1 つのレイヤーで使える形は 4 種類までですわ", "Up to 4 shapes per layer"));
      return;
    }
    if (first) {
      _patch.beginTransaction("Paint wave");
    }
    _patch.setLayerTable(_layer, layer.table);
    _patch.setLayerPalette(_layer, layer.palette);
    status(L("ステップ ", "Step ") + String(step + 1));
    return;
  }
  if (row.isEmpty()) {
    StepEdit::setLength(row, _row, n);
  }
  if (step < 0 || step >= (int)row.steps.size()) {
    return;
  }
  if (row.at(step) == value) {
    return;
  }
  if (first) {
    _patch.beginTransaction("Edit " + rowTitle(_row));
  }
  StepEdit::setStep(row, _row, step, value);
  _patch.setLayerTable(_layer, layer.table);
  status(L("ステップ ", "Step ") + String(step + 1) + " = " + String(value));
}

int WavePage::stepShape(int step) const {
  const auto data = _patch.snapshot();
  const auto& layer = data.layers[(size_t)_layer];
  const auto shape = SimpleSteps::slotAt(layer, step).shape;
  for (int i = 0; i < SimpleSteps::waveTileCount(); ++i) {
    if (SimpleSteps::waveTileShape(i) == shape) {
      return i;
    }
  }
  return -1;
}

bool WavePage::setStepShape(int step, int shape) {
  if (shape < 0 || shape >= SimpleSteps::waveTileCount()) {
    return false;
  }
  auto data = _patch.snapshot();
  auto& layer = data.layers[(size_t)_layer];
  const int n = length();
  if (step < 0 || step >= n) {
    return false;
  }
  const auto& tile = SimpleSteps::waveTiles()[(size_t)shape];
  const auto name = L(tile.ja, tile.en);
  if (!SimpleSteps::paintWave(layer, step, SimpleSteps::waveTileShape(shape), n)) {
    status(L("1 つのレイヤーで使える形は 4 種類までですわ", "Up to 4 shapes per layer"));
    return false;
  }
  _brush = shape;
  _patch.beginTransaction("Wave step: " + name);
  _patch.setLayerTable(_layer, layer.table);
  _patch.setLayerPalette(_layer, layer.palette);
  status(L("ステップ ", "Step ") + String(step + 1) + " = " + name);
  refreshFromPatch();
  return true;
}

void WavePage::cycleStepShape(int step, int dir) {
  const int count = SimpleSteps::waveTileCount();
  const int current = std::max(0, stepShape(step));
  for (int k = 1; k < count; ++k) {
    const int next = ((current + dir * k) % count + count) % count;
    if (setStepShape(step, next)) {
      return;
    }
  }
}

void WavePage::showShapeMenu(int step, Rectangle<int> cell) {
  PopupMenu menu;
  menu.addSectionHeader(L("ステップ ", "Step ") + String(step + 1) + L(" の形", " shape"));
  const int current = stepShape(step);
  for (int i = 0; i < SimpleSteps::waveTileCount(); ++i) {
    const auto& tile = SimpleSteps::waveTiles()[(size_t)i];
    menu.addItem(i + 1, L(tile.ja, tile.en), true, i == current);
  }
  SafePointer<WavePage> safe(this);
  menu.showMenuAsync(PopupMenu::Options().withTargetScreenArea(_bars.localAreaToGlobal(cell)),
                     [safe, step](int result) {
                       if (safe != nullptr && result > 0) {
                         safe->setStepShape(step, result - 1);
                       }
                     });
}

void WavePage::resized() {
  auto area = getLocalBounds().reduced(MARGIN);
  {
    auto top = area.removeFromTop(BAR_HEIGHT);
    for (auto& button : _layerButtons) {
      button.setBounds(top.removeFromLeft(LAYER_BUTTON_WIDTH).reduced(SP_XS));
    }
    top.removeFromLeft(SP_L);
    // 組 = 枠 + 見出し + −/+（CONTROL_H 角）+ 値。値の幅は中身に合わせる
    const auto group = [&top](Stepper& s, int valueWidth, int maxWidth) {
      const int width = std::min(SP_XS * 2 + SP_S + s.captionWidth() + CONTROL_H * 2 + valueWidth, maxWidth);
      s.setBounds(top.removeFromLeft(std::min(width, top.getWidth())));
    };
    group(_steps, 44, top.getWidth() / 2);
    top.removeFromLeft(GROUP_GAP);
    group(_speed, 110, top.getWidth());
  }
  area.removeFromTop(SP_S);
  {
    auto tabs = area.removeFromTop(TAB_HEIGHT);
    _once.setBounds(tabs.removeFromRight(72).reduced(SP_XS));
    _loop.setBounds(tabs.removeFromRight(72).reduced(SP_XS));
    tabs.removeFromRight(SP_L);
    const int tabWidth = std::min(84, tabs.getWidth() / SimpleSteps::ROW_TAB_COUNT);
    for (auto& button : _rowButtons) {
      button.setBounds(tabs.removeFromLeft(tabWidth).reduced(SP_XS));
    }
  }
  _tiles.setBounds(area.removeFromBottom(TileStrip::STRIP_HEIGHT + SP_S).withTrimmedTop(SP_S));
  _hint = area.removeFromBottom(HINT_HEIGHT);
  _bars.setBounds(area.withTrimmedTop(SP_S));
  // レイヤーがオフなら、棒の上の真ん中に「オンにする」を出す（上の段に置くと見落とす）
  if (_enableLayer.isVisible()) {
    const auto bars = _bars.getBounds();
    _enableLayer.setBounds(Rectangle<int>(std::min(ENABLE_LAYER_WIDTH, bars.getWidth()), CONTROL_H)
                               .withCentre({bars.getCentreX(), bars.getY() + SP_M + CONTROL_H / 2}));
    _enableLayer.toFront(false);
  }
}

void WavePage::paint(Graphics& g) {
  g.setColour(colourOf(*this, gridColourId).brighter(0.6f));
  g.setFont(smallFont(FONT_SMALL));
  const auto hint = _row == RowKind::Wave
                        ? L("マスを押す = 形を選ぶ・ホイール = 形を順に・なぞる = 同じ形で塗る", "Click a step to pick its shape, scroll to cycle, drag to paint")
                        : L("棒を押す・なぞると値が変わりますわ", "Click or drag the bars to change the values");
  g.drawText(hint, _hint, Justification::centredLeft, true);
}

//==============================================================================
LayerFilterPanel::LayerFilterPanel(PluginProcessor& p, int layer)
    : BaseComponent(L("フィルター", "Filter")),
      _patch(p.getPatch()),
      _layer(layer),
      _brightness(L("明るさ", "Brightness").toStdString(), "", 100.0f, 0.0f, 100.0f, 1.0f),
      _type(L("種類", "Type").toStdString(), p.layerParameters()[(size_t)layer]->FilterType),
      _resonance(L("クセ", "Resonance").toStdString(), "%", p.layerParameters()[(size_t)layer]->Resonance) {
  for (auto* label : {&_brightness.label, &_resonance.label}) {
    label->setTooltip(label == &_brightness.label ? L("100 でフィルターなし。下げるほど こもった音", "100 = no filter; lower = darker")
                                                  : L("切れ目の強調（レゾナンス）", "Resonance"));
  }
  _brightness.LABEL_WIDTH = LABEL_WIDTH;
  _type.LABEL_WIDTH = LABEL_WIDTH;
  _resonance.LABEL_WIDTH = LABEL_WIDTH;
  _brightness.slider.onDragStart = [this] {
    _dragging = true;
    _newGesture = true;
  };
  _brightness.slider.onDragEnd = [this] { _dragging = false; };
  _brightness.slider.onValueChange = [this] {
    const bool first = !_dragging || _newGesture;
    _newGesture = false;
    setBrightness(roundToInt(_brightness.getValue()), first);
  };
  addParameterWidget(_brightness);
  addParameterWidget(_type);
  addParameterWidget(_resonance);
  updateState();
}

void LayerFilterPanel::setBrightness(int value, bool first) {
  auto data = _patch.snapshot();
  auto& table = data.layers[(size_t)_layer].table;
  auto& row = table.rows[(size_t)RowKind::Cutoff];
  if (SimpleSteps::brightness(row) == value) {
    return;
  }
  const int count = SimpleSteps::stepCount(data);
  if (first) {
    _patch.beginTransaction("Brightness");
  }
  SimpleSteps::setBrightness(row, value, count > 0 ? count : SimpleSteps::DEFAULT_STEPS);
  _patch.setLayerTable(_layer, table);
  _brightness.setValue((float)value);
  if (onStatus) {
    const String sep = String::fromUTF8(" \xe2\x80\xba ");
    onStatus(screenTitle(Screen::Layer) + sep + layerName(_layer) + sep + L("フィルター", "Filter") + sep +
             L("明るさ = ", "Brightness = ") + String(value));
  }
}

void LayerFilterPanel::updateState() {
  if (_dragging) {
    return;
  }
  const int value = SimpleSteps::brightness(_patch.snapshot().layers[(size_t)_layer].table.row(RowKind::Cutoff));
  if (value >= 0) {
    _brightness.setValue((float)value);
  }
  // 行で動いている明るさ（古い音色・AI の案）は薄く出す。動かすと一定の値になる
  _brightness.setAlpha(value >= 0 ? 1.0f : 0.5f);
}

void LayerFilterPanel::resized() {
  const auto h = rowHeight();
  auto bounds = contentBounds();
  _brightness.setBounds(bounds.removeFromTop(h));
  _type.setBounds(bounds.removeFromTop(h));
  _resonance.setBounds(bounds.removeFromTop(h));
}

//==============================================================================
LayerPage::LayerPage(PluginProcessor& p, Places& places) {
  setName("LayerPage");
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    auto& params = *p.layerParameters()[(size_t)layer];
    const auto box = layer == 0 ? Box::Layer1 : Box::Layer2;
    _balance[(size_t)layer] = makeList(places, {Screen::Layer, Box::Mixer, layer, {}, {}}, L("バランス", "Balance"),
                                       {{params.Enable, L("オン", "On"), ""},
                                        {params.Level, L("音量", "Level"), "%"},
                                        {params.Pan, L("左右", "Pan"), ""},
                                        {params.DetuneSemi, L("半音", "Semi"), ""},
                                        {params.DetuneCent, L("セント", "Cent"), "ct"}});
    auto& vib = layer == 0 ? p.vibratoParameters : p.vibrato2Parameters;
    _vibrato[(size_t)layer] = makeList(places, {Screen::Layer, box, layer, {}, {}}, L("ビブラート", "Vibrato"),
                                       {{vib.VibratoEnable, L("オン", "On"), ""},
                                        {vib.VibratoAmount, L("深さ", "Depth"), ""},
                                        {vib.VibratoSpeed, L("速さ", "Speed"), "Hz"},
                                        {vib.VibratoAttackDeleySwitch, L("遅らせる", "Delay"), ""},
                                        {vib.VibratoAttackTime, L("遅れ", "Delay time"), "sec"}});
    _filters[(size_t)layer] = std::make_unique<LayerFilterPanel>(p, layer);
    _filters[(size_t)layer]->onStatus = [this](const String& s) {
      if (onStatus) {
        onStatus(s);
      }
    };
    const auto filterGroup = L("フィルター", "Filter");
    places.add(params.FilterType, {Screen::Layer, box, layer, filterGroup, L("種類", "Type")});
    places.add(params.Resonance, {Screen::Layer, box, layer, filterGroup, L("クセ", "Resonance")});
    // 量はつまみで回す（G26）。縦が狭いのでスイッチは左、つまみは右に 1 行で並べる
    _balance[(size_t)layer]->setKnobs(true, 4, LAYER_KNOB_H, LAYER_SWITCH_W);
    _vibrato[(size_t)layer]->setKnobs(true, 3, LAYER_KNOB_H, LAYER_SWITCH_W);
    addAndMakeVisible(*_balance[(size_t)layer]);
    addAndMakeVisible(*_vibrato[(size_t)layer]);
    addAndMakeVisible(*_filters[(size_t)layer]);
  }
}

void LayerPage::resized() {
  auto area = getLocalBounds().reduced(MARGIN);
  const int width = area.getWidth() / Patch::LAYER_COUNT;
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    auto column = area.removeFromLeft(width).reduced(MARGIN, 0);
    _titles[(size_t)layer] = column.removeFromTop(CARD_TITLE_HEIGHT);
    // 行の高さはどのパネルも同じ。パネルは中身の高さで上から詰める
    const auto place = [&column](Component& panel, int height) {
      panel.setBounds(column.removeFromTop(std::min(height, column.getHeight())));
      column.removeFromTop(SP_XS);
    };
    place(*_balance[(size_t)layer], _balance[(size_t)layer]->preferredHeight());
    place(*_vibrato[(size_t)layer], _vibrato[(size_t)layer]->preferredHeight());
    place(*_filters[(size_t)layer], BaseComponent::heightFor(LayerFilterPanel::ROWS));
  }
}

void LayerPage::paint(Graphics& g) {
  g.setFont(dotFont(FONT_PAGE));
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    g.setColour(colourOf(*this, layerColourId(layer)));
    g.drawText(L("レイヤー ", "Layer ") + String(layer + 1), _titles[(size_t)layer], Justification::centredLeft);
  }
}

//==============================================================================
EffectsPage::EffectsPage(PluginProcessor& p, Places& places) : _processor(p) {
  setName("EffectsPage");
  for (int i = 0; i < CARD_COUNT; ++i) {
    const auto box = BOXES[i];
    const ParamPlace base{Screen::Effects, box, -1, {}, {}};
    auto& panels = _panels[(size_t)i];
    _types[(size_t)i] = makeEffectTypeStrip(p, box);
    switch (box) {
      case Box::Circuit:
        // 機種は左の型（Clean / NES …）で選ぶ。パネルに同じ選択欄を置かない
        places.add(p.circuitParameters.Model, {Screen::Effects, box, -1, boxTitle(box), L("種類", "Type")});
        panels.push_back(makeList(places, base, boxTitle(box),
                                  {{p.circuitParameters.Drive, L("歪み", "Drive"), "%"},
                                   {p.circuitParameters.Mix, L("混ぜる", "Mix"), "%"},
                                   {p.circuitParameters.LowCut, L("低音カット", "Low cut"), "Hz"},
                                   {p.circuitParameters.HiCut, L("高音カット", "Hi cut"), "Hz"},
                                   {p.circuitParameters.Bits, L("ビット", "Bits"), "bit"},
                                   {p.circuitParameters.Rate, L("レート", "Rate"), "Hz"}}));
        break;
      case Box::Chorus:
        panels.push_back(makeList(places, base, boxTitle(box),
                                  {{p.chorusParameters.Depth, L("深さ", "Depth"), "%"},
                                   {p.chorusParameters.Mix, L("混ぜる", "Mix"), "%"},
                                   {p.chorusParameters.Rate, L("速さ", "Rate"), "Hz"},
                                   {p.chorusParameters.Detune, L("ずらし", "Detune"), "ct"},
                                   {p.chorusParameters.Width, L("広がり", "Width"), "%"}}));
        dimUnlessMixed(*panels.back(), p.chorusParameters.Mix);
        break;
      case Box::Echo:
        panels.push_back(makeList(places, base, boxTitle(box),
                                  {{p.midiEchoParameters.IsEchoEnable, L("オン", "On"), ""},
                                   {p.midiEchoParameters.EchoDuration, L("間隔", "Time"), "sec"},
                                   {p.midiEchoParameters.EchoRepeat, L("回数", "Repeat"), ""},
                                   {p.midiEchoParameters.VolumeOffset, L("残り方", "Feedback"), "%"},
                                   {p.midiEchoParameters.PingPong, L("左右に", "Ping-pong"), ""}}));
        break;
      case Box::Reverb:
        panels.push_back(makeList(places, base, boxTitle(box),
                                  {{p.reverbParameters.Size, L("広さ", "Size"), "%"},
                                   {p.reverbParameters.Mix, L("混ぜる", "Mix"), "%"},
                                   {p.reverbParameters.Damping, L("こもり", "Damping"), "%"}}));
        dimUnlessMixed(*panels.back(), p.reverbParameters.Mix);
        break;
      case Box::Out:
        // 音量とカットを 1 枚に（途中のスイッチはすぐ下の周波数だけを暗くする）
        panels.push_back(makeList(places, base, boxTitle(box),
                                  {{p.chipOscParameters.VolumeLevel, L("音量", "Volume"), "dB"},
                                   {p.filterParameters.HicutEnable, L("高音カット", "Hi cut"), ""},
                                   {p.filterParameters.HicutFreq, L("高音の境", "Hi freq"), "Hz"},
                                   {p.filterParameters.LowcutEnable, L("低音カット", "Low cut"), ""},
                                   {p.filterParameters.LowcutFreq, L("低音の境", "Low freq"), "Hz"}}));
        break;
      case Box::Layer1:
      case Box::Layer2:
      case Box::Mixer:
      case Box::Count: break;
    }
    if (_types[(size_t)i] != nullptr) {
      addChildComponent(*_types[(size_t)i]);
    }
    for (auto& panel : panels) {
      panel->setKnobs(true);  // エフェクトの量はつまみで回す（G24）
      addChildComponent(*panel);
    }
  }
  selectBox(Box::Circuit);
}

EffectsPage::~EffectsPage() { stopTimer(); }

int EffectsPage::indexOf(Box box) {
  for (int i = 0; i < CARD_COUNT; ++i) {
    if (BOXES[i] == box) {
      return i;
    }
  }
  return -1;
}

void EffectsPage::selectBox(Box box) {
  if (indexOf(box) < 0) {
    return;
  }
  _box = box;
  for (int i = 0; i < CARD_COUNT; ++i) {
    const bool shown = BOXES[i] == box;
    if (_types[(size_t)i] != nullptr) {
      _types[(size_t)i]->setVisible(shown);
    }
    for (auto& panel : _panels[(size_t)i]) {
      panel->setVisible(shown);
    }
  }
  resized();
  repaint();
}

Rectangle<int> EffectsPage::cardBounds(Box box) const {
  const int i = indexOf(box);
  return i < 0 ? Rectangle<int>() : _cardBounds[(size_t)i];
}

TileStrip* EffectsPage::typeStrip(Box box) {
  const int i = indexOf(box);
  return i < 0 ? nullptr : _types[(size_t)i].get();
}

Component& EffectsPage::panel(Box box, int index) {
  auto& panels = _panels[(size_t)jmax(0, indexOf(box))];
  return *panels[(size_t)jlimit(0, (int)panels.size() - 1, index)];
}

void EffectsPage::resized() {
  auto area = getLocalBounds().reduced(MARGIN);
  _cards = area.removeFromTop(EFFECT_CARD_HEIGHT);
  {
    auto cards = _cards;
    const int width = cards.getWidth() / CARD_COUNT;
    for (int i = 0; i < CARD_COUNT; ++i) {
      // 右の SP_M は次のカードへの矢印の場所
      _cardBounds[(size_t)i] = cards.removeFromLeft(width).withTrimmedRight(SP_M).reduced(0, SP_XS);
    }
  }
  area.removeFromTop(SP_M);
  const int i = indexOf(_box);
  if (auto* types = _types[(size_t)i].get()) {
    // 型の枠は中身の高さだけ（下端まで伸ばさない）
    auto column = area.removeFromLeft(TYPE_WIDTH);
    types->setBounds(column.removeFromTop(std::min(types->preferredHeight(), column.getHeight())));
    area.removeFromLeft(SP_M);
  }
  // パネルは残りの幅いっぱい、高さは中身に合わせる
  for (auto& panel : _panels[(size_t)i]) {
    panel->setBounds(area.removeFromTop(std::min(panel->preferredHeight(), area.getHeight())));
    area.removeFromTop(SP_M);
  }
}

void EffectsPage::paint(Graphics& g) {
  for (int i = 0; i < CARD_COUNT; ++i) {
    const auto box = BOXES[i];
    const auto r = _cardBounds[(size_t)i].toFloat();
    const auto status = boxStatus(_processor, box);
    const bool selected = box == _box;
    g.setColour(colourOf(*this, pageButtonColourId).withAlpha(selected ? 0.9f : 0.35f));
    g.fillRect(r.reduced(SanaLookAndFeel::PIXEL));
    // 選んでいる箱は FlowMap と同じ太い枠
    if (selected) {
      drawSelection(g, r, colourOf(*this, focusColourId));
    } else {
      drawPixelFrame(g, r, colourOf(*this, panelOutlineColourId));
    }
    const float alpha = status.active ? 1.0f : DISABLED_ALPHA;
    const auto text = r.reduced((float)SP_M, (float)SP_S);
    g.setColour(colourOf(*this, panelTitleColourId).withAlpha(alpha));
    g.setFont(dotFont(FONT_DOT));
    g.drawText(boxTitle(box), text.withHeight(text.getHeight() * 0.55f), Justification::centredLeft, true);
    g.setColour(findColour(Label::textColourId).withAlpha(alpha * 0.85f));
    g.setFont(smallFont(FONT_SMALL));
    g.drawText(status.summary, text.withTrimmedTop(text.getHeight() * 0.55f), Justification::centredLeft, true);
    if (i + 1 < CARD_COUNT) {
      g.setColour(colourOf(*this, flowLineColourId));
      const float x = r.getRight() + 1.0f, y = r.getCentreY();
      Path arrow;
      arrow.addTriangle(x, y - 4.0f, x, y + 4.0f, x + 5.0f, y);
      g.fillPath(arrow);
    }
  }
}

void EffectsPage::mouseDown(const MouseEvent& e) {
  for (int i = 0; i < CARD_COUNT; ++i) {
    if (_cardBounds[(size_t)i].contains(e.getPosition())) {
      selectBox(BOXES[i]);
      if (onBoxChanged) {
        onBoxChanged(BOXES[i]);
      }
      return;
    }
  }
}

void EffectsPage::visibilityChanged() {
  if (isVisible()) {
    startTimerHz(5);
  } else {
    stopTimer();
  }
}

//==============================================================================
SettingsPage::SettingsPage(PluginProcessor& p, Places& places) {
  setName("SettingsPage");
  const ParamPlace base{Screen::Settings, Box::Count, -1, {}, {}};
  _panels.push_back(makeList(places, base, L("鳴らし方", "Playing"),
                             {{p.voicingParameters.VoicingSwitch, L("鳴らし方", "Voicing"), ""},
                              {p.voicingParameters.StepTime, L("ポルタメント", "Portamento"), "sec"},
                              {p.optionsParameters.PitchStandard, L("チューニング", "Tuning"), "Hz"},
                              {p.optionsParameters.PitchBendRange, L("ベンド幅", "Bend range"), ""}}));
  // ポルタメントの時間は、鳴らし方が PORTAMENTO のときだけ効く
  _panels.back()->setCondition(1, [voicing = p.voicingParameters.VoicingSwitch] {
    return voicing->getIndex() == VOICING_PORTAMENTO;
  });
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    auto& params = *p.layerParameters()[(size_t)layer];
    _panels.push_back(makeList(places, {Screen::Settings, layer == 0 ? Box::Layer1 : Box::Layer2, layer, {}, {}},
                               layerName(layer),
                               {{params.VelocitySense, L("強さで音量", "Velocity"), "%"},
                                {params.CutoffKeytrack, L("鍵盤で明るさ", "Key track"), "%"},
                                {params.CutoffDepth, L("明るさの幅", "Cutoff depth"), "%"},
                                {params.ArpeggioDepth, L("アルペジオ幅", "Arp depth"), "%"},
                                {params.PitchDepth, L("音程の幅", "Pitch depth"), "%"}}));
  }
  for (auto& panel : _panels) {
    panel->setLabelWidth(100);
    panel->setKnobs(true, 5, SETTINGS_KNOB_H);  // 量はつまみで回す（G26）
    addAndMakeVisible(*panel);
  }
  _close.setButtonText(L("閉じる", "Close"));
  _close.onClick = [this] {
    if (onClose) {
      onClose();
    }
  };
  addChildComponent(_close);  // 設定はタブになったので閉じるは出さない（onClose は残す）
}

void SettingsPage::resized() {
  auto area = getLocalBounds().reduced(MARGIN);
  auto top = area.removeFromTop(CARD_TITLE_HEIGHT + SP_S);
  _close.setBounds(top.removeFromRight(72).withSizeKeepingCentre(72, CONTROL_H));
  _title = top;
  area.removeFromTop(SP_S);
  // 鳴らし方を上に横いっぱい、レイヤーは下に左右で並べる（3 つ横並びだとスライダーが細くなりすぎる）
  auto& playing = *_panels.front();
  playing.setBounds(area.removeFromTop(std::min(playing.preferredHeight(), area.getHeight())));
  area.removeFromTop(SP_M);
  const int layers = (int)_panels.size() - 1;
  const int width = (area.getWidth() + SP_M) / std::max(layers, 1);
  for (size_t i = 1; i < _panels.size(); ++i) {
    auto column = area.removeFromLeft(width).withTrimmedRight(i + 1 < _panels.size() ? SP_M : 0);
    _panels[i]->setBounds(column.withHeight(std::min(_panels[i]->preferredHeight(), column.getHeight())));
  }
}

void SettingsPage::paint(Graphics& g) {
  g.setColour(colourOf(*this, panelTitleColourId));
  g.setFont(dotFont(FONT_PAGE));
  g.drawText(screenTitle(Screen::Settings), _title, Justification::centredLeft);
}

}  // namespace sana_gui
