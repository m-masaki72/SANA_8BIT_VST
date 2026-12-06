/*
  ==============================================================================
    RowPresets.h
    行の型（GUI 計画 §5.4・G6）: Volume なら Lead / Pluck / Pad / Tremolo のように、押すと行をまるごと置き換える名前付きの形。
    形は StepEdit のテンプレートで作る（長さ・強さを固定したもの）。今の行が型と同じなら、その型の名前を出す。
  ==============================================================================
*/

#pragma once

#include <vector>

#include "StepEdit.h"
#include "StepTable.h"

namespace RowPresets {

struct Preset {
  const char* name;
  const char* description;  // ツールチップ
  StepEdit::Shape shape;
  int length;
  float strength;
};

// その行の型（画面に並べる順）。Wave の行には無い（波形のタイルを使う）
std::vector<Preset> presetsFor(StepTable::RowKind kind);

// 型で行を作る。ステップの長さ・補間は current から引き継ぐ
StepTable::Row make(StepTable::RowKind kind, const Preset& preset, const StepTable::Row& current);

// 今の行がどの型と同じか（ステップ・ループ・リリース点・モード）。どれでもなければ -1（Custom）
int match(StepTable::RowKind kind, const StepTable::Row& row);

}  // namespace RowPresets
