/*
  ==============================================================================
    AiPrompt.h
    AI への指示文（§4.1）。system プロンプトはサーバー（server/）と貼り付け用プロンプトで同じ文を使い、
    schema/system_prompt.txt に書き出してサーバーが読む（AiSessionTests がずれを検出）。
    貼り付け用プロンプト = system プロンプト + 応答のスキーマ + user メッセージ（変更範囲・今の音色・指示文）。
    先生はこれを AI のチャットに貼り、最後に作りたい音を書き足す。返ってきた JSON を AI バーの「JSON 貼付」で読む。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class PluginProcessor;

namespace AiPrompt {

// サーバーと共通の system プロンプト
juce::String systemPrompt();
// 変更範囲（PresetFormat::Scope の組み合わせ）を文にする
juce::String scopeText(int scope);
// user メッセージ（server/src/prompt.ts の userMessage と同じ形）
juce::String userMessage(int scope, const juce::var& preset, const juce::String& instruction);
// 貼り付け用プロンプトの全文（最後は "Request:\n" で終わる）
juce::String build(PluginProcessor& processor, int scope);

}  // namespace AiPrompt
