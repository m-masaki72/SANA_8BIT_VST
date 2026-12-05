#include "StepTableState.h"

namespace StepTable {

namespace {
const juce::Identifier ROW_TYPE("ROW");
const juce::Identifier KIND("kind");
const juce::Identifier STEPS("steps");
const juce::Identifier LOOP_START("loopStart");
const juce::Identifier LOOP_END("loopEnd");
const juce::Identifier RELEASE_POINT("releasePoint");
const juce::Identifier INTERPOLATION("interpolation");
const juce::Identifier MODE("mode");
const juce::Identifier TEMPO_SYNC("tempoSync");
const juce::Identifier MS("ms");
const juce::Identifier DIVISION("division");

const char* const ROW_NAMES[ROW_COUNT] = {"Volume", "Arpeggio", "Pitch", "Wave", "Cutoff"};

int rowIndexOf(const juce::String& name) {
  for (int i = 0; i < ROW_COUNT; ++i) {
    if (name == ROW_NAMES[i]) {
      return i;
    }
  }
  return -1;
}

juce::String stepsToString(const std::vector<int>& steps) {
  juce::StringArray parts;
  for (auto v : steps) {
    parts.add(juce::String(v));
  }
  return parts.joinIntoString(",");
}

std::vector<int> stepsFromString(const juce::String& text) {
  std::vector<int> steps;
  const auto parts = juce::StringArray::fromTokens(text, ",", "");
  for (const auto& p : parts) {
    const auto t = p.trim();
    if (t.isEmpty() || (int)steps.size() >= STEP_MAX) {
      continue;
    }
    steps.push_back(t.getIntValue());
  }
  return steps;
}
}  // namespace

const juce::Identifier& tableType() {
  static const juce::Identifier type("STEP_TABLE");
  return type;
}

juce::String rowName(RowKind kind) { return ROW_NAMES[(int)kind]; }

juce::ValueTree toValueTree(const Table& table) {
  juce::ValueTree tree(tableType());
  for (int i = 0; i < ROW_COUNT; ++i) {
    const auto& row = table.rows[(size_t)i];
    juce::ValueTree r(ROW_TYPE);
    r.setProperty(KIND, ROW_NAMES[i], nullptr);
    r.setProperty(STEPS, stepsToString(row.steps), nullptr);
    r.setProperty(LOOP_START, row.loopStart, nullptr);
    r.setProperty(LOOP_END, row.loopEnd, nullptr);
    r.setProperty(RELEASE_POINT, row.releasePoint, nullptr);
    r.setProperty(INTERPOLATION, (int)row.interpolation, nullptr);
    r.setProperty(MODE, row.mode, nullptr);
    r.setProperty(TEMPO_SYNC, row.length.tempoSync, nullptr);
    r.setProperty(MS, row.length.ms, nullptr);
    r.setProperty(DIVISION, row.length.division, nullptr);
    tree.appendChild(r, nullptr);
  }
  return tree;
}

Table fromValueTree(const juce::ValueTree& tree) {
  Table table;
  if (!tree.hasType(tableType())) {
    return table;
  }
  for (const auto& r : tree) {
    if (!r.hasType(ROW_TYPE)) {
      continue;
    }
    const int index = rowIndexOf(r.getProperty(KIND).toString());
    if (index < 0) {
      continue;
    }
    Row row;
    row.steps = stepsFromString(r.getProperty(STEPS).toString());
    row.loopStart = (int)r.getProperty(LOOP_START, -1);
    row.loopEnd = (int)r.getProperty(LOOP_END, -1);
    row.releasePoint = (int)r.getProperty(RELEASE_POINT, -1);
    row.interpolation = (int)r.getProperty(INTERPOLATION, 0) == (int)Interpolation::Linear ? Interpolation::Linear
                                                                                          : Interpolation::None;
    row.mode = (int)r.getProperty(MODE, 0);
    row.length.tempoSync = (bool)r.getProperty(TEMPO_SYNC, false);
    row.length.ms = (float)r.getProperty(MS, (double)row.length.ms);
    row.length.division = (int)r.getProperty(DIVISION, row.length.division);
    table.rows[(size_t)index] = std::move(row);
  }
  table.sanitize();
  return table;
}

Handoff::Handoff() { publish(std::make_unique<Table>()); }

Handoff::~Handoff() = default;

void Handoff::publish(std::unique_ptr<Table> table) {
  jassert(table != nullptr);
  const juce::ScopedLock sl(_publishLock);
  _current.store(table.get());
  _retained.push_back(std::move(table));
  collectGarbage();
}

const Table* Handoff::acquire() {
  // 使う表を _inUse に書いてから、それがまだ最新か確かめる。
  // publish 側はその後で _inUse を読むので、使っている表を解放することはない
  Table* p = _current.load();
  for (;;) {
    _inUse.store(p);
    Table* again = _current.load();
    if (again == p) {
      return p;
    }
    p = again;
  }
}

void Handoff::collectGarbage() {
  const Table* current = _current.load();
  const Table* inUse = _inUse.load();
  _retained.erase(std::remove_if(_retained.begin(), _retained.end(),
                                 [&](const std::unique_ptr<Table>& t) {
                                   return t.get() != current && t.get() != inUse;
                                 }),
                  _retained.end());
}

}  // namespace StepTable
