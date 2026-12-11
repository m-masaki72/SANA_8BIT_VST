/*
  ==============================================================================
    Character.h
    AI キャラクター（§3.2）の頭の中: 演奏・AI の出来事からポーズとセリフを決める。
    時刻は引数で受け取る（テストで時間を進められる）。描画は CharacterView。
    追加の API 呼び出しはしない。話すのは定型セリフ（Resources/character/lines.json）と AI の案の説明だけ。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <deque>
#include <map>

#include "../DSP/PlayMonitor.h"

namespace sana_gui {

enum class Pose { Idle, Thinking, Happy, Surprised, Sleeping };

// 出来事ごとの定型セリフ（1 つの言語）
class CharacterLines {
 public:
  // セリフのある出来事（lines.json の各言語に全部必要）
  static const StringArray& events();
  // json の language（"ja" / "en"）の分。無い言語は "en"
  static CharacterLines fromJson(const String& json, const String& language);
  // 埋め込みの lines.json を OS の言語で読む（日本語なら "ja"、それ以外は "en"）
  static CharacterLines builtIn();
  static String languageFor(const String& osLanguage);

  const StringArray& lines(const String& event) const;
  // 全部の出来事にセリフがある
  bool complete() const;

 private:
  std::map<String, StringArray> _lines;
};

class CharacterBrain {
 public:
  static constexpr double LINE_GAP_MS = 10000.0;  // 演奏への反応どうしの間隔の下限
  static constexpr double PLAYING_LINE_GAP_MS = 20000.0;  // 演奏中はもっと控えめに
  static constexpr double PLAYING_MS = 2000.0;  // 最後の音からこの間は演奏中とみなす
  static constexpr double IDLE_MS = 60000.0;  // 何もしないと眠る
  static constexpr double REACTION_MS = 2500.0;  // 喜ぶ・驚くポーズの長さ
  static constexpr double FAST_WINDOW_MS = 1000.0;
  static constexpr int FAST_NOTES = 8;  // 1 秒にこれだけ弾くと速弾き
  static constexpr float CLIP_PEAK = 1.0f;  // 0 dB

  explicit CharacterBrain(CharacterLines lines, int seed = 1);

  // 最初の 1 回（あいさつ）
  void start(double now);
  // 演奏の様子（タイマーから 30 fps で）
  void update(double now, const PlayMonitor::Snapshot& snapshot);
  // AI バーから: 生成を始めた・案を選んだ（説明を話す。空なら定型セリフ）・失敗した
  void aiStarted(double now);
  void explain(double now, const String& explanation);
  void aiFailed(double now, bool limitReached);

  Pose pose(double now) const;
  // 吹き出しの文（話していなければ空）
  String speech(double now) const;
  // 最後に話した出来事（テスト用。AI の説明なら "explain"）
  const String& lastEvent() const { return _lastEvent; }
  // 話した回数と最後のセリフ（声を鳴らすため。回数が変わったら新しく話した）
  int spoken() const { return _spoken; }
  const String& lastLine() const { return _lastLine; }

  // 押している鍵から和音を判定する: 1 = メジャー、-1 = マイナー、0 = どちらでもない（3 音未満を含む）
  static int chordQuality(const std::bitset<128>& held);

 private:
  // 定型セリフを話す。force でなければ間隔の下限を守る
  bool say(double now, const String& event, Pose reaction, bool force);
  void speak(double now, const String& text, Pose reaction);

  CharacterLines _lines;
  Random _random;
  bool _started = false;
  bool _thinking = false;
  bool _sleeping = false;
  Pose _reaction = Pose::Idle;
  double _reactionUntil = 0.0;
  String _speech;
  double _speechUntil = 0.0;
  double _lastLineAt = -1.0e9;
  double _lastActivityAt = 0.0;  // 最後の音か AI の操作
  double _lastNoteAt = -1.0e9;
  bool _seenNotes = false;
  std::uint32_t _noteOns = 0;
  std::deque<std::pair<double, std::uint32_t>> _recentNotes;
  std::uint32_t _lastChord = 0;  // 最後に反応した和音（音名の集合）
  String _lastEvent;
  String _lastLine;
  int _spoken = 0;
};

// キャラクターの絵と吹き出し。見えている間だけ 30 fps のタイマーで PlayMonitor を読み、CharacterBrain を進める。
// 絵は仮のドット絵（20×20 の横長の携帯ゲーム機）。正式な絵に差し替えるときは sprite() の中身だけを替える
class CharacterView : public Component, private Timer {
 public:
  static constexpr int FPS = 30;
  static constexpr int SPRITE_SIZE = 20;

  CharacterView(PlayMonitor& monitor, CharacterLines lines);
  ~CharacterView() override;

  CharacterBrain& brain() { return _brain; }
  // テスト用: 時計を差し替える（ミリ秒）
  void setClock(std::function<double()> clock) { _clock = std::move(clock); }
  // タイマー 1 回分（テストでは直接呼ぶ）
  void tick();
  double now() const { return _clock(); }
  // 見えている間だけ動く（テスト用）
  bool running() const { return isTimerRunning(); }
  // 絵が変わって描き直した回数（テスト用。変わらない tick では描き直さない）
  int redrawCount() const { return _redraws; }
  // 新しく話したとき（tick の中から）。声を鳴らすのに使う
  std::function<void(const String&)> onSpeak;

  // ポーズとコマ（0..）の絵。'.' = 透明、'o' = 枠、'k' = 箱、's' = 画面、'g' = 画面のつや、'n' = つまみ、'a' = アンテナ、'e' = 顔、'm' = 舌・スピーカー、'c' = ほお
  static StringArray sprite(Pose pose, int frame);
  static int frameCount(Pose pose);

  void paint(Graphics& g) override;
  void visibilityChanged() override;

 private:
  void timerCallback() override { tick(); }

  PlayMonitor& _monitor;
  CharacterBrain _brain;
  std::function<double()> _clock = [] { return Time::getMillisecondCounterHiRes(); };
  double _now = 0.0;
  int _heard = 0;
  String _drawn;  // いま描いてある絵（ポーズ・コマ・せりふ）。同じなら描き直さない
  int _redraws = 0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CharacterView)
};

}  // namespace sana_gui
