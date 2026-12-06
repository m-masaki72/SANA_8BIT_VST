/*
  ==============================================================================
    AiBar.h
    右の AI パネル（GUI 計画 §6・G3）: Target（開いている箱。All で全部）・Request・Generate・
    Proposals の聴き比べ [Original][1][2][3]・差分プレビュー・適用・全部破棄。下に小さく Paste JSON / Prompt。
    指示文 + [Generate] は SANA AI サーバーへ送る（AiClient、ステップ 6）。届いた答えは JSON 貼付と同じ道を通る。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../AiClient.h"
#include "../AiSession.h"
#include "../DSP/PresetFormat.h"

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

class AiBar : public Component, private Timer {
 public:
  explicit AiBar(PluginProcessor& processor);
  ~AiBar() override;

  // 相手（Target）: 開いている箱の変更範囲（PresetFormat::Scope）と表示名。All がオンなら全部を変えてよい
  void setTarget(int scope, const String& name);
  void setAll(bool all);
  bool all() const { return _all; }
  int scope() const { return _all ? (int)PresetFormat::SCOPE_ALL : _target; }
  String targetName() const { return _all ? String("Everything") : _targetName; }
  // All のボタンを押したとき
  std::function<void(bool)> onAllChanged;

  // キャラクター用の出来事: 生成を始めた・案を選んだ（text = 説明）・生成に失敗した（text = AiClient の code）
  enum class Event { Started, Selected, Failed };
  std::function<void(Event, const String&)> onAiEvent;

  // 貼り付けた文字を読む（JSON 貼付と同じ。テスト用）。戻り値は問題（空なら成功）
  String pasteText(const String& text);
  void select(int index);  // AiSession::ORIGINAL か 0..
  void applySelected();
  void discardAll();
  String promptText();

  // 指示文をサーバーへ送る（結果はタイマーで受け取る）。送れなかったら理由を状態欄に出して false
  bool generate(const String& instruction);
  // 届いた結果を読む（タイマーから呼ぶ。テストでは直接呼ぶ）
  void pollClient();
  // テスト用: 送信先とインストール ID の保存先を差し替える
  void setClient(std::unique_ptr<AiClient> client) { _client = std::move(client); }
  void setInstallIdFile(const File& file) { _installIdFile = file; }
  AiClient& client() { return *_client; }
  TextEditor& instructionEditor() { return _instruction; }

  AiSession& session() { return _session; }
  ProposalLines& proposalLines() { return _lines; }
  String statusText() const { return _status.getText(); }

  void resized() override;
  void paint(Graphics& g) override;

 private:
  void refresh();
  void updateTarget();
  void timerCallback() override { pollClient(); }
  void showMessage(const String& title, const String& text);

  PluginProcessor& _processor;
  AiSession _session;
  int _target = PresetFormat::SCOPE_LAYER1;
  String _targetName{"Layer 1"};
  bool _all = false;
  Rectangle<int> _targetRow, _requestCaption, _proposalCaption;
  std::unique_ptr<AiClient> _client = std::make_unique<AiClient>();
  File _installIdFile = AiClient::defaultInstallIdFile();

  TextEditor _instruction;
  TextButton _generate{"Generate"};
  TextButton _paste{"Paste JSON"};
  TextButton _prompt{"Prompt"};
  TextButton _allButton{"All"};
  TextButton _original{"Original"};
  std::array<TextButton, 3> _cards;
  ProposalLines _lines{_session};
  Label _status;
  TextButton _diff{"Diff"};
  TextButton _apply{"Apply"};
  TextButton _discard{"Discard"};

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AiBar)
};

}  // namespace sana_gui
