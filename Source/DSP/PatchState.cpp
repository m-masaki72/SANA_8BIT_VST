#include "PatchState.h"

#include "StepTableState.h"

namespace Patch {

namespace {
const juce::Identifier PATCH_TYPE("PATCH");
const juce::Identifier LAYER_TYPE("LAYER");
const juce::Identifier INDEX("index");
const juce::Identifier DC_BLOCK("dcBlock");

juce::ValueTree layerToValueTree(const Layer& layer, int index) {
  juce::ValueTree tree(LAYER_TYPE);
  tree.setProperty(INDEX, index, nullptr);
  tree.setProperty(DC_BLOCK, layer.dcBlock, nullptr);
  tree.appendChild(StepTable::toValueTree(layer.table), nullptr);
  tree.appendChild(Wave::toValueTree(layer.palette), nullptr);
  return tree;
}
}  // namespace

const juce::Identifier& patchType() { return PATCH_TYPE; }

juce::ValueTree toValueTree(const Data& data) {
  juce::ValueTree tree(PATCH_TYPE);
  for (int i = 0; i < LAYER_COUNT; ++i) {
    tree.appendChild(layerToValueTree(data.layers[(size_t)i], i), nullptr);
  }
  return tree;
}

Data fromValueTree(const juce::ValueTree& tree) {
  Data data;
  if (!tree.hasType(PATCH_TYPE)) {
    return data;
  }
  for (const auto& child : tree) {
    if (!child.hasType(LAYER_TYPE)) {
      continue;
    }
    const int index = child.getProperty(INDEX, -1);
    if (index < 0 || index >= LAYER_COUNT) {
      continue;
    }
    auto& layer = data.layers[(size_t)index];
    layer.table = StepTable::fromValueTree(child.getChildWithName(StepTable::tableType()));
    layer.palette = Wave::fromValueTree(child.getChildWithName(Wave::paletteType()));
    layer.dcBlock = (bool)child.getProperty(DC_BLOCK, false);
  }
  return data;
}

//==============================================================================
namespace {
thread_local int applyingDepth = 0;
}  // namespace

ParameterAction::ParameterAction(juce::RangedAudioParameter& parameter, float newNormalisedValue)
    : _parameter(parameter),
      _oldValue(parameter.getValue()),
      _newValue(juce::jlimit(0.0f, 1.0f, newNormalisedValue)) {}

ParameterAction::ParameterAction(juce::RangedAudioParameter& parameter, float oldNormalisedValue,
                                 float newNormalisedValue)
    : _parameter(parameter),
      _oldValue(juce::jlimit(0.0f, 1.0f, oldNormalisedValue)),
      _newValue(juce::jlimit(0.0f, 1.0f, newNormalisedValue)),
      _alreadySet(true) {}

bool ParameterAction::applying() { return applyingDepth > 0; }

bool ParameterAction::perform() {
  if (std::exchange(_alreadySet, false)) {
    return true;  // 値はもう入っている（Redo のときは書く）
  }
  set(_newValue);
  return true;
}

bool ParameterAction::undo() {
  set(_oldValue);
  return true;
}

void ParameterAction::set(float normalisedValue) {
  const juce::ScopedValueSetter<int> applyingNow(applyingDepth, applyingDepth + 1);
  _parameter.beginChangeGesture();
  _parameter.setValueNotifyingHost(normalisedValue);
  _parameter.endChangeGesture();
}

//==============================================================================
State::State() : _tree(toValueTree(Data())) { _tree.addListener(this); }

State::~State() { _tree.removeListener(this); }

void State::load(const juce::ValueTree& tree) {
  // 正規化（壊れた値を直し、レイヤーを揃える）してから中身を差し替える。_tree 自体は同じものを使い続ける
  const auto normalized = toValueTree(fromValueTree(tree));
  _publishing = false;
  _tree.copyPropertiesAndChildrenFrom(normalized, nullptr);
  _publishing = true;
  _undo.clearUndoHistory();
  publish();
}

void State::beginTransaction(const juce::String& name) { _undo.beginNewTransaction(name); }

juce::ValueTree State::layerChild(int layer, const juce::Identifier& type) {
  jassert(layer >= 0 && layer < LAYER_COUNT);
  return _tree.getChild(juce::jlimit(0, LAYER_COUNT - 1, layer)).getChildWithName(type);
}

void State::setLayerTable(int layer, const StepTable::Table& table) {
  _publishing = false;
  layerChild(layer, StepTable::tableType()).copyPropertiesAndChildrenFrom(StepTable::toValueTree(table), &_undo);
  _publishing = true;
  publish();
}

void State::setLayerPalette(int layer, const Wave::Palette& palette) {
  _publishing = false;
  layerChild(layer, Wave::paletteType()).copyPropertiesAndChildrenFrom(Wave::toValueTree(palette), &_undo);
  _publishing = true;
  publish();
}

void State::setAll(const Data& data) {
  _publishing = false;
  _tree.copyPropertiesAndChildrenFrom(toValueTree(data), &_undo);
  _publishing = true;
  publish();
}

void State::preview(const Data& data) {
  _publishing = false;
  _tree.copyPropertiesAndChildrenFrom(toValueTree(data), nullptr);
  _publishing = true;
  publish();
}

void State::setParameter(juce::RangedAudioParameter& parameter, float normalisedValue) {
  _undo.perform(new ParameterAction(parameter, normalisedValue));
}

void State::recordParameter(juce::RangedAudioParameter& parameter, float oldNormalisedValue) {
  const float now = parameter.getValue();
  if (juce::exactlyEqual(now, oldNormalisedValue)) {
    return;
  }
  _undo.beginNewTransaction(parameter.getName(64));
  _undo.perform(new ParameterAction(parameter, oldNormalisedValue, now));
}

bool State::undo() {
  _publishing = false;
  const bool done = _undo.undo();
  _publishing = true;
  publish();
  return done;
}

bool State::redo() {
  _publishing = false;
  const bool done = _undo.redo();
  _publishing = true;
  publish();
  return done;
}

//==============================================================================
GestureUndo::GestureUndo(State& state, const juce::Array<juce::AudioProcessorParameter*>& parameters)
    : _state(state), _parameters(parameters), _startValues((size_t)parameters.size(), -1.0f) {
  for (auto* p : _parameters) {
    p->addListener(this);
  }
}

GestureUndo::~GestureUndo() {
  for (auto* p : _parameters) {
    p->removeListener(this);
  }
}

void GestureUndo::parameterGestureChanged(int parameterIndex, bool gestureIsStarting) {
  if (ParameterAction::applying() || !juce::MessageManager::existsAndIsCurrentThread() || parameterIndex < 0 ||
      parameterIndex >= _parameters.size()) {
    return;
  }
  auto* param = dynamic_cast<juce::RangedAudioParameter*>(_parameters[parameterIndex]);
  if (param == nullptr) {
    return;
  }
  auto& start = _startValues[(size_t)parameterIndex];
  if (gestureIsStarting) {
    start = param->getValue();
  } else if (start >= 0.0f) {
    const float old = start;
    start = -1.0f;
    _state.recordParameter(*param, old);
  }
}

void State::publish() {
  if (_publishing) {
    publishDirect(fromValueTree(_tree));
  }
}

void State::publishDirect(const Data& data) {
  const juce::ScopedLock sl(_publishedLock);
  _published = data;
  _handoff.publish(std::make_unique<Data>(data));
}

Data State::published() const {
  const juce::ScopedLock sl(_publishedLock);
  return _published;
}

}  // namespace Patch
