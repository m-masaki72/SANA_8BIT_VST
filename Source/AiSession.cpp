#include "AiSession.h"

#include <map>

#include "PluginProcessor.h"

namespace {
const char* const ROW_NAMES[StepTable::ROW_COUNT] = {"Volume", "Arpeggio", "Pitch", "Wave", "Cutoff"};
const int STEPS_SHOWN = 12;

juce::String layerName(int layer) { return "L" + juce::String(layer + 1); }

bool sameRow(const StepTable::Row& a, const StepTable::Row& b) {
  return a.steps == b.steps && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd &&
         a.releasePoint == b.releasePoint && a.interpolation == b.interpolation && a.mode == b.mode &&
         a.length.tempoSync == b.length.tempoSync && juce::exactlyEqual(a.length.ms, b.length.ms) &&
         a.length.division == b.length.division;
}

juce::String rowText(const StepTable::Row& row, StepTable::RowKind kind) {
  if (row.isEmpty()) {
    return "(empty)";
  }
  juce::StringArray values;
  for (int i = 0; i < juce::jmin(row.lastIndex() + 1, STEPS_SHOWN); ++i) {
    const int v = row.at(i);
    values.add(kind == StepTable::RowKind::Wave ? juce::String::charToString((juce::juce_wchar)('A' + v))
                                                : juce::String(v));
  }
  auto text = values.joinIntoString(" ");
  if (row.lastIndex() + 1 > STEPS_SHOWN) {
    text << " ... (" << (row.lastIndex() + 1) << " steps)";
  }
  if (row.loopStart >= 0) {
    text << " loop " << row.loopStart << "-" << row.loopEnd;
  }
  return text;
}

juce::String slotText(const Wave::Slot& slot) { return Wave::shapeName(slot.shape); }

// パラメータ ID → 区分（対応表から）
int sectionOf(const juce::String& paramId) {
  static const auto table = [] {
    std::map<juce::String, int> map;
    for (const auto& key : PresetFormat::keys()) {
      const juce::String section(key.section);
      const bool perLayer = section == "osc" || section == "mixer";
      const int sec = section == "osc"                ? AiSession::SECTION_OSCILLATOR
                      : section.startsWith("effects") ? AiSession::SECTION_EFFECTS
                                                      : AiSession::SECTION_LAYERS;
      for (int layer = 0; layer < (perLayer ? Patch::LAYER_COUNT : 1); ++layer) {
        map[PresetFormat::paramIdFor(key, layer)] = sec;
      }
    }
    return map;
  }();
  const auto found = table.find(paramId);
  return found == table.end() ? AiSession::SECTION_LAYERS : found->second;
}

juce::String valueText(const juce::RangedAudioParameter& param, float value) {
  auto text = param.getText(value, 32);
  const auto label = param.getLabel();
  if (label.isNotEmpty()) {
    text << " " << label;
  }
  return text;
}
}  // namespace

juce::String AiSession::sectionName(int section) {
  switch (section) {
    case SECTION_OSCILLATOR:
      return "Oscillator";
    case SECTION_EFFECTS:
      return "Effects";
    default:
      return "Layer";
  }
}

juce::String AiSession::Proposal::previewText() const {
  juce::String text;
  for (int section = 0; section < SECTION_COUNT; ++section) {
    if (!hasChanges(section)) {
      continue;
    }
    text << "[" << sectionName(section) << "]\n";
    for (const auto& line : changes[(size_t)section]) {
      text << "  " << line << "\n";
    }
  }
  if (text.isEmpty()) {
    text << "(no change)\n";
  }
  if (!result.rejected.isEmpty()) {
    text << "[Ignored]\n";
    for (const auto& line : result.rejected) {
      text << "  " << line << "\n";
    }
  }
  return text.trimEnd();
}

AiSession::AiSession(PluginProcessor& processor) : _processor(processor) {}

AiSession::~AiSession() { discard(); }

int AiSession::Proposal::changeCount() const {
  int count = 0;
  for (const auto& lines : changes) {
    count += lines.size();
  }
  return count;
}

AiSession::Proposal AiSession::describe(PresetFormat::Result result) const {
  Proposal proposal;
  for (int layer = 0; layer < Patch::LAYER_COUNT; ++layer) {
    const auto& before = _originalPatch.layers[(size_t)layer];
    const auto& after = result.patch.layers[(size_t)layer];
    auto& lines = proposal.changes[SECTION_OSCILLATOR];
    for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
      const auto kind = (StepTable::RowKind)i;
      if (!sameRow(before.table.row(kind), after.table.row(kind))) {
        proposal.rows.emplace_back(layer, kind);
        lines.add(layerName(layer) + " " + ROW_NAMES[i] + ": " + rowText(before.table.row(kind), kind) + " -> " +
                  rowText(after.table.row(kind), kind));
      }
    }
    for (int slot = 0; slot < Wave::PALETTE_SIZE; ++slot) {
      const auto& a = before.palette.slots[(size_t)slot];
      const auto& b = after.palette.slots[(size_t)slot];
      if (a != b) {
        lines.add(layerName(layer) + " Wave " + juce::String::charToString((juce::juce_wchar)('A' + slot)) + ": " +
                  slotText(a) + " -> " + slotText(b));
      }
    }
  }
  for (const auto& [param, value] : result.params) {
    const float before = param->getValue();
    if (juce::exactlyEqual(before, value) || valueText(*param, before) == valueText(*param, value)) {
      continue;
    }
    proposal.changes[(size_t)sectionOf(param->getParameterID())].add(
        param->getName(64) + ": " + valueText(*param, before) + " -> " + valueText(*param, value));
  }
  proposal.result = std::move(result);
  return proposal;
}

juce::String AiSession::loadText(const juce::String& text, int scope) {
  juce::var json;
  const auto parsed = juce::JSON::parse(text.trim(), json);
  if (parsed.failed()) {
    return "Not JSON: " + parsed.getErrorMessage();
  }
  return load(json, scope);
}

juce::String AiSession::load(const juce::var& json, int scope) {
  juce::String problem;
  _droppedUnchanged = 0;
  const auto items = PresetFormat::proposals(json, problem);
  if (items.isEmpty()) {
    return problem.isNotEmpty() ? problem : juce::String("No proposals in the JSON.");
  }
  discard();

  _originalPatch = _processor.getPatch().snapshot();
  _originalParams.clear();
  for (auto* param : _processor.getParameters()) {
    _originalParams.emplace_back(param, param->getValue());
  }

  PresetFormat::Options options;
  options.ai = true;
  options.scope = scope;
  for (const auto& item : items) {
    auto result = _processor.decodePreset(item, options);
    if (result.ok) {
      auto proposal = describe(std::move(result));
      // 範囲の外だけを変える案などは、聴いても元の音と同じなので並べない
      if (proposal.changeCount() == 0) {
        ++_droppedUnchanged;
        continue;
      }
      _proposals.push_back(std::move(proposal));
    }
  }
  if (_proposals.empty()) {
    return _droppedUnchanged > 0 ? juce::String("No proposal changes the sound.") : juce::String("No proposal could be read.");
  }
  _auditioning = ORIGINAL;
  _presetName = _processor.getPresetName();
  _presetFile = _processor.getPresetFile();
  rememberPlaced();
  return {};
}

void AiSession::rememberPlaced() {
  _placedPatch = _processor.getPatch().tree().createCopy();
  _placedParams.clear();
  for (const auto& entry : _originalParams) {
    _placedParams.push_back(entry.first->getValue());
  }
}

void AiSession::restoreOriginal() {
  if (_processor.getPatch().tree().isEquivalentTo(_placedPatch)) {
    _processor.getPatch().preview(_originalPatch);
  }
  for (size_t i = 0; i < _originalParams.size(); ++i) {
    auto& [param, value] = _originalParams[i];
    const float now = param->getValue();
    if (i < _placedParams.size() && !juce::exactlyEqual(now, _placedParams[i])) {
      value = now;  // 試聴の後で触ったつまみはそのまま残し、以後はそれを元の値にする
    } else if (!juce::exactlyEqual(now, value)) {
      param->setValue(value);  // 試聴はホストに知らせない（自動化に記録させない）。画面は定期的に読み直す
    }
  }
  rememberPlaced();
}

bool AiSession::overtaken() const {
  return active() && (!_processor.getPatch().tree().isEquivalentTo(_placedPatch) ||
                      _processor.getPresetName() != _presetName || _processor.getPresetFile() != _presetFile);
}

void AiSession::forget() {
  _proposals.clear();
  _auditioning = ORIGINAL;
}

void AiSession::audition(int index) {
  if (!active() || index == _auditioning || index < ORIGINAL || index >= size()) {
    return;
  }
  restoreOriginal();
  _auditioning = index;
  if (index == ORIGINAL) {
    return;
  }
  const auto& result = _proposals[(size_t)index].result;
  _processor.getPatch().preview(result.patch);
  for (const auto& [param, value] : result.params) {
    if (!juce::exactlyEqual(param->getValue(), value)) {
      param->setValue(value);  // 試聴はホストに知らせない（自動化に記録させない）。画面は定期的に読み直す
    }
  }
  rememberPlaced();
}

bool AiSession::apply(int index) {
  if (!active() || index < 0 || index >= size()) {
    return false;
  }
  const auto result = _proposals[(size_t)index].result;
  restoreOriginal();
  _proposals.clear();
  _auditioning = ORIGINAL;
  _processor.applyDecoded(result, "AI: " + (result.name.isNotEmpty() ? result.name : juce::String("proposal")));
  return true;
}

void AiSession::discard() {
  if (!active()) {
    return;
  }
  restoreOriginal();
  _proposals.clear();
  _auditioning = ORIGINAL;
}
