#include "AiBar.h"

#include "../AiPrompt.h"
#include "../DSP/PresetFormat.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
const int CAPTION_HEIGHT = 14;
const int REQUEST_HEIGHT = 52;
const int BUTTON_HEIGHT = 26;
const int TOOL_HEIGHT = 22;
const int ALL_WIDTH = 44;
const int CAPTION_WIDTH = 56;
const int PREVIEW_LINES_MAX = 40;
const int POLL_MS = 100;

const char* const SECTION_MARKS[AiSession::SECTION_COUNT] = {"Osc", "FX", "Mix"};

String marksOf(const AiSession::Proposal& proposal) {
  StringArray marks;
  for (int section = 0; section < AiSession::SECTION_COUNT; ++section) {
    if (proposal.hasChanges(section)) {
      marks.add(SECTION_MARKS[section]);
    }
  }
  return marks.isEmpty() ? String() : "[" + marks.joinIntoString("/") + "]";
}

// Request の欄の例（相手ごとに替える）
String hintFor(int scope) {
  switch (scope) {
    case PresetFormat::SCOPE_LAYER1:
    case PresetFormat::SCOPE_LAYER2: return "e.g. a fat bass with a short decay";
    case PresetFormat::SCOPE_EFFECTS: return "e.g. more space, like a big hall";
    case PresetFormat::SCOPE_LAYERS: return "e.g. thicker, with layer 2 an octave up";
    default: return "e.g. a bright lead for a boss battle";
  }
}

String cutLines(const String& text, int maxLines) {
  StringArray lines;
  lines.addLines(text);
  if (lines.size() > maxLines) {
    const int more = lines.size() - maxLines;
    lines.removeRange(maxLines, more);
    lines.add("... (" + String(more) + " more)");
  }
  return lines.joinIntoString("\n");
}
}  // namespace

AiBar::AiBar(PluginProcessor& processor) : _processor(processor), _session(processor) {
  _instruction.setMultiLine(true, true);
  _instruction.setReturnKeyStartsNewLine(false);
  _instruction.setInputRestrictions(AiClient::INSTRUCTION_MAX);
  _instruction.onReturnKey = [this] { generate(_instruction.getText()); };
  _generate.setTooltip("Ask the SANA AI server for 3 proposals. It receives this request and the current sound's "
                       "values (no audio). The request is not stored.");
  _generate.onClick = [this] { generate(_instruction.getText()); };
  _paste.setTooltip("Read the AI's answer (JSON) from the clipboard");
  _paste.onClick = [this] {
    const auto problem = pasteText(SystemClipboard::getTextFromClipboard());
    if (problem.isNotEmpty()) {
      showMessage("Paste JSON", problem);
    }
  };
  _prompt.setTooltip("Copy a prompt for an AI chat: paste it, write the sound you want at the end, then paste the "
                     "answer here with Paste JSON");
  _prompt.onClick = [this] {
    SystemClipboard::copyTextToClipboard(promptText());
    _status.setText("Prompt copied. Paste it into an AI chat and add your request at the end.", dontSendNotification);
  };
  _allButton.setTooltip("Let the AI change everything, not only the open box");
  _allButton.setClickingTogglesState(false);
  _allButton.onClick = [this] {
    setAll(!_all);
    if (onAllChanged) {
      onAllChanged(_all);
    }
  };
  _original.setTooltip("Listen to the sound before the proposals");
  _original.onClick = [this] { select(AiSession::ORIGINAL); };
  for (int i = 0; i < (int)_cards.size(); ++i) {
    _cards[(size_t)i].setButtonText(String(i + 1));
    _cards[(size_t)i].onClick = [this, i] { select(i); };
  }
  _diff.setTooltip("Show what the selected proposal changes");
  _diff.onClick = [this] {
    const int index = _session.auditioning();
    if (index != AiSession::ORIGINAL) {
      const auto& proposal = _session.proposal(index);
      showMessage(String(index + 1) + ". " + proposal.result.name,
                  cutLines(proposal.previewText(), PREVIEW_LINES_MAX));
    }
  };
  _apply.setTooltip("Apply the selected proposal (Undo takes it back)");
  _apply.onClick = [this] { applySelected(); };
  _discard.setTooltip("Throw all proposals away and go back to the sound before them");
  _discard.onClick = [this] { discardAll(); };

  _lines.onPick = [this](int index) { select(index); };
  addAndMakeVisible(_lines);
  _status.setMinimumHorizontalScale(0.6f);
  _status.setJustificationType(Justification::topLeft);
  for (auto* c : std::initializer_list<Component*>{&_allButton, &_instruction, &_generate, &_paste, &_prompt, &_original, &_cards[0], &_cards[1], &_cards[2],
                                                   &_status, &_diff, &_apply, &_discard}) {
    addAndMakeVisible(c);
  }
  updateTarget();
  refresh();
}

AiBar::~AiBar() { stopTimer(); }

void AiBar::setTarget(int scope, const String& name) {
  _target = jlimit(1, (int)PresetFormat::SCOPE_ALL, scope);
  _targetName = name;
  updateTarget();
}

void AiBar::setAll(bool all) {
  _all = all;
  updateTarget();
}

void AiBar::updateTarget() {
  _allButton.setToggleState(_all, dontSendNotification);
  _instruction.setTextToShowWhenEmpty(hintFor(scope()), colourOf(*this, panelOutlineColourId));
  _instruction.repaint();
  repaint();
}

String AiBar::pasteText(const String& text) {
  const auto problem = _session.loadText(text, scope());
  if (problem.isEmpty() && _session.size() > 0) {
    select(0);
  }
  refresh();
  return problem;
}

void AiBar::select(int index) {
  _session.audition(index);
  refresh();
  if (onAiEvent && index >= 0 && index < _session.size() && _session.auditioning() == index) {
    onAiEvent(Event::Selected, _session.proposal(index).result.explanation);
  }
}

void AiBar::applySelected() {
  if (_session.apply(_session.auditioning())) {
    _status.setText("Applied. Undo takes it back.", dontSendNotification);
  }
  refresh();
}

void AiBar::discardAll() {
  if (_session.active()) {
    _session.discard();
    _status.setText("Discarded.", dontSendNotification);
  }
  refresh();
}

String AiBar::promptText() { return AiPrompt::build(_processor, scope()); }

bool AiBar::generate(const String& instruction) {
  if (instruction.trim().isEmpty()) {
    _status.setText("Write the sound you want first.", dontSendNotification);
    return false;
  }
  if (!_client->configured()) {
    _status.setText("The AI server isn't set up yet. Use Prompt and Paste JSON.", dontSendNotification);
    return false;
  }
  const auto body = AiClient::requestBody(AiClient::installId(_installIdFile), instruction, scope(),
                                          _processor.presetJson(_processor.getPresetName()));
  if (!_client->start(body)) {
    return false;
  }
  _generate.setEnabled(false);
  _status.setText("Generating...", dontSendNotification);
  startTimer(POLL_MS);
  if (onAiEvent) {
    onAiEvent(Event::Started, {});
  }
  return true;
}

void AiBar::pollClient() {
  auto result = _client->take();
  if (!result.has_value()) {
    return;
  }
  stopTimer();
  _generate.setEnabled(true);
  if (!result->ok) {
    _status.setText(result->error, dontSendNotification);
    if (onAiEvent) {
      onAiEvent(Event::Failed, result->code);
    }
    return;
  }
  const auto problem = pasteText(result->json);
  if (problem.isNotEmpty()) {
    _status.setText(problem, dontSendNotification);
    if (onAiEvent) {
      onAiEvent(Event::Failed, "failed");
    }
  }
}

void AiBar::refresh() {
  const bool active = _session.active();
  const int current = _session.auditioning();
  _original.setEnabled(active);
  _original.setToggleState(active && current == AiSession::ORIGINAL, dontSendNotification);
  for (int i = 0; i < (int)_cards.size(); ++i) {
    auto& card = _cards[(size_t)i];
    const bool exists = i < _session.size();
    card.setEnabled(exists);
    card.setToggleState(exists && current == i, dontSendNotification);
    if (exists) {
      const auto& proposal = _session.proposal(i);
      card.setTooltip(proposal.result.name + " " + marksOf(proposal) + "\n" + proposal.result.explanation);
    } else {
      card.setTooltip({});
    }
  }
  _lines.repaint();
  const bool selected = active && current != AiSession::ORIGINAL;
  _diff.setEnabled(selected);
  _apply.setEnabled(selected);
  _discard.setEnabled(active);

  if (selected) {
    const auto& proposal = _session.proposal(current);
    auto text = String(current + 1) + ". " + proposal.result.name + " " + marksOf(proposal);
    if (proposal.result.explanation.isNotEmpty()) {
      text << " - " << proposal.result.explanation;
    }
    if (!proposal.result.rejected.isEmpty()) {
      text << " (" << proposal.result.rejected.size() << " ignored)";
    }
    _status.setText(text, dontSendNotification);
  } else if (active) {
    _status.setText("Original sound. Choose 1-" + String(_session.size()) + " to listen.", dontSendNotification);
  } else if (_status.getText().isEmpty()) {
    _status.setText("AI: write a request and Generate, or copy the Prompt to an AI chat and paste its JSON.",
                    dontSendNotification);
  }
  repaint();
}

void AiBar::showMessage(const String& title, const String& text) {
  AlertWindow::showAsync(MessageBoxOptions()
                             .withIconType(MessageBoxIconType::NoIcon)
                             .withTitle(title)
                             .withMessage(text)
                             .withButton("OK")
                             .withAssociatedComponent(this),
                         nullptr);
}

void AiBar::paint(Graphics& g) {
  g.setColour(colourOf(*this, panelOutlineColourId));
  g.drawRect(getLocalBounds(), 1);

  const auto text = findColour(Label::textColourId);
  auto caption = [&](Rectangle<int> r, const String& name) {
    g.setColour(text.withMultipliedAlpha(0.6f));
    g.setFont(Font(FontOptions(11.0f, Font::bold)));
    g.drawText(name, r, Justification::centredLeft, false);
  };
  auto target = _targetRow;
  caption(target.removeFromLeft(CAPTION_WIDTH), "TARGET");
  g.setColour(colourOf(*this, accentColourId));
  g.setFont(Font(FontOptions(14.0f, Font::bold)));
  g.drawFittedText(targetName(), target.withTrimmedRight(4), Justification::centredLeft, 1);
  caption(_requestCaption, "REQUEST");
  caption(_proposalCaption, "PROPOSALS");
}

void AiBar::resized() {
  // 縦に: Target [All] / Request / [Generate] / Proposals [Original][1][2][3] / 状態 / [Diff][Apply][Discard] /
  // [Paste JSON][Prompt]
  auto area = getLocalBounds().reduced(6, 4);
  _targetRow = area.removeFromTop(BUTTON_HEIGHT - 4);
  _allButton.setBounds(_targetRow.removeFromRight(ALL_WIDTH));
  area.removeFromTop(2);
  _requestCaption = area.removeFromTop(CAPTION_HEIGHT);
  _instruction.setBounds(area.removeFromTop(REQUEST_HEIGHT));
  area.removeFromTop(4);
  _generate.setBounds(area.removeFromTop(BUTTON_HEIGHT));

  auto tools = area.removeFromBottom(TOOL_HEIGHT);
  _paste.setBounds(tools.removeFromLeft(tools.getWidth() / 2).withTrimmedRight(2));
  _prompt.setBounds(tools.withTrimmedLeft(2));
  area.removeFromBottom(6);
  auto actions = area.removeFromBottom(BUTTON_HEIGHT);
  const int third = actions.getWidth() / 3;
  _diff.setBounds(actions.removeFromLeft(third).withTrimmedRight(2));
  _apply.setBounds(actions.removeFromLeft(third).withTrimmedRight(2));
  _discard.setBounds(actions);

  area.removeFromTop(6);
  _proposalCaption = area.removeFromTop(CAPTION_HEIGHT);
  auto cards = area.removeFromTop(BUTTON_HEIGHT);
  _original.setBounds(cards.removeFromLeft(cards.getWidth() * 2 / 5).withTrimmedRight(2));
  const int cardWidth = cards.getWidth() / (int)_cards.size();
  for (auto& card : _cards) {
    card.setBounds(cards.removeFromLeft(cardWidth).withTrimmedRight(2));
  }
  area.removeFromTop(4);
  // 案の線（入るだけ。状態欄に 2 行は残す）
  const int linesHeight = std::min(ProposalLines::ROW_HEIGHT * (int)_cards.size(), std::max(0, area.getHeight() - 36));
  _lines.setBounds(area.removeFromTop(linesHeight));
  area.removeFromTop(2);
  _status.setBounds(area);
}

//==============================================================================
namespace {
String shortRowName(StepTable::RowKind kind) {
  switch (kind) {
    case StepTable::RowKind::Volume: return "Vol";
    case StepTable::RowKind::Arpeggio: return "Arp";
    case StepTable::RowKind::Pitch: return "Pitch";
    case StepTable::RowKind::Wave: return "Wave";
    case StepTable::RowKind::Cutoff: return "Cut";
  }
  return {};
}

// 行を r の中に折れ線で描く（縦は行の範囲。空の行は描かない）
void drawMiniRow(Graphics& g, Rectangle<float> r, const StepTable::Row& row, StepTable::RowKind kind, float thickness) {
  if (row.steps.empty()) {
    return;
  }
  const auto range = StepTable::rangeOf(kind);
  const float span = (float)std::max(1, range.max - range.min);
  const int n = (int)row.steps.size();
  Path path;
  for (int i = 0; i < n; ++i) {
    const float x = r.getX() + r.getWidth() * (n > 1 ? (float)i / (float)(n - 1) : 0.5f);
    const float y = r.getBottom() - r.getHeight() * (float)(row.steps[(size_t)i] - range.min) / span;
    if (i == 0) {
      path.startNewSubPath(x, y);
    } else {
      path.lineTo(x, y);
    }
  }
  if (n == 1) {
    path.lineTo(r.getRight(), path.getCurrentPosition().y);
  }
  g.strokePath(path, PathStrokeType(thickness));
}
}  // namespace

int ProposalLines::cellsPerRow() const { return std::max(1, (getWidth() - NUMBER_WIDTH) / CELL_WIDTH); }

Rectangle<int> ProposalLines::proposalBounds(int index) const {
  if (index < 0 || index >= _session.size()) {
    return {};
  }
  return {0, index * ROW_HEIGHT, getWidth(), ROW_HEIGHT};
}

int ProposalLines::proposalAt(Point<int> position) const {
  for (int i = 0; i < _session.size(); ++i) {
    if (proposalBounds(i).contains(position)) {
      return i;
    }
  }
  return AiSession::ORIGINAL - 1;  // どの案でもない
}

void ProposalLines::mouseDown(const MouseEvent& e) {
  const int index = proposalAt(e.getPosition());
  if (index >= 0 && onPick) {
    onPick(index);
  }
}

void ProposalLines::paint(Graphics& g) {
  if (!_session.active()) {
    return;
  }
  const auto text = findColour(Label::textColourId);
  const auto accent = colourOf(*this, accentColourId);
  const auto ai = colourOf(*this, aiAccentColourId);
  const auto outline = colourOf(*this, panelOutlineColourId);
  const auto& original = _session.original();
  for (int i = 0; i < _session.size(); ++i) {
    const auto& proposal = _session.proposal(i);
    auto row = proposalBounds(i).reduced(0, 1);
    g.setColour(_session.auditioning() == i ? ai : outline);
    g.drawRect(row, 1);
    auto number = row.removeFromLeft(NUMBER_WIDTH);
    g.setColour(text);
    g.setFont(FontOptions(12.0f, Font::bold));
    g.drawText(String(i + 1), number, Justification::centred, false);

    g.setFont(FontOptions(9.0f));
    if (proposal.rows.empty()) {
      g.setColour(text.withMultipliedAlpha(0.6f));
      g.drawText(String(proposal.changeCount()) + " knob changes, no lines", row.reduced(4, 0), Justification::centredLeft, true);
      continue;
    }
    const int cells = cellsPerRow();
    const int count = (int)proposal.rows.size();
    const int shown = count > cells ? cells - 1 : count;
    for (int k = 0; k < shown; ++k) {
      const auto [layer, kind] = proposal.rows[(size_t)k];
      auto cell = row.removeFromLeft(CELL_WIDTH).reduced(2, 1);
      g.setColour(text.withMultipliedAlpha(0.6f));
      g.drawText("L" + String(layer + 1) + " " + shortRowName(kind), cell.removeFromTop(10), Justification::centredLeft, false);
      const auto box = cell.toFloat().reduced(1.0f, 2.0f);
      g.setColour(text.withMultipliedAlpha(0.3f));
      drawMiniRow(g, box, original.layers[(size_t)layer].table.row(kind), kind, 1.0f);
      g.setColour(ai);
      drawMiniRow(g, box, proposal.result.patch.layers[(size_t)layer].table.row(kind), kind, 1.5f);
    }
    if (count > shown) {
      g.setColour(text.withMultipliedAlpha(0.7f));
      g.drawText("+" + String(count - shown), row.removeFromLeft(CELL_WIDTH), Justification::centred, false);
    }
  }
}

}  // namespace sana_gui
