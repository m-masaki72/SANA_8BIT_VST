/*
  ==============================================================================
    AiBar.h
    AI バー（§3）: JSON 貼付・貼り付け用プロンプトのコピー・変更範囲のチップ・
    案の聴き比べ [元][1][2][3]・差分プレビュー・適用・全部破棄。
    指示文の入力と「生成」はサーバー（ステップ 6）で足す。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../AiSession.h"

class PluginProcessor;

namespace sana_gui {

class AiBar : public Component {
 public:
  explicit AiBar(PluginProcessor& processor);
  ~AiBar() override;

  // 変更範囲（PresetFormat::Scope の組み合わせ）。チップを押すと onScopeChanged で知らせる
  void setScope(int scope);
  int scope() const { return _scope; }
  std::function<void(int)> onScopeChanged;

  // 貼り付けた文字を読む（JSON 貼付と同じ。テスト用）。戻り値は問題（空なら成功）
  String pasteText(const String& text);
  void select(int index);  // AiSession::ORIGINAL か 0..
  void applySelected();
  void discardAll();
  String promptText();

  AiSession& session() { return _session; }
  String statusText() const { return _status.getText(); }

  void resized() override;
  void paint(Graphics& g) override;

 private:
  void refresh();
  void showMessage(const String& title, const String& text);

  PluginProcessor& _processor;
  AiSession _session;
  int _scope = 15;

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
