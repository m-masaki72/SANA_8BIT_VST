/*
  ==============================================================================
    SimpleSteps.h
    「波形をつくる」画面の簡単な編集（G12）。ステップ表の細かい機能（ループの位置、補間、累積、
    パレットの A〜D、自作波形）は画面に出さず、次の操作だけにする:
    - ステップ数: 両レイヤーの空でない行をまとめて 4 / 8 / 16 / 32 にする（型どおりの行は型を作り直す）
    - くり返す / 1 回だけ: 行ごと（くり返すなら行全体をループ、1 回だけならループを外す）
    - 型のタイル: 音量・音程・アルペジオは形、波形は形の名前（パレットの枠は裏で割り当てる）
    - 離す位置（リリース点）: 音量の行の下の番号で 1 つ選ぶ。押している間はその手前で止まり（くり返す行はその手前をくり返し）、
      離すとその先を鳴らす
    - 明るさ: Cutoff の行を一定の値にする（100 = 行を空にしてフィルターを素通り）
    データ（ステップ表・パレット）の形は変えないので、昔の音色もそのまま読める。
  ==============================================================================
*/

#pragma once

#include <vector>

#include "PatchState.h"
#include "StepEdit.h"
#include "StepTable.h"
#include "WavePalette.h"

namespace SimpleSteps {

using StepTable::Row;
using StepTable::RowKind;

// 画面に出す行（Cutoff は「明るさ」のつまみで）
constexpr RowKind ROWS[] = {RowKind::Volume, RowKind::Pitch, RowKind::Wave, RowKind::Arpeggio};
constexpr int ROW_TAB_COUNT = 4;

constexpr int STEP_COUNTS[] = {4, 8, 16, 32};
constexpr int DEFAULT_STEPS = 16;
// 速さ（STEP_SPEED の %）。既定の 1 ステップ = 1/60 秒なら 1 秒に 15 / 30 / 60 / 120 / 240 歩
constexpr float SPEEDS[] = {25.0f, 50.0f, 100.0f, 200.0f, 400.0f};

// 空でない行のいちばん長いステップ数（全部空なら 0）
int stepCount(const Patch::Data& data);
// count に近い段から dir（-1 / +1）だけ動かした段。端なら端のまま
int nextStepCount(int count, int dir);
// 空でない行を全部 count ステップにする（型どおりの行は同じ型を count で作り直す）
void setStepCount(Patch::Data& data, int count);

// 今の速さに近い段から dir だけ動かした段
float nextSpeed(float percent, int dir);
// 速さ 100 % のときの 1 秒の歩数（最初の空でない行の長さから。テンポ同期なら 0）
double baseStepsPerSecond(const Patch::Data& data);

bool loops(const Row& row);
// くり返すなら行全体をループ（リリース点があればその手前まで）。1 回だけならループを外す
void setLoops(Row& row, RowKind kind, bool loop);
// リリース点（-1 = なし）
int releaseStep(const Row& row);
// step をリリース点にする（範囲外・-1 で外す）。くり返す行はリリース点の手前までをくり返す
void setRelease(Row& row, RowKind kind, int step);

// 型のタイル（ja / en の名前とツールチップ）
struct Tile {
  const char* ja;
  const char* en;
};
// Volume / Pitch / Arpeggio の型。Wave は waveTiles
const std::vector<Tile>& tilesFor(RowKind kind);
// 型 index の行を length ステップで作る（「なし」は空の行）
Row makeTile(RowKind kind, int index, int length);
// 行が型どおりなら型の番号（ステップ数は問わない）。どれとも違えば -1
int matchTile(RowKind kind, const Row& row);

// 波形のタイル: 形 1 つで塗る型と、最初だけノイズの「打撃」
const std::vector<Tile>& waveTiles();
// 筆に使える形（waveTiles の最後の「打撃」以外の並び）
Wave::Shape waveTileShape(int index);
int waveTileCount();
// Wave の行をタイルの形にする（length ステップ。パレットも書き換える）
void applyWaveTile(Patch::Layer& layer, int index, int length);
int matchWaveTile(const Patch::Layer& layer);
// step のステップを shape にする。同じ形の枠があれば使い、無ければ行で使っていない枠を書き換える。
// 枠が足りなければ false（何も変えない）
bool paintWave(Patch::Layer& layer, int step, Wave::Shape shape, int length);
// step で鳴る枠（行が空なら A）
const Wave::Slot& slotAt(const Patch::Layer& layer, int step);

// 明るさ（Cutoff の行）: 一定なら値、空なら 100、動いていれば -1
int brightness(const Row& cutoff);
void setBrightness(Row& cutoff, int value, int length);

}  // namespace SimpleSteps
