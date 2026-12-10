#include "AiBar.h"

#include "../AiPrompt.h"
#include "../DSP/PresetFormat.h"
#include "../PluginProcessor.h"
#include "Console.h"
#include "Theme.h"

namespace sana_gui {

namespace {
const int CAPTION_HEIGHT = 16;
const int BUTTON_HEIGHT = CONTROL_H;
const int INPUT_HEIGHT = 44;
const int SEND_WIDTH = 52;
const int SEND_SIZE = 40;  // 丸い送るキーの直径
const int SCREEN_PAD = 6;  // ベゼルの幅
const int SESSION_CHARACTER_HEIGHT = 56;  // 案を聴いている間のキャラクター
const int LOG_MIN_HEIGHT = 40;            // 案があってもやりとりの欄に残す高さ
const int POLL_MS = 100;
const float BUBBLE_FONT = 13.0f;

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

// 入力欄の例（相手ごとに替える）
String hintFor(int scope) {
  switch (scope) {
    case PresetFormat::SCOPE_LAYER1:
    case PresetFormat::SCOPE_LAYER2: return L("例: 短く切れる太いベース", "e.g. a fat bass with a short decay");
    case PresetFormat::SCOPE_EFFECTS: return L("例: 広いホールみたいに", "e.g. more space, like a big hall");
    case PresetFormat::SCOPE_LAYERS: return L("例: L2 を 1 オクターブ上に重ねて厚く", "e.g. thicker, with layer 2 an octave up");
    default: return L("例: ボス戦の明るいリード", "e.g. a bright lead for a boss battle");
  }
}

TextLayout layoutOf(const String& text, float width, Colour colour) {
  AttributedString s;
  s.setWordWrap(AttributedString::byWord);
  s.append(text, smallFont(BUBBLE_FONT), colour);
  TextLayout layout;
  layout.createLayout(s, width);
  return layout;
}
}  // namespace

//==============================================================================
void ChatLog::add(Message message) {
  _messages.push_back(std::move(message));
  if ((int)_messages.size() > MAX_MESSAGES) {
    _messages.erase(_messages.begin());
  }
  _scroll = 0.0f;  // 新しい吹き出しが見えるように戻す
  repaint();
}

float ChatLog::contentHeight() const {
  const auto bubbleWidth = (float)getWidth() * 0.86f;
  float height = 0.0f;
  for (const auto& m : _messages) {
    height += layoutOf(m.text, bubbleWidth - 12.0f, Colours::white).getHeight() + 8.0f + 6.0f;
  }
  return height;
}

void ChatLog::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& wheel) {
  const float hidden = std::max(0.0f, contentHeight() - (float)getHeight());
  const float step = BUBBLE_FONT * 3.0f;
  const float next = jlimit(0.0f, hidden, _scroll + (wheel.deltaY > 0.0f ? step : wheel.deltaY < 0.0f ? -step : 0.0f));
  if (!exactlyEqual(next, _scroll)) {
    _scroll = next;
    repaint();
  }
}

void ChatLog::paint(Graphics& g) {
  const auto text = findColour(Label::textColourId);
  const auto ai = colourOf(*this, aiAccentColourId);
  const auto bubbleWidth = (float)getWidth() * 0.86f;
  const float hidden = std::max(0.0f, contentHeight() - (float)getHeight());
  _scroll = std::min(_scroll, hidden);
  float bottom = (float)getHeight() + _scroll;
  for (auto it = _messages.rbegin(); it != _messages.rend() && bottom > 0.0f; ++it) {
    const auto layout = layoutOf(it->text, bubbleWidth - 12.0f, text);
    const float width = std::min(bubbleWidth, layout.getWidth() + 12.0f);
    const float height = layout.getHeight() + 8.0f;
    const float x = it->user ? (float)getWidth() - width : 0.0f;
    const Rectangle<float> bubble(x, bottom - height, width, height);
    g.setColour(it->user ? colourOf(*this, pageButtonColourId) : ai.withAlpha(0.22f));
    g.fillRoundedRectangle(bubble, 6.0f);
    if (!it->user) {
      g.setColour(ai.withAlpha(0.6f));
      g.drawRoundedRectangle(bubble.reduced(0.5f), 6.0f, 1.0f);
    }
    layout.draw(g, bubble.reduced(6.0f, 4.0f));
    bottom -= height + 6.0f;
  }
  // 上や下に隠れた吹き出しがあることを、端をぼかして示す
  const auto background = colourOf(*this, backgroundColourId);
  const float fade = 14.0f;
  if (_scroll < hidden) {
    g.setGradientFill(ColourGradient(background, 0.0f, 0.0f, background.withAlpha(0.0f), 0.0f, fade, false));
    g.fillRect(0.0f, 0.0f, (float)getWidth(), fade);
  }
  if (_scroll > 0.0f) {
    const float h = (float)getHeight();
    g.setGradientFill(ColourGradient(background.withAlpha(0.0f), 0.0f, h - fade, background, 0.0f, h, false));
    g.fillRect(0.0f, h - fade, (float)getWidth(), fade);
  }
}

//==============================================================================
AiBar::AiBar(PluginProcessor& processor) : _processor(processor), _session(processor) {
  _screenButton.setTooltip(L("今の画面のところだけ変えてもらう", "Change only what this screen shows"));
  _screenButton.onClick = [this] {
    setAll(false);
    if (onAllChanged) {
      onAllChanged(false);
    }
  };
  _wholeButton.setButtonText(L("音全体", "Everything"));
  _wholeButton.setTooltip(L("音のどこでも変えてもらう", "Let SANA change anything"));
  _wholeButton.onClick = [this] {
    setAll(true);
    if (onAllChanged) {
      onAllChanged(true);
    }
  };
  for (auto* b : {&_screenButton, &_wholeButton}) {
    b->setClickingTogglesState(false);
    setButtonRole(*b, ButtonRole::Toggle);
    b->setConnectedEdges(b == &_screenButton ? Button::ConnectedOnRight : Button::ConnectedOnLeft);
  }

  _showPlace.setButtonText(L("画面を出す", "Show me"));
  _showPlace.onClick = [this] {
    if (_answer.has_value() && onShowPlace) {
      onShowPlace(*_answer);
    }
  };
  _original.setButtonText(L("元の音", "Original"));
  _original.setTooltip(L("案を聴く前の音", "The sound before the proposals"));
  _original.onClick = [this] { select(AiSession::ORIGINAL); };
  setButtonRole(_original, ButtonRole::Toggle);
  for (int i = 0; i < (int)_cards.size(); ++i) {
    _cards[(size_t)i].setButtonText(String(i + 1));
    _cards[(size_t)i].onClick = [this, i] { select(i); };
    setButtonRole(_cards[(size_t)i], ButtonRole::Toggle);
  }
  _apply.setButtonText(L("これにする", "Apply"));
  _apply.setTooltip(L("聴いている案にする（「戻す」で戻せます）", "Apply the proposal you hear (Undo takes it back)"));
  _apply.onClick = [this] { applySelected(); };
  _discard.setButtonText(L("やめる", "Discard"));
  _discard.setTooltip(L("案を全部捨てて、元の音に戻す", "Throw the proposals away and go back"));
  _discard.onClick = [this] { discardAll(); };
  _lines.onPick = [this](int index) { select(index); };

  _instruction.setMultiLine(true, true);
  _instruction.setReturnKeyStartsNewLine(false);
  _instruction.setInputRestrictions(AiClient::INSTRUCTION_MAX);
  _instruction.onReturnKey = [this] { send(_instruction.getText()); };
  _send.setButtonText(L("送る", "Send"));
  _send.setTooltip(L("SANA に頼む・聞く。頼みごとは SANA AI サーバーへ送ります（音の数値と頼んだ文だけ。保存しません）",
                     "Ask SANA. Requests go to the SANA AI server with the current sound's values (not stored)."));
  _send.onClick = [this] { send(_instruction.getText()); };
  setButtonRole(_send, ButtonRole::Primary);

  for (auto* c : std::initializer_list<Component*>{&_screenButton, &_wholeButton, &_log, &_instruction, &_send}) {
    addAndMakeVisible(c);
  }
  for (auto* c : std::initializer_list<Component*>{&_showPlace, &_original, &_cards[0], &_cards[1], &_cards[2], &_lines,
                                                   &_apply, &_discard}) {
    addChildComponent(c);
  }
  say(L("ごきげんよう、先生。「もっと明るく」のように頼むか、「ポルタメントはどこ？」のように聞いてくださいまし。",
        "Hello! Ask me for a change (\"brighter\") or ask where something is (\"where is portamento?\")."));
  updateTarget();
  refresh();
}

AiBar::~AiBar() { stopTimer(); }

void AiBar::say(const String& text) {
  _status = text;
  _log.add({false, text});
}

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
  _screenButton.setButtonText(L("この画面（", "This screen (") + _targetName + L("）", ")"));
  _screenButton.setToggleState(!_all, dontSendNotification);
  _wholeButton.setToggleState(_all, dontSendNotification);
  _instruction.setTextToShowWhenEmpty(hintFor(scope()), colourOf(*this, lightDimColourId));
  _instruction.repaint();
  repaint();
}

bool AiBar::send(const String& text) {
  const auto trimmed = text.trim();
  if (trimmed.isEmpty()) {
    say(L("どんな音にしたいか書いてくださいまし。", "Write the sound you want first."));
    return false;
  }
  if (auto help = Help::answer(trimmed)) {
    _log.add({true, trimmed});
    _instruction.clear();
    _answer = help;
    say(help->text);
    refresh();
    return true;
  }
  _answer.reset();
  if (!generate(trimmed)) {
    refresh();
    return false;
  }
  _instruction.clear();
  return true;
}

String AiBar::pasteText(const String& text) {
  const auto problem = loadAnswer(text, scope());
  if (problem.isEmpty() && isTimerRunning()) {  // 答えを待っている間
    _dropPendingResult = true;  // 貼った案を、後から届く答えで上書きしない
  }
  return problem;
}

String AiBar::loadAnswer(const String& text, int scope) {
  auto problem = _session.loadText(text, scope);
  _explained = 0;
  const auto scopeHint = scope != PresetFormat::SCOPE_ALL
                             ? L("「音全体」にすると、この画面の外も変えられますの。",
                                 " Choose Everything to let SANA change the rest of the sound too.")
                             : String();
  if (problem.isEmpty() && _session.size() > 0) {
    const bool one = _session.size() == 1;
    say(L("案を ", one ? "Here is " : "Here are ") + String(_session.size()) +
        L(" つ作りましたわ。番号を押して聴き比べてくださいまし。",
          one ? " proposal. Press 1 to listen." : " proposals. Press a number to listen."));
    if (_session.droppedUnchanged() > 0) {
      say(String(_session.droppedUnchanged()) +
          L(" つの案は今の音と変わらないので外しましたわ。", " proposal(s) did not change the sound and were left out.") +
          scopeHint);
    }
    select(0);
  } else if (problem.isNotEmpty() && _session.droppedUnchanged() > 0) {
    problem = L("どの案も今の音と変わりませんでしたの。", "None of the proposals changes the sound.") + scopeHint;
  }
  refresh();
  return problem;
}

void AiBar::select(int index) {
  _session.audition(index);
  refresh();
  if (index >= 0 && index < _session.size() && _session.auditioning() == index) {
    const auto& proposal = _session.proposal(index);
    auto text = String(index + 1) + ". " + proposal.result.name + " " + marksOf(proposal);
    if (proposal.result.explanation.isNotEmpty()) {
      text << " - " << proposal.result.explanation;
    }
    if (!proposal.result.rejected.isEmpty()) {
      text << " (" << proposal.result.rejected.size() << L(" 個は使えませんでしたの", " ignored") << ")";
    }
    _status = text;
    if ((_explained & (1u << index)) == 0 && proposal.result.explanation.isNotEmpty()) {
      // 説明は吹き出しだけだと消えるので、案ごとに 1 回だけチャットにも残す
      _explained |= 1u << index;
      _log.add({false, String(index + 1) + ". " + proposal.result.name + ": " + proposal.result.explanation});
    }
    if (onAiEvent) {
      onAiEvent(Event::Selected, proposal.result.explanation);
    }
  }
}

void AiBar::applySelected() {
  if (_session.apply(_session.auditioning())) {
    say(L("この音にしましたわ。上の「戻す」で元に戻せますの。", "Applied. Undo takes it back."));
  }
  refresh();
}

void AiBar::discardAll() {
  if (_session.active()) {
    _session.discard();
    say(L("案は捨てて、元の音に戻しましたわ。", "Discarded."));
  }
  refresh();
}

void AiBar::dropIfOvertaken() {
  if (_session.overtaken()) {
    _session.forget();
    say(L("音を触ったので、聴き比べは今の音のまま終えましたわ。", "You edited the sound, so the comparison ended with the sound as it is now."));
    refresh();
  }
}

String AiBar::promptText() {
  // 聴いている案ではなく、元の音色を伝える
  if (_session.active()) {
    _session.discard();
    say(L("聴き比べていた案は捨てて、元の音に戻しましたわ。", "The proposals were discarded and the original sound is back."));
  }
  refresh();
  return AiPrompt::build(_processor, scope());
}

bool AiBar::generate(const String& instruction) {
  if (instruction.trim().isEmpty()) {
    say(L("どんな音にしたいか書いてくださいまし。", "Write the sound you want first."));
    return false;
  }
  if (!_client->configured()) {
    say(L("AI サーバーがまだ用意されていませんの。≡ の「AI に渡す文をコピー」と「AI の答え（JSON）を貼る」を使ってくださいまし。",
          "The AI server isn't set up yet. Use Copy prompt and Paste JSON in the ≡ menu."));
    return false;
  }
  if (_client->busy() || isTimerRunning()) {  // 前の答えをまだ受け取っていない
    return false;
  }
  // 聴いている案ではなく、元の音色から作ってもらう
  if (_session.active()) {
    _session.discard();
    say(L("聴き比べていた案は捨てて、元の音から作りますわ。", "The proposals were discarded; starting again from the original sound."));
  }
  refresh();
  const int requestScope = scope();
  const auto body = AiClient::requestBody(AiClient::installId(_installIdFile), instruction, requestScope,
                                          _processor.presetJson(_processor.getPresetName()));
  if (!_client->start(body)) {
    return false;
  }
  _requestScope = requestScope;
  _dropPendingResult = false;
  _log.add({true, instruction.trim()});
  _send.setEnabled(false);
  _status = L("考えていますわ…", "Generating...");
  _log.add({false, _status});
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
  _send.setEnabled(true);
  if (std::exchange(_dropPendingResult, false)) {
    return;  // 待っている間に JSON を貼ったので、この答えは使わない
  }
  if (!result->ok) {
    say(result->error);
    if (onAiEvent) {
      onAiEvent(Event::Failed, result->code);
    }
    return;
  }
  const auto problem = loadAnswer(result->json, _requestScope);
  if (problem.isNotEmpty()) {
    say(problem);
    if (onAiEvent) {
      onAiEvent(Event::Failed, "failed");
    }
  }
}

void AiBar::refresh() {
  const bool active = _session.active();
  const int current = _session.auditioning();
  _original.setVisible(active);
  _original.setToggleState(active && current == AiSession::ORIGINAL, dontSendNotification);
  for (int i = 0; i < (int)_cards.size(); ++i) {
    auto& card = _cards[(size_t)i];
    const bool exists = i < _session.size();
    card.setVisible(active);
    card.setEnabled(exists);
    card.setToggleState(exists && current == i, dontSendNotification);
    if (exists) {
      const auto& proposal = _session.proposal(i);
      card.setTooltip(proposal.result.name + " " + marksOf(proposal) + "\n" + proposal.result.explanation);
    } else {
      card.setTooltip({});
    }
  }
  _lines.setVisible(active);
  _lines.repaint();
  const bool selected = active && current != AiSession::ORIGINAL;
  _apply.setVisible(active);
  _apply.setEnabled(selected);
  _discard.setVisible(active);
  _showPlace.setVisible(!active && _answer.has_value() && _answer->hasPlace());
  resized();
  repaint();
}

void AiBar::setScreenLookAndFeel(LookAndFeel* screen) {
  for (auto* c : std::initializer_list<Component*>{&_log, &_showPlace, &_original, &_cards[0], &_cards[1], &_cards[2],
                                                   &_lines, &_apply, &_discard}) {
    c->setLookAndFeel(screen);
  }
}

void AiBar::setCharacterHeight(int height) {
  _characterHeight = height;
  resized();
}

void AiBar::paint(Graphics& g) {
  // 見出しは筐体に印刷した字。やりとりは液晶の中（キャラクターも同じ液晶）
  console::drawSilk(g, L("SANA に頼む・聞く", "ASK SANA"), _caption.toFloat(), Justification::centredLeft, *this, 12.0f);
  // 筐体に貼ったステッカー（G24）
  {
    const auto caption = _caption.toFloat();
    const Rectangle<float> sticker(caption.getRight() - 96.0f, caption.getY(), 84.0f, 16.0f);
    console::drawSticker(g, sticker, String::fromUTF8("★ CHIP SOUND"), colourOf(*this, paperColourId), colourOf(*this, inkColourId), 4.0f);
  }
  console::drawScreen(g, _screen.toFloat(), *this, (float)SCREEN_PAD);
}

void AiBar::resized() {
  // 縦に: 見出し / [この画面][音全体] / 液晶（やりとり・[画面を出す]・案・キャラクター） / 入力欄 (送る)
  auto area = getLocalBounds();
  _caption = area.removeFromTop(CAPTION_HEIGHT);
  {
    auto row = area.removeFromTop(BUTTON_HEIGHT);
    _wholeButton.setBounds(row.removeFromRight(row.getWidth() / 2).withTrimmedLeft(SP_XS));
    _screenButton.setBounds(row.withTrimmedRight(SP_XS));
  }
  area.removeFromTop(SP_M);
  {
    auto input = area.removeFromBottom(INPUT_HEIGHT);
    // 送るは丸い橙のキー（下に PUSH の印刷）
    auto send = input.removeFromRight(SEND_WIDTH);
    _send.setBounds(send.withSizeKeepingCentre(SEND_SIZE, SEND_SIZE).withY(send.getY()));
    _instruction.setBounds(input.withTrimmedRight(SP_S));
  }
  area.removeFromBottom(SP_M);
  _screen = area;
  area = area.reduced(SCREEN_PAD + SP_S);
  // 案を聴いている間はキャラクターを小さくして、案の行に場所を譲る
  const int characterHeight = _session.active() ? std::min(_characterHeight, SESSION_CHARACTER_HEIGHT) : _characterHeight;
  _characterArea = area.removeFromBottom(std::min(characterHeight, area.getHeight() / 2));
  area.removeFromBottom(SP_S);
  if (_session.active()) {
    auto actions = area.removeFromBottom(BUTTON_HEIGHT);
    _discard.setBounds(actions.removeFromRight(actions.getWidth() / 2).withTrimmedLeft(2));
    _apply.setBounds(actions.withTrimmedRight(2));
    area.removeFromBottom(SP_S);
    // やりとりの欄に LOG_MIN_HEIGHT は残す
    const int linesRoom = area.getHeight() - BUTTON_HEIGHT - SP_S - 2 - LOG_MIN_HEIGHT;
    _lines.setBounds(area.removeFromBottom(std::max(0, std::min(ProposalLines::ROW_HEIGHT * _session.size(), linesRoom))));
    area.removeFromBottom(2);
    auto cards = area.removeFromBottom(BUTTON_HEIGHT);
    _original.setBounds(cards.removeFromLeft(cards.getWidth() * 2 / 5).withTrimmedRight(2));
    const int cardWidth = cards.getWidth() / (int)_cards.size();
    for (auto& card : _cards) {
      card.setBounds(cards.removeFromLeft(cardWidth).withTrimmedRight(2));
    }
    area.removeFromBottom(SP_S);
  }
  if (_showPlace.isVisible()) {
    _showPlace.setBounds(area.removeFromBottom(BUTTON_HEIGHT).removeFromLeft(110));
    area.removeFromBottom(SP_S);
  }
  _log.setBounds(area);
  if (onLayout) {
    onLayout();
  }
}

//==============================================================================
namespace {
String shortRowName(StepTable::RowKind kind) {
  switch (kind) {
    case StepTable::RowKind::Volume: return L("音量", "Vol");
    case StepTable::RowKind::Arpeggio: return L("アルペ", "Arp");
    case StepTable::RowKind::Pitch: return L("音程", "Pitch");
    case StepTable::RowKind::Wave: return L("形", "Shape");
    case StepTable::RowKind::Cutoff: return L("明るさ", "Bright");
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
  const auto ai = colourOf(*this, aiAccentColourId);
  const auto outline = colourOf(*this, panelOutlineColourId);
  const auto& original = _session.original();
  for (int i = 0; i < _session.size(); ++i) {
    const auto& proposal = _session.proposal(i);
    auto row = proposalBounds(i).reduced(0, 1);
    // 聴いている提案は太い枠と角の三角（黄色だけに頼らない）
    if (_session.auditioning() == i) {
      drawSelection(g, row.toFloat(), ai);
    } else {
      drawPixelFrame(g, row.toFloat(), outline);
    }
    auto number = row.removeFromLeft(NUMBER_WIDTH);
    g.setColour(text);
    g.setFont(smallFont(FONT_SMALL));
    g.drawText(String(i + 1), number, Justification::centred, false);

    g.setFont(smallFont(FONT_SMALL));
    if (proposal.rows.empty()) {
      g.setColour(text.withMultipliedAlpha(0.7f));
      g.drawText(proposal.result.name + "  " + L("設定 ", "") + String(proposal.changeCount()) + L(" か所", " settings"),
                 row.reduced(4, 0), Justification::centredLeft, true);
      continue;
    }
    const int cells = cellsPerRow();
    const int count = (int)proposal.rows.size();
    const int shown = count > cells ? cells - 1 : count;
    for (int k = 0; k < shown; ++k) {
      const auto [layer, kind] = proposal.rows[(size_t)k];
      auto cell = row.removeFromLeft(CELL_WIDTH).reduced(2, 1);
      g.setColour(text.withMultipliedAlpha(0.6f));
      g.drawText("L" + String(layer + 1) + " " + shortRowName(kind), cell.removeFromTop(12), Justification::centredLeft, false);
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
