/*
  ==============================================================================
    AiPrompt.h
    貼り付け用プロンプト（サーバーなしで AI を使う: §5 ステップ 5）。
    今の音色・変更範囲・応答のスキーマを入れた指示文を作る。先生はこれを AI のチャットに貼り、
    最後に作りたい音を書き足す。返ってきた JSON を AI バーの「JSON 貼付」で読む。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class PluginProcessor;

namespace AiPrompt {

// 変更範囲（PresetFormat::Scope の組み合わせ）を文にする
juce::String scopeText(int scope);
// 貼り付け用プロンプトの全文（最後は "Request:" で終わる）
juce::String build(PluginProcessor& processor, int scope);

}  // namespace AiPrompt
