/*
  ==============================================================================

    StepEdit.h
    ステップ表の編集操作（ペン・直線・コピーと貼り付け・印・形のテンプレート）。
    画面から切り離した関数にしておき、画面（StepTableEditor）と AI の「形」の展開（§4.3）で共用する。
    設計は docs/V3_AI_PRESET_PLAN.md §2.2。

    どの操作も最後に Row::sanitize を通すので、値・印は常に行の範囲に収まる。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <vector>

#include "StepTable.h"

namespace StepEdit {

using StepTable::Row;
using StepTable::RowKind;

constexpr int DEFAULT_LENGTH = 16;  // 空の行に描き始めたときの長さ

const char* rowName(RowKind kind);

// 長さを変える。伸ばした所は直前の値（空の行なら既定値）で埋める。0 で空の行にする
void setLength(Row& row, RowKind kind, int length);

// 1 ステップに値を置く。行より後ろなら行を伸ばす
void setStep(Row& row, RowKind kind, int index, int value);

// (i0, v0) から (i1, v1) まで直線で埋める（ペンでドラッグしたときの隙間埋めにも使う）
void drawLine(Row& row, RowKind kind, int i0, int v0, int i1, int v1);

// [from, to] の値を取り出す（範囲は行の中に切り詰める）
std::vector<int> copyRange(const Row& row, int from, int to);

// at から貼り付ける。足りなければ行を伸ばす（上限 STEP_MAX）
void paste(Row& row, RowKind kind, int at, const std::vector<int>& values);

void setLoop(Row& row, RowKind kind, int start, int end);
void clearLoop(Row& row);
void setRelease(Row& row, RowKind kind, int index);
void clearRelease(Row& row);

// 形のテンプレート。挿入時に長さと強さ（0〜1）だけ決め、行をまるごと置き換える
#define SANA_STEP_SHAPES(X)        \
  X(Adsr, "ADSR", "adsr")         \
  X(Decay, "Decay", "decay")       \
  X(Swell, "Swell", "swell")       \
  X(Tremolo, "Tremolo", "tremolo") \
  X(DelayedStart, "Delayed start", "delayed") \
  X(ArpMajor, "Arp major", "arp_major") \
  X(ArpMinor, "Arp minor", "arp_minor") \
  X(ArpOctave, "Arp octave", "arp_octave") \
  X(PitchUp, "Pitch up", "pitch_up") \
  X(PitchDown, "Pitch down", "pitch_down") \
  X(Wah, "Wah", "wah")

#define SANA_STEP_SHAPE_ENUM(id, label, key) id,
enum class Shape { SANA_STEP_SHAPES(SANA_STEP_SHAPE_ENUM) Count };
#undef SANA_STEP_SHAPE_ENUM

constexpr int SHAPE_COUNT = (int)Shape::Count;

const char* shapeLabel(Shape shape);
// JSON で使う名前（AI の出力の "shape"）
const char* shapeKey(Shape shape);
// 見つからなければ false
bool shapeFromKey(const juce::String& key, Shape& shape);

// その行で意味のある形（画面のメニューに出す順）
std::vector<Shape> shapesFor(RowKind kind);

// 形から行を作る。長さは 1〜STEP_MAX に、強さは 0〜1 に収める。ステップの長さは row の値を引き継ぐ
void applyShape(Row& row, RowKind kind, Shape shape, int length, float strength);

}  // namespace StepEdit
