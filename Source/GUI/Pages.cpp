#include "Pages.h"

#include "../DSP/SimpleSteps.h"
#include "../DSP/Waveforms.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
constexpr int MARGIN = SP_S;
constexpr int BAR_HEIGHT = CONTROL_H + 2 * SP_XS;  // レイヤー・ステップ・速さの段
constexpr int TAB_HEIGHT = CONTROL_H + 2 * SP_XS;  // 行のタブの段
constexpr int HINT_HEIGHT = CONTROL_H;  // ヒント（音量の行は右に余韻）
constexpr int LABEL_WIDTH = 84;
constexpr int LAYER_KNOB_H = 84;     // Layer 画面のつまみ（2 枚のパネルとフィルターを縦に入れる）
constexpr int LAYER_SWITCH_W = 68;   // Layer 画面でつまみの左に置くスイッチの幅
constexpr int SETTINGS_KNOB_H = 96;  // Settings 画面のつまみ
constexpr int CARD_TITLE_HEIGHT = 26;
// Effects 画面（E4）: 液晶の流れの列とモニター、筐体の型キーとつまみのくぼみ
constexpr int EFFECT_LCD_PAD = 12;
constexpr int EFFECT_CHAIN_HEIGHT = 30;
constexpr int EFFECT_CHAIN_FONT = 14;
constexpr int EFFECT_MONITOR_FONT = 14;
constexpr int EFFECT_CHIP_PAD = 26;
constexpr int EFFECT_ARROW_WIDTH = 22;
constexpr int EFFECT_SHELL_GAP = 12;
constexpr int EFFECT_CAPTION_HEIGHT = 22;
constexpr int EFFECT_KEY_HEIGHT = 44;
constexpr int EFFECT_TRAY_GAP = 10;
constexpr int EFFECT_KNOB_H = 104;
constexpr int EFFECT_SWITCH_W = 150;
constexpr int LAYER_BUTTON_WIDTH = 40;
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

// 型タイルに描く形（0〜1、1 が上）。行の型は 16 ステップ、波形は 2 周ぶんの折れ線
var tileShape(RowKind kind, int index) {
  Array<var> points;
  if (kind == RowKind::Wave) {
    // 1 周を 32 点。ノイズは決まった乱数の線（金属ノイズは短い周期のくり返し）、打撃は前半ノイズ・後半矩形
    constexpr int N = 32;
    const bool hit = index >= SimpleSteps::waveTileCount();
    const auto shape = hit ? Wave::Shape::NoiseLong : SimpleSteps::waveTileShape(index);
    Random random(7);
    float noise[N];
    for (auto& v : noise) {
      v = random.nextFloat();
    }
    Waveforms waves;
    waves.setSampleRate(48000.0);
    const float delta = MathConstants<float>::twoPi / (float)N;
    for (int i = 0; i < N; ++i) {
      if (hit && i >= N / 2) {
        points.add((i - N / 2) % 8 < 4 ? 0.9f : 0.1f);
      } else if (shape == Wave::Shape::NoiseLong) {
        points.add(noise[i]);
      } else if (shape == Wave::Shape::NoiseShort) {
        points.add(noise[i % 5]);
      } else {
        const float v = jlimit(-1.0f, 1.0f, waves.render(Wave::Slot::builtin(shape), delta * (float)i, delta));
        points.add((v + 1.0f) * 0.5f);
      }
    }
    return points;
  }
  const auto row = SimpleSteps::makeTile(kind, index, 16);
  const int n = row.isEmpty() ? 16 : (int)row.steps.size();
  int lo = 0, hi = 0;
  for (int v : row.steps) {
    lo = std::min(lo, v);
    hi = std::max(hi, v);
  }
  for (int i = 0; i < n; ++i) {
    const int v = row.isEmpty() ? 0 : row.steps[(size_t)i];
    float y = 0.5f;
    if (kind == RowKind::Volume) {
      y = (float)v / 15.0f;
    } else if (kind == RowKind::Pitch) {
      y = 0.5f + 0.5f * (float)v / (float)std::max({100, hi, -lo});
    } else if (hi > lo) {
      y = (float)(v - lo) / (float)(hi - lo);
    }
    points.add(y);
  }
  return points;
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
  // E4: 見出し ◂ 値 ▸（枠なし。◂ ▸ は十字キーと同じ三角）
  _caption.setColour(Label::textColourId, Colours::transparentBlack);
  for (auto* b : {&_minus, &_plus}) {
    setButtonRole(*b, ButtonRole::Dpad);
  }
  addAndMakeVisible(_caption);
  addAndMakeVisible(_value);
  addAndMakeVisible(_minus);
  addAndMakeVisible(_plus);
}

void Stepper::setText(const String& text) { _value.setText(text, dontSendNotification); }

void Stepper::paint(Graphics&) {}

void Stepper::lookAndFeelChanged() {
  // 見出しは液晶の少し暗い光（E4 の lbl）
  _caption.setColour(Label::textColourId, colourOf(*this, lightColourId).withMultipliedAlpha(0.85f));
}

int Stepper::captionWidth() const {
  return (int)std::ceil(GlyphArrangement::getStringWidth(_caption.getFont(), _caption.getText())) + SP_M;
}

void Stepper::resized() {
  auto area = getLocalBounds().reduced(SP_XS);
  const int button = ARROW_WIDTH;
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
      _release(L("余韻", "Release")),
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
  for (auto* b : {&_loop, &_once}) {
    b->getProperties().set(FLAT_PROPERTY, true);
  }
  for (auto& b : _rowButtons) {
    b.getProperties().set(FLAT_PROPERTY, true);
  }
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
  _steps.minus().setTooltip(L("この行のステップを減らす", "Fewer steps in this row"));
  _steps.plus().setTooltip(L("この行のステップを増やす", "More steps in this row"));
  _speed.onStep = [this](int dir) { changeSpeed(dir); };
  _speed.minus().setTooltip(L("この行をゆっくり", "Slower row"));
  _speed.plus().setTooltip(L("この行を速く", "Faster row"));
  addAndMakeVisible(_steps);
  addAndMakeVisible(_speed);
  _release.onStep = [this](int dir) { changeRelease(dir); };
  _release.minus().setTooltip(L("離した後の余韻を短く", "Shorter tail after release"));
  _release.plus().setTooltip(L("離した後の余韻を長く", "Longer tail after release"));
  addAndMakeVisible(_release);
  for (int l = 0; l < Patch::LAYER_COUNT; ++l) {
    places.add(p.layerParameters()[(size_t)l]->Release, {Screen::Wave, Box::Count, l, L("音量", "Volume"), L("余韻", "Release")});
  }

  _bars.onEdit = [this](int step, int value, bool first) { editStep(step, value, first); };
  _bars.onStepClick = [this](int step, Rectangle<int> cell) { showShapeMenu(step, cell); };
  _bars.onStepWheel = [this](int step, int dir) { cycleStepShape(step, dir); };
  _bars.onRelease = [this](int step, bool first) { setReleaseStep(step, first); };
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
  if (onRowChanged) {
    onRowChanged();
  }
}

String WavePage::currentRowTitle() const { return rowTitle(_row); }

int WavePage::length() const {
  const auto& row = _data.layers[(size_t)_layer].table.row(_row);
  return row.isEmpty() ? SimpleSteps::defaultsFor(_row).steps : (int)row.steps.size();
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
  _release.setVisible(_row == RowKind::Volume);
  _once.setEnabled(!empty);

  // この行のステップ数と速さ（空の行は、型を置く・描くときに使う既定を薄く出す）
  _steps.setText(String(length()));
  _steps.setEnabled(!empty);
  _speed.setEnabled(!empty);
  refreshSpeed();
  refreshRelease();
  repaint(_hint);
}

void WavePage::refreshTiles(const Patch::Layer& layer) {
  const bool wave = _row == RowKind::Wave;
  if ((int)_row != _tileKind) {
    _tileKind = (int)_row;
    StringArray names;
    for (const auto& tile : wave ? SimpleSteps::waveTiles() : SimpleSteps::tilesFor(_row)) {
      names.add(L(tile.ja, tile.en));
    }
    _tiles.setTitle(wave ? L("全部のマスをこの形に", "Set every step to") : L("型", "Pattern"));
    _tiles.setTiles(names, names);
    // 字の代わりに形だけを描く（名前はツールチップ）
    for (int i = 0; i < _tiles.tileCount(); ++i) {
      auto& props = _tiles.tile(i).getProperties();
      props.set(TILE_SHAPE_PROPERTY, tileShape(_row, i));
      props.set(TILE_LINE_PROPERTY, wave);
    }
  }
  _tiles.setCurrent(wave ? SimpleSteps::matchWaveTile(layer) : SimpleSteps::matchTile(_row, layer.table.row(_row)));
}

void WavePage::refreshSpeed() {
  const auto& row = _data.layers[(size_t)_layer].table.row(_row);
  if (!row.isEmpty() && row.length.tempoSync) {
    _speed.setText("1/" + String(row.length.division));  // テンポに合わせる行は 1 小節の何分か
    return;
  }
  const int sps = row.isEmpty() ? SimpleSteps::defaultsFor(_row).stepsPerSecond : SimpleSteps::stepsPerSecond(row);
  _speed.setText(String(sps) + L(" 歩/秒", " steps/s"));
}

namespace {
// 余韻（ms）の段。◂ ▸ で 1 段ずつ動く
constexpr std::array<float, 11> RELEASE_STEPS{0.0f, 50.0f, 100.0f, 200.0f, 300.0f, 500.0f, 800.0f, 1200.0f, 2000.0f, 3000.0f, 5000.0f};
}  // namespace

void WavePage::refreshRelease() {
  const int ms = roundToInt(_processor.layerParameters()[(size_t)_layer]->Release->get());
  // 幅が狭いので 1 秒からは秒で出す（300ms / 1.2s）
  _release.setText(ms <= 0 ? String(L("なし", "Off")) : ms < 1000 ? String(ms) + "ms" : String((double)ms / 1000.0, 1) + "s");
}

void WavePage::changeRelease(int dir) {
  auto* param = _processor.layerParameters()[(size_t)_layer]->Release;
  const float now = param->get();
  float next = now;
  if (dir > 0) {
    for (const auto v : RELEASE_STEPS) {
      if (v > now + 0.5f) {
        next = v;
        break;
      }
    }
  } else {
    for (auto it = RELEASE_STEPS.rbegin(); it != RELEASE_STEPS.rend(); ++it) {
      if (*it < now - 0.5f) {
        next = *it;
        break;
      }
    }
  }
  next = param->getNormalisableRange().snapToLegalValue(next);
  if (exactlyEqual(next, now)) {
    return;
  }
  setParameter(param, next);
  refreshRelease();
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
    const bool wasEmpty = layer.table.row(_row).isEmpty();
    SimpleSteps::applyWaveTile(layer, index, length());
    if (wasEmpty) {
      SimpleSteps::applyDefaultSpeed(layer.table.rows[(size_t)_row], _row);
    }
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
    const bool wasEmpty = row.isEmpty();
    const auto timing = row.length;
    row = SimpleSteps::makeTile(_row, index, length());
    row.length = timing;  // 今の速さのまま。空の行からなら行の既定の速さ
    if (wasEmpty) {
      SimpleSteps::applyDefaultSpeed(row, _row);
    }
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
  auto& table = data.layers[(size_t)_layer].table;
  auto& row = table.rows[(size_t)_row];
  if (row.isEmpty()) {
    return;  // 空の行は型を置くか描いてから
  }
  // 見えている行だけを 1 段動かす（ほかの行はそのまま）
  const int current = (int)row.steps.size();
  const int next = SimpleSteps::nextStepCount(current, dir);
  if (next == current) {
    return;
  }
  SimpleSteps::setRowStepCount(row, _row, next);
  _patch.beginTransaction("Steps: " + String(next));
  _patch.setLayerTable(_layer, table);
  status(L("ステップ = ", "Steps = ") + String(next));
  refreshFromPatch();
}

void WavePage::changeSpeed(int dir) {
  auto data = _patch.snapshot();
  auto& table = data.layers[(size_t)_layer].table;
  auto& row = table.rows[(size_t)_row];
  if (row.isEmpty() || !SimpleSteps::stepRowSpeed(row, dir)) {
    return;
  }
  _patch.beginTransaction("Step speed");
  _patch.setLayerTable(_layer, table);
  refreshFromPatch();
  status(L("速さ = ", "Speed = ") + _speed.text());
}

void WavePage::editStep(int step, int value, bool first) {
  auto data = _patch.snapshot();
  auto& layer = data.layers[(size_t)_layer];
  auto& row = layer.table.rows[(size_t)_row];
  const int n = length();
  const bool wasEmpty = row.isEmpty();
  if (_row == RowKind::Wave) {
    if (!SimpleSteps::paintWave(layer, step, SimpleSteps::waveTileShape(_brush), n)) {
      status(L("1 つのレイヤーで使える形は 4 種類までですわ", "Up to 4 shapes per layer"));
      return;
    }
    if (wasEmpty) {
      SimpleSteps::applyDefaultSpeed(row, _row);
    }
    if (first) {
      _patch.beginTransaction("Paint wave");
    }
    _patch.setLayerTable(_layer, layer.table);
    _patch.setLayerPalette(_layer, layer.palette);
    status(L("ステップ ", "Step ") + String(step + 1));
    return;
  }
  if (wasEmpty) {
    StepEdit::setLength(row, _row, n);
    SimpleSteps::applyDefaultSpeed(row, _row);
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

void WavePage::setReleaseStep(int step, bool first) {
  auto data = _patch.snapshot();
  auto& row = data.layers[(size_t)_layer].table.rows[(size_t)_row];
  if (_row != RowKind::Volume || row.isEmpty()) {
    return;
  }
  SimpleSteps::setRelease(row, _row, step);
  if (first) {
    _patch.beginTransaction("Release point");
  }
  _patch.setLayerTable(_layer, data.layers[(size_t)_layer].table);
  const int now = SimpleSteps::releaseStep(row);
  status(now >= 0 ? L("離すと ", "Release from step ") + String(now + 1) + L(" から先へ", "") : L("離す位置なし", "No release point"));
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
      const int width = std::min(SP_XS * 2 + s.captionWidth() + Stepper::ARROW_WIDTH * 2 + valueWidth, maxWidth);
      s.setBounds(top.removeFromLeft(std::min(width, top.getWidth())));
    };
    group(_steps, 30, top.getWidth() / 2);
    top.removeFromLeft(SP_L);
    group(_speed, 84, top.getWidth());
  }
  area.removeFromTop(SP_S);
  {
    auto tabs = area.removeFromTop(TAB_HEIGHT);
    _once.setBounds(tabs.removeFromRight(72).reduced(SP_XS));
    _loop.setBounds(tabs.removeFromRight(72).reduced(SP_XS));
    tabs.removeFromRight(SP_L);
    // タブは字の幅に合わせる（▸ と左右の余白のぶん足す。入らなければ等分）
    constexpr int TAB_PAD = 9 + SP_L + SP_XS * 2;
    const int share = tabs.getWidth() / SimpleSteps::ROW_TAB_COUNT;
    for (auto& button : _rowButtons) {
      const int fit = (int)std::ceil(GlyphArrangement::getStringWidth(dotFont(FONT_DOT), button.getButtonText())) + TAB_PAD;
      button.setBounds(tabs.removeFromLeft(std::min(fit, share)).reduced(SP_XS));
    }
  }
  _tiles.setBounds(area.removeFromBottom(TileStrip::STRIP_HEIGHT + SP_S).withTrimmedTop(SP_S));
  _hint = area.removeFromBottom(HINT_HEIGHT);
  {
    // 余韻は音量の行のときだけ、ヒントの右に出す（「300ms」が入る幅）
    const int releaseWidth = SP_XS * 2 + _release.captionWidth() + Stepper::ARROW_WIDTH * 2 + 44;
    _release.setBounds(_hint.removeFromRight(std::min(releaseWidth, _hint.getWidth() / 2)));
    _hint.removeFromRight(SP_S);
  }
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
  g.setColour(colourOf(*this, lightColourId).withMultipliedAlpha(0.85f));
  g.setFont(dotFont(12.0f));
  const auto hint = _row == RowKind::Wave
                        ? L("マスを押す = 形を選ぶ・ホイール = 形を順に・なぞる = 同じ形で塗る", "Click a step to pick its shape, scroll to cycle, drag to paint")
                    : _row == RowKind::Volume
                        ? L("棒をなぞる = 値・番号を押す = 離した後に進む位置", "Drag the bars; click a step number to set the release point")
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
  const int count = row.isEmpty() ? SimpleSteps::DEFAULT_STEPS : (int)row.steps.size();
  if (first) {
    _patch.beginTransaction("Brightness");
  }
  SimpleSteps::setBrightness(row, value, count);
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

// モニターの見出しの英字（CIRCUIT MONITOR）
static const char* boxCode(Box box) {
  switch (box) {
    case Box::Chorus: return "CHORUS";
    case Box::Echo: return "ECHO";
    case Box::Reverb: return "REVERB";
    case Box::Out: return "OUT";
    case Box::Layer1: return "L1";
    case Box::Layer2: return "L2";
    case Box::Mixer: return "MIXER";
    case Box::Circuit:
    case Box::Count: break;
  }
  return "CIRCUIT";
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
      // エフェクトの量は筐体のくぼみのつまみで回す（G24 / E4）
      panel->getProperties().set(TRAY_PROPERTY, L("のつまみ", " knobs"));  // 見出しの後ろに付ける字
      panel->setKnobs(true, box == Box::Circuit ? 6 : box == Box::Chorus ? 5 : 3, EFFECT_KNOB_H, EFFECT_SWITCH_W);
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

void EffectsPage::setScreenArea(Rectangle<int> lcd, int shellTop) {
  _placed = true;
  _lcd = lcd;
  _shellTop = shellTop;
  resized();
  repaint();
}

void EffectsPage::setShellLookAndFeel(LookAndFeel* shell) {
  for (int i = 0; i < CARD_COUNT; ++i) {
    if (_types[(size_t)i] != nullptr) {
      _types[(size_t)i]->setLookAndFeel(shell);
    }
    for (auto& panel : _panels[(size_t)i]) {
      panel->setLookAndFeel(shell);
    }
  }
}

void EffectsPage::resized() {
  if (!_placed) {
    // 置き場所を渡されていない（テスト）: 上を液晶、下を筐体とみなす
    _lcd = getLocalBounds().removeFromTop(std::min(LCD_HEIGHT, getHeight() / 2));
    _shellTop = _lcd.getBottom() + EFFECT_SHELL_GAP;
  }
  auto screen = _lcd.reduced(EFFECT_LCD_PAD, EFFECT_LCD_PAD / 2);
  _cards = screen.removeFromTop(EFFECT_CHAIN_HEIGHT);
  {
    // 流れの列: 名前の幅 + 矢印。選んでいる箱は光る札
    auto cards = _cards;
    const auto font = dotFont(EFFECT_CHAIN_FONT);
    for (int i = 0; i < CARD_COUNT; ++i) {
      const int width = (int)std::ceil(GlyphArrangement::getStringWidth(font, boxTitle(BOXES[i]))) + EFFECT_CHIP_PAD;
      _cardBounds[(size_t)i] = cards.removeFromLeft(std::min(width, cards.getWidth())).reduced(0, SP_XS);
      cards.removeFromLeft(EFFECT_ARROW_WIDTH);
    }
  }
  screen.removeFromTop(SP_S);
  _monitor = screen;

  auto shell = getLocalBounds().withTop(_shellTop);
  const int i = indexOf(_box);
  if (auto* types = _types[(size_t)i].get()) {
    _typeCaption = shell.removeFromTop(EFFECT_CAPTION_HEIGHT);
    types->setBounds(shell.removeFromTop(EFFECT_KEY_HEIGHT));
    shell.removeFromTop(EFFECT_TRAY_GAP);
  } else {
    _typeCaption = {};
  }
  for (auto& panel : _panels[(size_t)i]) {
    panel->setBounds(shell);
  }
}

String EffectsPage::monitorText() const {
  if (_box == Box::Circuit) {
    // E4: 「NES 16bit 48.0kHz」
    auto& c = _processor.circuitParameters;
    const float rate = (float)c.Rate->get();
    return c.Model->getCurrentChoiceName() + " " + String(roundToInt((float)c.Bits->get())) + "bit " +
           String(rate / 1000.0f, 1) + "kHz";
  }
  return boxStatus(_processor, _box).summary;
}

void EffectsPage::paintMonitor(Graphics& g, Rectangle<float> area) {
  const auto light = colourOf(*this, lightColourId);
  const bool active = boxStatus(_processor, _box).active;
  auto wave = area.removeFromLeft(area.getWidth() * 0.55f).reduced(0.0f, area.getHeight() * 0.18f);
  // 真ん中の点線（0 の線）
  g.setColour(colourOf(*this, lightFaintColourId));
  for (float x = wave.getX(); x < wave.getRight(); x += 6.0f) {
    g.fillRect(x, wave.getCentreY(), 3.0f, 1.0f);
  }
  Path path;
  const float top = wave.getY(), bottom = wave.getBottom(), mid = wave.getCentreY();
  const float w = wave.getWidth();
  switch (_box) {
    case Box::Chorus:
      // ずれた 2 本の波
      for (int copy = 0; copy < 2; ++copy) {
        Path line;
        for (int k = 0; k <= 64; ++k) {
          const float t = (float)k / 64.0f;
          const float y = mid - std::sin(t * MathConstants<float>::twoPi * 3.0f + (float)copy * 0.9f) * (bottom - top) * 0.4f;
          k == 0 ? line.startNewSubPath(wave.getX() + t * w, y) : line.lineTo(wave.getX() + t * w, y);
        }
        path.addPath(line);
      }
      break;
    case Box::Echo:
      // 小さくなっていく山
      for (int k = 0; k < 5; ++k) {
        const float x = wave.getX() + w * (0.04f + 0.19f * (float)k);
        const float h = (bottom - top) * 0.5f * std::pow(0.62f, (float)k);
        path.startNewSubPath(x, mid);
        path.lineTo(x, mid - h);
        path.lineTo(x + w * 0.06f, mid - h);
        path.lineTo(x + w * 0.06f, mid);
      }
      break;
    case Box::Reverb: {
      // 鳴った後に響きが尾を引く
      Random random(7);
      path.startNewSubPath(wave.getX(), mid);
      for (int k = 0; k <= 96; ++k) {
        const float t = (float)k / 96.0f;
        const float envelope = t < 0.08f ? t / 0.08f : std::exp(-(t - 0.08f) * 4.0f);
        path.lineTo(wave.getX() + t * w, mid + (random.nextFloat() * 2.0f - 1.0f) * envelope * (bottom - top) * 0.5f);
      }
      break;
    }
    case Box::Circuit:
    case Box::Out:
    case Box::Layer1:
    case Box::Layer2:
    case Box::Mixer:
    case Box::Count: {
      // 矩形波（回路は E4 の CIRCUIT MONITOR）
      const float period = w / 5.0f;
      path.startNewSubPath(wave.getX(), mid);
      for (int k = 0; k < 5; ++k) {
        const float x = wave.getX() + period * (float)k + period * 0.04f;
        path.lineTo(x, mid);
        path.lineTo(x, top);
        path.lineTo(x + period * 0.5f, top);
        path.lineTo(x + period * 0.5f, bottom);
        path.lineTo(x + period * 0.96f, bottom);
        path.lineTo(x + period * 0.96f, mid);
      }
      path.lineTo(wave.getRight(), mid);
      break;
    }
  }
  const auto colour = light.withMultipliedAlpha(active ? 1.0f : DISABLED_ALPHA);
  g.setColour(colour.withMultipliedAlpha(0.25f));
  g.strokePath(path, PathStrokeType(5.0f, PathStrokeType::mitered, PathStrokeType::square));
  g.setColour(colour);
  g.strokePath(path, PathStrokeType(2.0f, PathStrokeType::mitered, PathStrokeType::square));

  // 右: 「CIRCUIT MONITOR」と今の値
  auto text = area.reduced((float)SP_L, 0.0f).withSizeKeepingCentre(area.getWidth() - (float)SP_L * 2.0f, 40.0f);
  g.setFont(dotFont(EFFECT_MONITOR_FONT));
  g.setColour(colourOf(*this, lightColourId).withMultipliedAlpha(0.75f));
  g.drawFittedText(String(boxCode(_box)) + " MONITOR", text.removeFromTop(20.0f).toNearestInt(), Justification::centredLeft, 1);
  g.setColour(colourOf(*this, lightTextColourId));
  g.drawFittedText(monitorText(), text.toNearestInt(), Justification::centredLeft, 1, 0.7f);
}

void EffectsPage::paint(Graphics& g) {
  const auto font = dotFont(EFFECT_CHAIN_FONT);
  const auto light = colourOf(*this, lightColourId);
  for (int i = 0; i < CARD_COUNT; ++i) {
    const auto box = BOXES[i];
    const auto r = _cardBounds[(size_t)i].toFloat();
    const bool selected = box == _box;
    const float alpha = boxStatus(_processor, box).active ? 1.0f : 0.7f;
    g.setFont(font);
    if (selected) {
      // 選んでいる箱: 光る札に ▸ と名前を抜く
      g.setColour(light);
      g.fillRoundedRectangle(r, 2.0f);
      const auto ink = colourOf(*this, lcdColourId);
      console::drawPlayMark(g, {r.getX() + 7.0f, r.getCentreY()}, 7.0f, ink);
      g.setColour(ink);
      g.drawText(boxTitle(box), r.withTrimmedLeft(16.0f), Justification::centredLeft, false);
    } else {
      g.setColour(light.withMultipliedAlpha(alpha * 0.8f));
      g.drawText(boxTitle(box), r, Justification::centred, false);
    }
    if (i + 1 < CARD_COUNT) {
      g.setColour(light.withMultipliedAlpha(0.8f));
      g.drawText(String::fromUTF8("\xe2\x86\x92"), Rectangle<float>(r.getRight(), r.getY(), (float)EFFECT_ARROW_WIDTH, r.getHeight()),
                 Justification::centred, false);
    }
  }
  // 列の下の点線、その下にモニター
  g.setColour(colourOf(*this, lightFaintColourId));
  for (int x = _cards.getX(); x < _cards.getRight(); x += 6) {
    g.fillRect((float)x, (float)_cards.getBottom() + 2.0f, 3.0f, 1.0f);
  }
  paintMonitor(g, _monitor.toFloat());

  // 筐体に印刷した「回路のタイプ：NES」
  if (!_typeCaption.isEmpty()) {
    if (auto* types = _types[(size_t)indexOf(_box)].get()) {
      const auto caption = types->caption();
      const int colon = caption.indexOf(": ");
      const auto value = colon >= 0 ? caption.substring(colon + 2) : caption;
      g.setColour(colourOf(*this, silkColourId));
      g.setFont(shellFont(13.0f));
      g.drawText(boxTitle(_box) + L("のタイプ：", " type: ") + value, _typeCaption.withTrimmedLeft(SP_XS),
                 Justification::centredLeft, true);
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
                              {p.optionsParameters.PitchBendRange, L("ベンド幅", "Bend range"), ""},
                              // 行ごとの速さ（「波形をつくる」）に全部まとめて掛ける倍率
                              {p.voicingParameters.StepSpeed, L("全体の速さ", "Step speed"), "%"}}));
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
