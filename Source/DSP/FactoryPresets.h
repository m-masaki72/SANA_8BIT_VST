#pragma once
#include <JuceHeader.h>

// ファクトリープリセット（JSON のデータ）。
// v2 からのプリセットは {"name": 名前, "params": {パラメータ ID: 値}} の形で、params は既定値から変える項目だけを持つ。
// V3 のプリセットは {"name": 名前, "preset": PresetFormat の JSON}（書いていない項目は既定値）。
// どれも "category"（メニューのフォルダ名。空なら Factory の直下）を持つ。
// どちらも演奏の設定（発音モード・ポルタメント時間・基準ピッチ・ベンド幅）は変えない。
// 選択肢の値は名前（文字列）で書く（番号はバージョンで変わりうるため）。
namespace FactoryPresets {
int count();
String getName(int index);
// メニューのフォルダ名（Lead / Bass …）。空ならフォルダに入れない
String getCategory(int index);
// メニューに出すフォルダ名の並び。どのプリセットのフォルダ名もこの中にある（テストで確かめる）
StringArray categories();
// プリセットの params。index が範囲外か V3 のプリセットなら空の var
var getParams(int index);
// V3 のプリセットの PresetFormat の JSON。v2 からのプリセットか範囲外なら空の var
var getPreset(int index);
}  // namespace FactoryPresets

// プリセットの値 1 つをパラメータに設定する（ホストに通知する）。
// 選択肢は名前、Bool は true/false、それ以外は数値（範囲外はクランプ）。解釈できない値は設定せず false を返す
bool setParameterFromVar(RangedAudioParameter& param, const var& value);
// 上と同じ解釈で、設定せずに 0..1 の値を返す
bool normalisedFromVar(const RangedAudioParameter& param, const var& value, float& normalised);
// パラメータの今の値を、上で読める形（選択肢は名前、Bool は true/false、数値）にする
var varFromParameter(const RangedAudioParameter& param);
