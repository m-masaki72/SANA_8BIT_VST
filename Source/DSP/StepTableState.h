/*
  ==============================================================================

    StepTableState.h
    ステップ表の保存形（ValueTree）。オーディオスレッドへの受け渡しは Handoff.h。
    設計は docs/V3_AI_PRESET_PLAN.md §2.6。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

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

}  // namespace StepTable
