#include "AiBar.h"

#include "../AiPrompt.h"
#include "../DSP/PresetFormat.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace sana_gui {

namespace {
const int GAP = 6;
const int TOOL_WIDTH = 78;
const int CHIP_WIDTH = 44;
const int CARD_WIDTH = 34;
const int ACTION_WIDTH = 60;
const int PREVIEW_LINES_MAX = 40;
const int POLL_MS = 100;

const char* const CHIP_NAMES[] = {"L1", "L2", "FX", "Mix"};
const char* const CHIP_TIPS[] = {"Layer 1 oscillator", "Layer 2 oscillator", "Effects",
                                 "Layer mixer, voicing and master"};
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
  _instruction.setTextToShowWhenEmpty("Describe the sound you want (e.g. a fat bass with a short decay)",
                                      colourOf(*this, panelOutlineColourId));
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
  for (int i = 0; i < (int)_chips.size(); ++i) {
    auto& chip = _chips[(size_t)i];
    chip.setButtonText(CHIP_NAMES[i]);
    chip.setTooltip("Scope: " + String(CHIP_TIPS[i]));
    chip.setClickingTogglesState(false);
    chip.onClick = [this, i] {
      const int next = _scope ^ (1 << i);
      if (next != 0) {  // 1 つは残す
        setScope(next);
        if (onScopeChanged) {
          onScopeChanged(_scope);
        }
      }
    };
    addAndMakeVisible(chip);
  }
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

  _status.setMinimumHorizontalScale(0.6f);
  for (auto* c : std::initializer_list<Component*>{&_instruction, &_generate, &_paste, &_prompt, &_original, &_cards[0], &_cards[1], &_cards[2],
                                                   &_status, &_diff, &_apply, &_discard}) {
    addAndMakeVisible(c);
  }
  setScope(_scope);
  refresh();
}

AiBar::~AiBar() { stopTimer(); }

void AiBar::setScope(int scope) {
  _scope = jlimit(1, (int)PresetFormat::SCOPE_ALL, scope);
  for (int i = 0; i < (int)_chips.size(); ++i) {
    _chips[(size_t)i].setToggleState((_scope & (1 << i)) != 0, dontSendNotification);
  }
}

String AiBar::pasteText(const String& text) {
  const auto problem = _session.loadText(text, _scope);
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

String AiBar::promptText() { return AiPrompt::build(_processor, _scope); }

bool AiBar::generate(const String& instruction) {
  if (instruction.trim().isEmpty()) {
    _status.setText("Write the sound you want first.", dontSendNotification);
    return false;
  }
  if (!_client->configured()) {
    _status.setText("The AI server isn't set up yet. Use Prompt and Paste JSON.", dontSendNotification);
    return false;
  }
  const auto body = AiClient::requestBody(AiClient::installId(_installIdFile), instruction, _scope,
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
}

void AiBar::resized() {
  // 上の段: 指示文 [Generate] [Paste JSON] [Prompt] | 変更範囲。下の段: [Orig][1][2][3] 状態 [Diff][Apply][Discard]
  auto bounds = getLocalBounds().reduced(4, 3);
  auto top = bounds.removeFromTop(bounds.getHeight() / 2).withTrimmedBottom(1);
  auto area = bounds.withTrimmedTop(1);
  for (auto it = _chips.rbegin(); it != _chips.rend(); ++it) {
    it->setBounds(top.removeFromRight(CHIP_WIDTH));
  }
  top.removeFromRight(GAP);
  _prompt.setBounds(top.removeFromRight(TOOL_WIDTH));
  top.removeFromRight(2);
  _paste.setBounds(top.removeFromRight(TOOL_WIDTH));
  top.removeFromRight(GAP);
  _generate.setBounds(top.removeFromRight(TOOL_WIDTH));
  top.removeFromRight(2);
  _instruction.setBounds(top);
  _original.setBounds(area.removeFromLeft(CARD_WIDTH + 10));
  for (auto& card : _cards) {
    card.setBounds(area.removeFromLeft(CARD_WIDTH));
  }
  _discard.setBounds(area.removeFromRight(ACTION_WIDTH));
  _apply.setBounds(area.removeFromRight(ACTION_WIDTH));
  _diff.setBounds(area.removeFromRight(ACTION_WIDTH));
  _status.setBounds(area.reduced(GAP, 0));
}

}  // namespace sana_gui
