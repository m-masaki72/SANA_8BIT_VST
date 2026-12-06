/*
  ==============================================================================
    AiBar.h
    AI バー（§3）: JSON 貼付・貼り付け用プロンプトのコピー・変更範囲のチップ・
    案の聴き比べ [元][1][2][3]・差分プレビュー・適用・全部破棄。
    指示文 + [Generate] は SANA AI サーバーへ送る（AiClient、ステップ 6）。届いた答えは JSON 貼付と同じ道を通る。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../AiClient.h"
#include "../AiSession.h"

class PluginProcessor;

namespace sana_gui {

class AiBar : public Component, private Timer {
 public:
  explicit AiBar(PluginProcessor& processor);
  ~AiBar() override;

  // 変更範囲（PresetFormat::Scope の組み合わせ）。チップを押すと onScopeChanged で知らせる
  void setScope(int scope);
  int scope() const { return _scope; }
  std::function<void(int)> onScopeChanged;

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
  String statusText() const { return _status.getText(); }

  void resized() override;
  void paint(Graphics& g) override;

 private:
  void refresh();
  void timerCallback() override { pollClient(); }
  void showMessage(const String& title, const String& text);

  PluginProcessor& _processor;
  AiSession _session;
  int _scope = 15;
  std::unique_ptr<AiClient> _client = std::make_unique<AiClient>();
  File _installIdFile = AiClient::defaultInstallIdFile();

  TextEditor _instruction;
  TextButton _generate{"Generate"};
  TextButton _paste{"Paste JSON"};
  TextButton _prompt{"Prompt"};
  std::array<TextButton, 4> _chips;
  TextButton _original{"Orig"};
  std::array<TextButton, 3> _cards;
  Label _status;
  TextButton _diff{"Diff"};
  TextButton _apply{"Apply"};
  TextButton _discard{"Discard"};

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AiBar)
};

}  // namespace sana_gui
