/*
  ==============================================================================
    AiBar.h
    右の SANA とのチャット（G12）。上に相手の切り替え「この画面（X）」/「音全体」、真ん中にやりとり、
    案が届いたら [元の音][1][2][3] と案の線・[適用][やめる]、いちばん下に入力欄と [送る]。
    - 送った文が質問（「ポルタメントはどこ？」）なら Help がその場で答え、場所があれば [画面を出す]（onShowPlace）
    - それ以外は SANA AI サーバーへ（AiClient）。届いた答えは JSON 貼付と同じ道を通る
    プロンプトのコピーと JSON の貼り付けはエディタの ⚙ から（promptText / pasteText）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <vector>

#include "../AiClient.h"
#include "../AiSession.h"
#include "../DSP/PresetFormat.h"
#include "Help.h"

class PluginProcessor;

namespace sana_gui {

// 提案ごとに、変わるステップ行だけを小さな線で並べる（元の線は薄く、提案の線は強調色）。押すとその案を試し弾き
class ProposalLines : public Component {
 public:
  static constexpr int ROW_HEIGHT = 30;
  static constexpr int NUMBER_WIDTH = 16;
  static constexpr int CELL_WIDTH = 50;

  explicit ProposalLines(const AiSession& session) : _session(session) {}

  std::function<void(int index)> onPick;
  // 1 案の行に出す線の数（入りきらない分は「+n」）
  int cellsPerRow() const;
  // 案 index の行の場所（無ければ空）
  Rectangle<int> proposalBounds(int index) const;
  int proposalAt(Point<int> position) const;

  void paint(Graphics& g) override;
  void mouseDown(const MouseEvent& e) override;

 private:
  const AiSession& _session;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProposalLines)
};

// やりとりの吹き出し（新しいものを下に。入りきらない古いものはホイールでさかのぼる）
class ChatLog : public Component {
 public:
  struct Message {
    bool user = false;
    String text;
  };
  static constexpr int MAX_MESSAGES = 40;

  void add(Message message);
  const std::vector<Message>& messages() const { return _messages; }
  void paint(Graphics& g) override;
  void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
  // 下からさかのぼった量（px。0 = いちばん新しいところ）
  float scroll() const { return _scroll; }
  // 全部の吹き出しの高さ（px）
  float contentHeight() const;

 private:
  std::vector<Message> _messages;
  float _scroll = 0.0f;
};

class AiBar : public Component, private Timer {
 public:
  explicit AiBar(PluginProcessor& processor);
  ~AiBar() override;

  // 相手: 今の画面の変更範囲（PresetFormat::Scope）と表示名。「音全体」なら全部を変えてよい
  void setTarget(int scope, const String& name);
  void setAll(bool all);
  bool all() const { return _all; }
  int scope() const { return _all ? (int)PresetFormat::SCOPE_ALL : _target; }
  String targetName() const { return _all ? L("音全体", "Everything") : _targetName; }
  // 相手のボタンを押したとき
  std::function<void(bool)> onAllChanged;

  // キャラクター用の出来事: 生成を始めた・案を選んだ（text = 説明）・生成に失敗した（text = AiClient の code）
  enum class Event { Started, Selected, Failed };
  std::function<void(Event, const String&)> onAiEvent;
  // ヘルプの答えの [画面を出す]
  std::function<void(const Help::Answer&)> onShowPlace;

  // 入力欄から送る: 質問ならヘルプで答え、それ以外は generate。戻り値は何かしたか
  bool send(const String& text);
  // 貼り付けた文字を読む（JSON 貼付と同じ。テスト用）。戻り値は問題（空なら成功）
  String pasteText(const String& text);
  void select(int index);  // AiSession::ORIGINAL か 0..
  void applySelected();
  void discardAll();
  // 試聴中に音色が別の操作で変わっていたら、元に戻さずに案を捨てる（エディターが定期的に呼ぶ）
  void dropIfOvertaken();
  String promptText();

  // 指示文をサーバーへ送る（結果はタイマーで受け取る）。送れなかったら理由を言って false
  bool generate(const String& instruction);
  // 届いた結果を読む（タイマーから呼ぶ。テストでは直接呼ぶ）
  void pollClient();
  // テスト用: 送信先とインストール ID の保存先を差し替える
  void setClient(std::unique_ptr<AiClient> client) { _client = std::move(client); }
  void setInstallIdFile(const File& file) { _installIdFile = file; }
  AiClient& client() { return *_client; }
  TextEditor& instructionEditor() { return _instruction; }
  TextButton& showPlaceButton() { return _showPlace; }
  TextButton& applyButton() { return _apply; }
  TextButton& screenButton() { return _screenButton; }
  TextButton& wholeButton() { return _wholeButton; }
  const std::optional<Help::Answer>& lastAnswer() const { return _answer; }

  AiSession& session() { return _session; }
  ProposalLines& proposalLines() { return _lines; }
  ChatLog& log() { return _log; }
  // SANA が最後に言ったこと
  String statusText() const { return _status; }
  // SANA として言う（チャットに出す）
  void say(const String& text);

  // 液晶の中の部品（チャット・案・適用…）に使う LookAndFeel（nullptr で戻す）
  void setScreenLookAndFeel(LookAndFeel* screen);
  // 液晶の下に空けるキャラクターの高さ
  void setCharacterHeight(int height);
  // 画面（ベゼル込み）・液晶・キャラクターの場所（この部品の座標）
  Rectangle<int> screenBounds() const { return _screen; }
  Rectangle<int> screenLcd() const { return _lcd; }
  Rectangle<int> characterBounds() const { return _characterArea; }
  // 並べ直したとき（ガラスとキャラクターを合わせる）
  std::function<void()> onLayout;

  void resized() override;
  void lookAndFeelChanged() override { updateTarget(); }  // テーマが変わったら案内の色も引き直す
  void paint(Graphics& g) override;

 private:
  void refresh();
  void updateTarget();
  void timerCallback() override { pollClient(); }
  String loadAnswer(const String& text, int scope);

  PluginProcessor& _processor;
  AiSession _session;
  int _target = PresetFormat::SCOPE_LAYER1;
  String _targetName{"Layer 1"};
  bool _all = true;  // 既定は音全体（EditorSettings::aiAll と同じ）
  int _requestScope = 0;          // 送ったときの変更範囲（答えはこれで読む）
  bool _dropPendingResult = false;  // 送信中に JSON を貼ったら、届いた答えは捨てる
  String _status;
  uint32_t _explained = 0;  // 説明をチャットに残した案（1 ビット 1 案。読み込むたびに 0）
  std::optional<Help::Answer> _answer;
  std::unique_ptr<AiClient> _client = std::make_unique<AiClient>();
  File _installIdFile = AiClient::defaultInstallIdFile();
  // E4 の右の欄: 見出し / 液晶（ベゼル込み _screen）/ 入力の溝 / 送るキーの PUSH / スピーカー
  Rectangle<int> _caption, _screen, _lcd, _characterArea, _inputTray, _push, _grille;
  int _characterHeight = 110;

  TextButton _screenButton, _wholeButton;
  ChatLog _log;
  TextButton _showPlace;
  TextButton _original;
  std::array<TextButton, 3> _cards;
  ProposalLines _lines{_session};
  TextButton _apply, _discard;
  TextEditor _instruction;
  TextButton _send;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AiBar)
};

}  // namespace sana_gui
