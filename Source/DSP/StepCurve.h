/*
  ==============================================================================
    StepCurve.h
    線エディタ（GUI 計画 §5.3 案 4・G5）の点（キーフレーム）⇔ ステップ行の変換。純粋な関数だけ。
    点と点の間の埋め方は Linear / Curve / Step。点は GUI だけのもので、保存・AI・音の処理は今まで通りステップ行。
    行を開くときは fromSteps で点を間引く（render すると元の行に必ず戻る点だけを残す）。
  ==============================================================================
*/

#pragma once

#include <vector>

#include "StepTable.h"

namespace StepCurve {

enum class Segment { Linear, Curve, Step };

struct Key {
  int step = 0;
  int value = 0;
  Segment segment = Segment::Linear;  // この点から次の点までの埋め方

  bool operator==(const Key& other) const {
    return step == other.step && value == other.value && segment == other.segment;
  }
};

// Arp と Wave は段（ホールド）だけ
bool holdsOnly(StepTable::RowKind kind);
const char* segmentName(Segment segment);

// 点 → length ステップの値（範囲に収める）。点が無ければ空。最初の点より前は最初の値、最後より後は最後の値
std::vector<int> render(const std::vector<Key>& keys, int length, StepTable::RowKind kind);
// 行 → 点（間引く）。render(fromSteps(s), s.size(), kind) == s
std::vector<Key> fromSteps(const std::vector<int>& steps, StepTable::RowKind kind);
// ▦ Steps: 全部のステップを点にする
std::vector<Key> everyStep(const std::vector<int>& steps, StepTable::RowKind kind);

}  // namespace StepCurve
