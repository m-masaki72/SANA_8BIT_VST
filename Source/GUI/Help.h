/*
  ==============================================================================
    Help.h
    チャットのヘルプ（G12）。「ポルタメントってどこ？」のような質問には AI へ送らずにここで答え、
    答えの場所（画面と箱）を返す。チャットはその場所を「画面を出す」ボタンで開く。
    - 質問らしい文（？・どこ・とは・使い方 など）で、話題の言葉を含むときに答える
    - AI の音作りでは変えない設定（鳴らし方・ポルタメント・チューニング・ベンド幅）は質問らしくなくても答える
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <optional>

#include "FlowMap.h"

namespace sana_gui::Help {

struct Answer {
  String topic;  // 話題の名前（テスト用の英語のキー）
  String text;
  Screen screen = Screen::Count;  // 開く画面（Count = 開く画面なし）
  Box box = Box::Count;           // 枠で示す箱（Count = なし）
  int layer = -1;                 // 波形の画面で開くレイヤー（-1 = 今のまま）

  bool hasPlace() const { return screen != Screen::Count; }
};

// 質問らしい文か
bool looksLikeQuestion(const String& text);
// 答えられる質問なら答え（AI へ送るべき文なら nullopt）
std::optional<Answer> answer(const String& text);
// 話題のキーの一覧（テスト用）
StringArray topics();

}  // namespace sana_gui::Help
