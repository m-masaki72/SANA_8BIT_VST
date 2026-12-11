#include "AiBar.h"

#include "../AiPrompt.h"
#include "../DSP/PresetFormat.h"
#include "../PluginProcessor.h"
#include "Console.h"
#include "Theme.h"

namespace sana_gui {

namespace {
// E4 の寸法（基準座標の px）
const int CAPTION_HEIGHT = 16;
const int PILL_HEIGHT = 22;  // [この画面][音全体]
const int PILL_GAP = 8;
const int HEAD_GAP = 12;     // 見出しの塊とベゼルの間（ベゼルの縁 5px を含む）
const int BUTTON_HEIGHT = CONTROL_H;
const int ACTION_HEIGHT = 26;  // 液晶の下の [これにする][やめる]
const int INPUT_HEIGHT = 32;   // 入力の溝
const int SEND_SIZE = 36;      // 丸い送るキーの直径
const int PUSH_HEIGHT = 11;    // 送るキーの下の PUSH
const int INPUT_GAP = 12;      // ベゼルと入力の間
const int GRILLE_MIN = 40;     // スピーカーの穴（残りの高さ、最低これだけ）
const int LCD_PAD = 10;        // ベゼルの内側（下は 16）
const int LCD_PAD_BOTTOM = 16;
const int CHARACTER_ROW = 56;  // 液晶の下の SANA の行（破線の下）
const int SESSION_CHARACTER_ROW = 40;  // 案を聴いている間
const int LOG_MIN_HEIGHT = 40;  // 案があってもやりとりの欄に残す高さ
const int POLL_MS = 100;
const float CHAT_FONT = 14.0f;
const float CHAT_LINE = 1.6f;  // 行の高さ（字の 1.6 倍）
const float CHIP_PAD_X = 8.0f, CHIP_PAD_Y = 3.0f;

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
  s.setLineSpacing(CHAT_FONT * (CHAT_LINE - 1.0f));
  s.append(text, dotFont(CHAT_FONT), colour);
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

namespace {
// E4: SANA の言葉は液晶にそのまま、先生の言葉は右に寄せた暗い札
const float MESSAGE_GAP = 8.0f;
float chipWidth(float width) { return width * 0.86f; }
float messageHeight(const ChatLog::Message& m, float width) {
  if (m.user) {
    return layoutOf(m.text, chipWidth(width) - CHIP_PAD_X * 2.0f, Colours::white).getHeight() + CHIP_PAD_Y * 2.0f;
  }
  return layoutOf(m.text, width, Colours::white).getHeight();
}
}  // namespace

float ChatLog::contentHeight() const {
  float height = 0.0f;
  for (const auto& m : _messages) {
    height += messageHeight(m, (float)getWidth()) + MESSAGE_GAP;
  }
  return height;
}

void ChatLog::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& wheel) {
  const float hidden = std::max(0.0f, contentHeight() - (float)getHeight());
  const float step = CHAT_FONT * CHAT_LINE * 2.0f;
  const float next = jlimit(0.0f, hidden, _scroll + (wheel.deltaY > 0.0f ? step : wheel.deltaY < 0.0f ? -step : 0.0f));
  if (!exactlyEqual(next, _scroll)) {
    _scroll = next;
    repaint();
  }
}

void ChatLog::paint(Graphics& g) {
  const auto text = colourOf(*this, lightTextColourId);
  const auto faint = colourOf(*this, lightFaintColourId);
  const float fullWidth = (float)getWidth();
  const float hidden = std::max(0.0f, contentHeight() - (float)getHeight());
  _scroll = std::min(_scroll, hidden);
  float bottom = (float)getHeight() + _scroll;
  for (auto it = _messages.rbegin(); it != _messages.rend() && bottom > 0.0f; ++it) {
    if (it->user) {
      const auto layout = layoutOf(it->text, chipWidth(fullWidth) - CHIP_PAD_X * 2.0f, colourOf(*this, lightColourId));
      const float width = std::min(chipWidth(fullWidth), layout.getWidth() + CHIP_PAD_X * 2.0f + 1.0f);
      const float height = layout.getHeight() + CHIP_PAD_Y * 2.0f;
      const Rectangle<float> chip(fullWidth - width, bottom - height, width, height);
      g.setColour(Colours::black.withAlpha(0.4f));
      g.fillRoundedRectangle(chip, 4.0f);
      g.setColour(faint);
      g.drawRoundedRectangle(chip.reduced(0.5f), 4.0f, 1.0f);
      layout.draw(g, chip.reduced(CHIP_PAD_X, CHIP_PAD_Y));
      bottom -= height + MESSAGE_GAP;
    } else {
      const auto layout = layoutOf(it->text, fullWidth, text);
      const float height = layout.getHeight();
      layout.draw(g, {0.0f, bottom - height, fullWidth, height});
      bottom -= height + MESSAGE_GAP;
    }
  }
  // 上や下に隠れた言葉があることを、端をぼかして示す
  const auto background = colourOf(*this, lcdColourId);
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
    b->getProperties().set(PILL_PROPERTY, true);  // E4 の丸い札（選ばれた方は濃く沈んで LED）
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
  // 入力は AiBar が描く暗い溝の上（枠も地も描かない）
  _instruction.setColour(TextEditor::backgroundColourId, Colours::transparentBlack);
  _instruction.setColour(TextEditor::outlineColourId, Colours::transparentBlack);
  _instruction.setColour(TextEditor::focusedOutlineColourId, Colours::transparentBlack);
  _instruction.setColour(TextEditor::shadowColourId, Colours::transparentBlack);
  _instruction.setFont(dotFont(13.0f));
  _instruction.setIndents(10, 8);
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
  _screenButton.setButtonText(L("この画面", "This screen"));
  _screenButton.setTooltip(L("今の画面（", "Change only what this screen shows (") + _targetName +
                           L("）のところだけ変えてもらう", ")"));
  _instruction.setColour(TextEditor::textColourId, colourOf(*this, lightTextColourId));
  _instruction.applyColourToAllText(colourOf(*this, lightTextColourId));
  _screenButton.setToggleState(!_all, dontSendNotification);
  _wholeButton.setToggleState(_all, dontSendNotification);
  _instruction.setTextToShowWhenEmpty(hintFor(scope()), colourOf(*this, lightColourId).withMultipliedAlpha(0.7f));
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
  // [これにする][やめる] は液晶の下の筐体のキー
  for (auto* c : std::initializer_list<Component*>{&_log, &_showPlace, &_original, &_cards[0], &_cards[1], &_cards[2],
                                                   &_lines}) {
    c->setLookAndFeel(screen);
  }
}

void AiBar::setCharacterHeight(int height) {
  _characterHeight = height;
  resized();
}

void AiBar::paint(Graphics& g) {
  // E4: 番号札 5 と筐体に印刷した見出し
  {
    auto caption = _caption.toFloat();
    console::drawNumberTag(g, caption.removeFromLeft(14.0f).withSizeKeepingCentre(14.0f, 14.0f), "5", *this);
    caption.removeFromLeft(5.0f);
    g.setColour(colourOf(*this, silkColourId));
    g.setFont(shellFont(10.5f).withExtraKerningFactor(0.04f));
    g.drawText(L("SANA に頼む・聞く", "ASK SANA"), caption, Justification::centredLeft, true);
  }
  // 液晶（ベゼルの光る輪はなし）。下に破線と SANA の行
  console::drawGlowBezel(g, _screen.toFloat(), *this, -1.0f, false);
  console::drawLcd(g, _lcd.toFloat(), *this, 4.0f);
  if (!_characterArea.isEmpty()) {
    const float y = (float)_characterArea.getY() - (_session.active() ? 3.0f : 5.0f);
    const auto line = colourOf(*this, lightFaintColourId);
    g.setColour(line);
    for (float x = (float)_lcd.getX() + 10.0f; x < (float)_lcd.getRight() - 10.0f; x += 5.0f) {
      g.fillRect(x, y, 3.0f, 1.0f);
    }
  }
  // 入力の溝
  {
    const auto tray = _inputTray.toFloat();
    g.setColour(Colours::white.withAlpha(0.12f));
    g.fillRoundedRectangle(tray.translated(0.0f, 1.0f), 8.0f);
    g.setColour(colourOf(*this, lcdColourId).darker(0.25f));
    g.fillRoundedRectangle(tray, 8.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), 0.0f, tray.getY(), Colours::transparentBlack, 0.0f,
                                     tray.getY() + 6.0f, false));
    g.fillRoundedRectangle(tray, 8.0f);
  }
  // 送るキーの下の PUSH
  g.setColour(colourOf(*this, silkColourId));
  g.setFont(shellFont(7.5f).withExtraKerningFactor(0.12f));
  g.drawText("PUSH", _push, Justification::centred, false);
  // スピーカーの穴と、貼ったステッカー
  if (_grille.getHeight() > 8) {
    console::drawGrille(g, _grille.toFloat(), *this);
    const Rectangle<float> sticker((float)_grille.getRight() - 12.0f - 88.0f, (float)_grille.getBottom() - 26.0f, 88.0f, 18.0f);
    console::drawSticker(g, sticker, String::fromUTF8("CHIP SOUND \xe2\x98\x85"), colourOf(*this, paperColourId),
                         colourOf(*this, inkColourId), 5.0f);
  }
}

void AiBar::resized() {
  // 縦に: 見出し / [この画面][音全体] / 液晶（やりとり・[画面を出す]・案・キャラクター） / 入力欄 (送る)
  // E4: 見出し 16 + 丸い札 22 / ベゼル（液晶: やりとり・破線・SANA の行）/ [これにする][やめる] / 入力の溝 + 送る / スピーカー
  auto area = getLocalBounds().withTrimmedLeft(5).withTrimmedRight(4);  // ベゼルの縁が欄からはみ出さない
  _caption = area.removeFromTop(CAPTION_HEIGHT);
  area.removeFromTop(SP_XS);
  {
    auto row = area.removeFromTop(PILL_HEIGHT);
    const int width = (row.getWidth() - PILL_GAP) / 2;
    _screenButton.setBounds(row.removeFromLeft(width));
    _wholeButton.setBounds(row.removeFromRight(width));
  }
  area.removeFromTop(HEAD_GAP);
  // 下から: スピーカー、入力の行
  const int inputRow = SEND_SIZE + PUSH_HEIGHT;
  const int bezelMin = 200;
  // スピーカーは最大 62。入らないときと、案を聴いている間（案の行に場所を譲る）は出さない
  const int grille = std::min(62, area.getHeight() - bezelMin - INPUT_GAP - inputRow - SP_M);
  _grille = {};
  if (grille >= GRILLE_MIN && !_session.active()) {
    _grille = area.removeFromBottom(grille).withTrimmedLeft(-5).withTrimmedRight(-4);
    area.removeFromBottom(SP_M);
  }
  {
    auto input = area.removeFromBottom(inputRow);
    auto send = input.removeFromRight(SEND_SIZE + 6);
    _send.setBounds(send.removeFromTop(SEND_SIZE).withSizeKeepingCentre(SEND_SIZE, SEND_SIZE));
    _push = send;
    input.removeFromRight(SP_M);
    _inputTray = input.removeFromTop(SEND_SIZE).withSizeKeepingCentre(input.getWidth(), INPUT_HEIGHT);
    _instruction.setBounds(_inputTray.reduced(2, 1));
  }
  area.removeFromBottom(INPUT_GAP);
  if (_session.active()) {
    auto actions = area.removeFromBottom(ACTION_HEIGHT);
    _discard.setBounds(actions.removeFromRight(actions.getWidth() / 2).withTrimmedLeft(SP_XS));
    _apply.setBounds(actions.withTrimmedRight(SP_XS));
    area.removeFromBottom(SP_M);
  }
  _screen = area;
  _lcd = area.withTrimmedLeft(LCD_PAD).withTrimmedRight(LCD_PAD).withTrimmedTop(LCD_PAD).withTrimmedBottom(LCD_PAD_BOTTOM);
  area = _lcd.reduced(SP_M + 2, SP_M);
  // SANA の行（破線の下）
  _characterArea = _characterHeight > 0 ? area.removeFromBottom(std::min(_session.active() ? SESSION_CHARACTER_ROW : CHARACTER_ROW, area.getHeight() / 2)) : Rectangle<int>();
  area.removeFromBottom(_characterArea.isEmpty() ? 0 : _session.active() ? 6 : 10);
  if (_session.active()) {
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
