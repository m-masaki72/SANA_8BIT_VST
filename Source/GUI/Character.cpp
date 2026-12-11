#include "Character.h"

#include <optional>

#include "BinaryData.h"
#include "Theme.h"

namespace sana_gui {

namespace {
const double SPEECH_BASE_MS = 3000.0;
const double SPEECH_PER_CHAR_MS = 80.0;
const double SPEECH_MAX_MS = 9000.0;

// 音名（0〜11）の集合
std::uint32_t pitchClasses(const std::bitset<128>& held) {
  std::uint32_t mask = 0;
  for (size_t note = 0; note < held.size(); ++note) {
    if (held[note]) {
      mask |= 1u << (note % 12);
    }
  }
  return mask;
}

bool hasTriad(std::uint32_t mask, int root, int third) {
  const auto has = [mask](int pc) { return (mask & (1u << (pc % 12))) != 0; };
  return has(root) && has(root + third) && has(root + 7);
}
}  // namespace

const StringArray& CharacterLines::events() {
  static const StringArray names{"hello", "thinking", "done",  "chordMajor", "chordMinor", "fast",
                                 "clip",  "sleep",    "wake",  "limit",      "error"};
  return names;
}

CharacterLines CharacterLines::fromJson(const String& json, const String& language) {
  CharacterLines result;
  const auto root = JSON::parse(json);
  auto table = root.getProperty(Identifier(language), {});
  if (!table.isObject()) {
    table = root.getProperty("en", {});
  }
  for (const auto& event : events()) {
    if (const auto* list = table.getProperty(Identifier(event), {}).getArray()) {
      auto& lines = result._lines[event];
      for (const auto& line : *list) {
        if (line.isString() && line.toString().isNotEmpty()) {
          lines.add(line.toString());
        }
      }
    }
  }
  return result;
}

String CharacterLines::languageFor(const String& osLanguage) {
  return osLanguage.startsWithIgnoreCase("ja") ? "ja" : "en";
}

CharacterLines CharacterLines::builtIn() {
  return fromJson(String::fromUTF8(BinaryData::lines_json, BinaryData::lines_jsonSize),
                  languageFor(SystemStats::getUserLanguage()));
}

const StringArray& CharacterLines::lines(const String& event) const {
  static const StringArray none;
  const auto it = _lines.find(event);
  return it == _lines.end() ? none : it->second;
}

bool CharacterLines::complete() const {
  for (const auto& event : events()) {
    if (lines(event).isEmpty()) {
      return false;
    }
  }
  return true;
}

CharacterBrain::CharacterBrain(CharacterLines lines, int seed) : _lines(std::move(lines)), _random(seed) {}

int CharacterBrain::chordQuality(const std::bitset<128>& held) {
  if (held.count() < 3) {
    return 0;
  }
  const auto mask = pitchClasses(held);
  // いちばん低い音を根音とみなせるなら、それを優先する（転回形は他の根音で拾う）
  int bass = 0;
  while (!held[(size_t)bass]) {
    ++bass;
  }
  bass %= 12;
  if (hasTriad(mask, bass, 4)) return 1;
  if (hasTriad(mask, bass, 3)) return -1;
  for (int root = 0; root < 12; ++root) {
    if (hasTriad(mask, root, 4)) return 1;
  }
  for (int root = 0; root < 12; ++root) {
    if (hasTriad(mask, root, 3)) return -1;
  }
  return 0;
}

void CharacterBrain::start(double now) {
  if (_started) {
    return;
  }
  _started = true;
  _lastActivityAt = now;
  say(now, "hello", Pose::Happy, true);
}

void CharacterBrain::update(double now, const PlayMonitor::Snapshot& snapshot) {
  start(now);
  // 新しく弾いた音（最初の 1 回は数え始めるだけ）
  std::uint32_t added = 0;
  if (_seenNotes) {
    added = snapshot.noteOns - _noteOns;
  }
  _seenNotes = true;
  _noteOns = snapshot.noteOns;
  if (added > 0) {
    _lastNoteAt = _lastActivityAt = now;
    _recentNotes.emplace_back(now, added);
    if (_sleeping) {
      _sleeping = false;
      say(now, "wake", Pose::Happy, true);
      return;
    }
  }
  while (!_recentNotes.empty() && _recentNotes.front().first < now - FAST_WINDOW_MS) {
    _recentNotes.pop_front();
  }

  if (snapshot.peak > CLIP_PEAK) {
    say(now, "clip", Pose::Surprised, false);
    return;
  }

  const int quality = chordQuality(snapshot.held);
  const auto chord = quality == 0 ? 0u : pitchClasses(snapshot.held);
  if (snapshot.held.count() < 3) {
    _lastChord = 0;  // 離したら同じ和音にもまた反応する
  } else if (quality != 0 && chord != _lastChord) {
    _lastChord = chord;
    if (say(now, quality > 0 ? "chordMajor" : "chordMinor", Pose::Happy, false)) {
      return;
    }
  }

  std::uint32_t recent = 0;
  for (const auto& [at, count] : _recentNotes) {
    recent += count;
  }
  if (recent >= (std::uint32_t)FAST_NOTES && say(now, "fast", Pose::Happy, false)) {
    _recentNotes.clear();
    return;
  }

  if (!_thinking && !_sleeping && now - _lastActivityAt >= IDLE_MS && snapshot.held.none()) {
    _sleeping = true;
    say(now, "sleep", Pose::Sleeping, true);
  }
}

void CharacterBrain::aiStarted(double now) {
  start(now);
  _thinking = true;
  _sleeping = false;
  _lastActivityAt = now;
  say(now, "thinking", Pose::Thinking, true);
}

void CharacterBrain::explain(double now, const String& explanation) {
  start(now);
  _thinking = false;
  _sleeping = false;
  _lastActivityAt = now;
  if (explanation.trim().isEmpty()) {
    say(now, "done", Pose::Happy, true);
    return;
  }
  speak(now, explanation.trim(), Pose::Happy);
  _lastEvent = "explain";
}

void CharacterBrain::aiFailed(double now, bool limitReached) {
  start(now);
  _thinking = false;
  _lastActivityAt = now;
  say(now, limitReached ? "limit" : "error", Pose::Surprised, true);
}

bool CharacterBrain::say(double now, const String& event, Pose reaction, bool force) {
  if (!force) {
    const double gap = now - _lastNoteAt < PLAYING_MS ? PLAYING_LINE_GAP_MS : LINE_GAP_MS;
    if (now - _lastLineAt < gap) {
      return false;
    }
  }
  const auto& lines = _lines.lines(event);
  if (lines.isEmpty()) {
    return false;
  }
  // 同じセリフを続けて言わない
  int index = _random.nextInt(lines.size());
  if (lines.size() > 1 && lines[index] == _lastLine) {
    index = (index + 1 + _random.nextInt(lines.size() - 1)) % lines.size();
  }
  speak(now, lines[index], reaction);
  _lastEvent = event;
  return true;
}

void CharacterBrain::speak(double now, const String& text, Pose reaction) {
  _speech = _lastLine = text;
  ++_spoken;
  _speechUntil = now + jmin(SPEECH_MAX_MS, SPEECH_BASE_MS + SPEECH_PER_CHAR_MS * text.length());
  _lastLineAt = now;
  _reaction = reaction;
  _reactionUntil = now + REACTION_MS;
}

Pose CharacterBrain::pose(double now) const {
  if (_thinking) return Pose::Thinking;
  if (_sleeping) return Pose::Sleeping;
  if (now < _reactionUntil && _reaction != Pose::Thinking && _reaction != Pose::Sleeping) return _reaction;
  return Pose::Idle;
}

String CharacterBrain::speech(double now) const { return now < _speechUntil || _thinking ? _speech : String(); }

namespace {
// 仮のドット絵: チップの体にアンテナが 1 本。顔（目と口）はポーズごとに 10×5 を重ねる
const char* const BODY[CharacterView::SPRITE_SIZE] = {
    "........m.......",  //
    "........o.......",  //
    "........o.......",  //
    "...oooooooooo...",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "..obbbbbbbbbbo..",  //
    "...oooooooooo...",  //
    "....o.o..o.o....",  //  足（左右対称）
    "................",  //
};
const float BUBBLE_FONT = 13.0f;
const int FACE_X = 3;
const int FACE_Y = 5;
const int FACE_W = 10;
const int FACE_H = 5;

struct Face {
  const char* rows[FACE_H];
};
const Face FACE_IDLE{{"..........", "..e....e..", "..e....e..", ".c......c.", "....mm...."}};
const Face FACE_BLINK{{"..........", "..........", "..e....e..", ".c......c.", "....mm...."}};
const Face FACE_HAPPY{{"..........", "..e....e..", ".e.e..e.e.", ".c.m..m.c.", "....mm...."}};
const Face FACE_SURPRISED{{".ee....ee.", ".ee....ee.", "..........", "....mm....", "....mm...."}};
const Face FACE_THINK{{"...e....e.", "...e....e.", "..........", ".c......c.", ".....mmm.."}};
const Face FACE_SLEEP{{"..........", "..........", ".ee....ee.", "..........", ".....m...."}};

const Face& faceFor(Pose pose, int frame) {
  switch (pose) {
    case Pose::Idle: return frame == 1 ? FACE_BLINK : FACE_IDLE;
    case Pose::Happy: return FACE_HAPPY;
    case Pose::Surprised: return FACE_SURPRISED;
    case Pose::Thinking: return FACE_THINK;
    case Pose::Sleeping: return FACE_SLEEP;
  }
  return FACE_IDLE;
}

// コマを替える間隔（ミリ秒）
double frameMs(Pose pose) {
  switch (pose) {
    case Pose::Happy: return 180.0;
    case Pose::Surprised: return 90.0;
    case Pose::Thinking: return 400.0;
    case Pose::Sleeping: return 900.0;
    case Pose::Idle: break;
  }
  return 1600.0;
}
}  // namespace

int CharacterView::frameCount(Pose pose) {
  switch (pose) {
    case Pose::Thinking: return 3;
    case Pose::Idle:
    case Pose::Happy:
    case Pose::Surprised:
    case Pose::Sleeping: break;
  }
  return 2;
}

StringArray CharacterView::sprite(Pose pose, int frame) {
  const int count = frameCount(pose);
  frame = ((frame % count) + count) % count;
  StringArray rows;
  for (const auto* row : BODY) {
    rows.add(row);
  }
  const auto& face = faceFor(pose, frame);
  for (int y = 0; y < FACE_H; ++y) {
    auto row = rows[FACE_Y + y];
    for (int x = 0; x < FACE_W; ++x) {
      if (face.rows[y][x] != '.') {
        row = row.replaceSection(FACE_X + x, 1, String::charToString((juce_wchar)face.rows[y][x]));
      }
    }
    rows.set(FACE_Y + y, row);
  }
  // 動き: 喜ぶと跳ねる・驚くと震える・考えるとアンテナが光る・眠るとアンテナが消える
  if (pose == Pose::Happy && frame == 1) {
    rows.remove(0);
    rows.add(String::repeatedString(".", SPRITE_SIZE));
  } else if (pose == Pose::Surprised) {
    for (int y = 0; y < rows.size(); ++y) {
      rows.set(y, frame == 0 ? rows[y].substring(1) + "." : "." + rows[y].dropLastCharacters(1));
    }
  } else if (pose == Pose::Thinking) {
    const char tip[] = "meb";
    rows.set(0, String("........") + String::charToString((juce_wchar)tip[frame]) + String("......."));
  } else if (pose == Pose::Sleeping && frame == 1) {
    rows.set(0, String::repeatedString(".", SPRITE_SIZE));
  }
  return rows;
}

CharacterView::CharacterView(PlayMonitor& monitor, CharacterLines lines)
    : _monitor(monitor), _brain(std::move(lines), (int)Time::currentTimeMillis()) {
  setInterceptsMouseClicks(false, false);
}

CharacterView::~CharacterView() { stopTimer(); }

void CharacterView::visibilityChanged() {
  if (isVisible()) {
    startTimerHz(FPS);
  } else {
    stopTimer();
  }
}

void CharacterView::tick() {
  _now = _clock();
  _brain.update(_now, _monitor.take());
  if (_brain.spoken() != _heard) {
    _heard = _brain.spoken();
    if (onSpeak) {
      onSpeak(_brain.lastLine());
    }
  }
  // 30 fps で回すが、描き直すのは絵が変わったときだけ（筐体のガラスと LCD を毎回描かない）
  const auto pose = _brain.pose(_now);
  const auto drawn = String((int)pose) + "|" + String((int)std::fmod(_now / frameMs(pose), 1.0e6)) + "|" + _brain.speech(_now);
  if (drawn != _drawn) {
    _drawn = drawn;
    ++_redraws;
    repaint();
  }
}

void CharacterView::paint(Graphics& g) {
  const auto pose = _brain.pose(_now);
  const int frame = (int)std::fmod(_now / frameMs(pose), 1.0e6);
  const auto rows = sprite(pose, frame);

  auto area = getLocalBounds().reduced(SP_M, SP_S);
  const int pixel = jmax(1, area.getHeight() / SPRITE_SIZE);
  const auto spriteArea =
      area.removeFromLeft(pixel * SPRITE_SIZE).withSizeKeepingCentre(pixel * SPRITE_SIZE, pixel * SPRITE_SIZE);

  const auto background = colourOf(*this, backgroundColourId);
  const auto outline = colourOf(*this, panelOutlineColourId);
  const auto accent = colourOf(*this, accentColourId);
  const auto text = colourOf(*this, panelTitleColourId);
  const auto colourFor = [&](juce_wchar c) -> std::optional<Colour> {
    switch (c) {
      case 'o': return text;
      case 'b': return accent;
      case 'e': return background;
      case 'm': return background.interpolatedWith(text, 0.3f);
      case 'c': return accent.interpolatedWith(Colours::red, 0.35f);
      default: return std::nullopt;
    }
  };
  for (int y = 0; y < rows.size(); ++y) {
    for (int x = 0; x < rows[y].length(); ++x) {
      if (const auto colour = colourFor(rows[y][x])) {
        g.setColour(*colour);
        g.fillRect(spriteArea.getX() + x * pixel, spriteArea.getY() + y * pixel, pixel, pixel);
      }
    }
  }
  if (pose == Pose::Sleeping) {
    g.setColour(text);
    g.setFont(smallFont(FONT_SMALL));
    g.drawText(frame == 0 ? "z" : "Z", spriteArea.getRight() - pixel * 3, spriteArea.getY(), pixel * 3, pixel * 3,
               Justification::centred);
  }

  auto speech = _brain.speech(_now);
  if (speech.isEmpty()) {
    return;
  }
  if (pose == Pose::Thinking) {
    speech += String::repeatedString(".", frame % 3 + 1);
  }
  // 吹き出しは字の行数ぶんの高さにして、キャラクターの縦の真ん中にそろえる
  auto room = area.withTrimmedLeft(SP_M + SP_S);
  const auto font = smallFont(BUBBLE_FONT);
  AttributedString attributed;
  attributed.append(speech, font, text);
  attributed.setWordWrap(AttributedString::byWord);
  TextLayout layout;
  layout.createLayout(attributed, (float)(room.getWidth() - SP_M * 2));
  const int textHeight = (int)std::ceil(layout.getHeight());
  const auto bubble =
      room.withSizeKeepingCentre(room.getWidth(), std::min(room.getHeight(), textHeight + SP_S * 2 + SP_XS * 2))
          .toFloat();
  const auto fill = background.interpolatedWith(outline, 0.4f);  // 背景から浮くように
  g.setColour(fill);
  g.fillRect(bubble.reduced(SanaLookAndFeel::PIXEL));
  // 吹き出しのしっぽ（キャラクターの方へ）
  const float tailY = bubble.getCentreY();
  Path tail;
  tail.addTriangle(bubble.getX() - 7.0f, tailY, bubble.getX() + 1.0f, tailY - 6.0f, bubble.getX() + 1.0f, tailY + 6.0f);
  g.fillPath(tail);
  drawPixelFrame(g, bubble, outline);
  g.setColour(text);
  g.setFont(font);
  g.drawFittedText(speech, bubble.reduced((float)SP_M, (float)SP_S).toNearestInt(), Justification::centredLeft, 5, 0.8f);
}

}  // namespace sana_gui
