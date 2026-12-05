/*
  ==============================================================================

    StepTableState.h
    ステップ表の保存形（ValueTree）と、オーディオスレッドへのロックなしの受け渡し。
    設計は docs/V3_AI_PRESET_PLAN.md §2.6。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <memory>
#include <vector>

#include "StepTable.h"

namespace StepTable {

// Table ⇔ ValueTree。ValueTree は UndoManager で取り消せる編集の土台になる
//   <STEP_TABLE>
//     <ROW kind="Volume" steps="15,12,8" loopStart="-1" loopEnd="-1" releasePoint="2"
//          interpolation="1" mode="0" tempoSync="0" ms="16.67" division="16"/>
//     ...
juce::ValueTree toValueTree(const Table& table);

// 知らない行・壊れた値は無視し、最後に sanitize する（どんな入力でも安全な表になる）
Table fromValueTree(const juce::ValueTree& tree);

const juce::Identifier& tableType();
juce::String rowName(RowKind kind);

// メッセージスレッドで作った表を、オーディオスレッドへロックなしで渡す。
// - publish() はメッセージスレッドから。新しい表へポインタを差し替え、使われなくなった古い表をここで解放する
// - acquire() はオーディオスレッドから、ブロックの頭で 1 回。返した表は次の acquire() まで解放されない
// オーディオスレッドではメモリの確保・解放をしない
class Handoff {
 public:
  Handoff();
  ~Handoff();

  void publish(std::unique_ptr<Table> table);
  const Table* acquire();

  // 解放待ちの古い表の数（テスト用）
  size_t retainedCount() const { return _retained.size(); }

 private:
  void collectGarbage();

  std::atomic<Table*> _current{nullptr};
  std::atomic<Table*> _inUse{nullptr};
  std::vector<std::unique_ptr<Table>> _retained;  // メッセージスレッドだけが触る
  juce::CriticalSection _publishLock;             // publish どうし（メッセージスレッド内）の保護
};

}  // namespace StepTable
