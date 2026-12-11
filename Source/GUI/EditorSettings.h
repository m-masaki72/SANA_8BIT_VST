/*
  ==============================================================================

    EditorSettings.h
    画面の設定（拡大率・テーマ・鍵盤の表示・キャラクターの声・AI の変更範囲）。音色やホストの状態には入れず、
    ユーザーごとのファイル（userApplicationData/SANA_8bit_VST/editor.xml）に置く。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "Theme.h"

namespace sana_gui {

struct EditorSettings {
  static constexpr float MIN_SCALE = 0.75f;
  static constexpr float MAX_SCALE = 2.0f;

  float scale = 1.0f;
  bool showKeyboard = true;
  bool characterVoice = true;  // キャラクターのピコピコ声（Standalone だけ）
  bool clickSound = true;      // キーを押したときのカチッという音（Standalone だけ）
  bool aiAll = true;  // AI に音全体を変えさせる（オフなら今の画面だけ。既定は音全体）
  ThemeId theme = DEFAULT_THEME;  // 筐体の色（CONSOLE_THEMES のどれか）

  bool operator==(const EditorSettings& other) const;
  bool operator!=(const EditorSettings& other) const { return !(*this == other); }

  std::unique_ptr<XmlElement> toXml() const;
  // 足りない値・範囲外の値は既定値や範囲の端にする
  static EditorSettings fromXml(const XmlElement* xml);

  static File defaultFile();
  // ファイルが無い・壊れているときは既定値
  static EditorSettings load(const File& file);
  // 一時ファイルに書いてから置き換える
  bool save(const File& file) const;
};

}  // namespace sana_gui
