/*
  ==============================================================================

    EditorSettings.h
    画面の設定（拡大率・テーマ・スコープと鍵盤の表示・AI の変更範囲）。音色やホストの状態には入れず、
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
  ThemeId theme = sana_gui::DEFAULT_THEME;
  bool showScope = true;
  bool showKeyboard = true;
  bool showCharacter = true;  // AI キャラクター（§3.2）
  bool characterVoice = true;  // キャラクターのピコピコ声（Standalone だけ）
  bool aiAll = false;  // AI に全部を変えさせる（オフなら開いている箱だけ）
  int moreBoxes = 0;  // 「▸ More」を開いている箱（ビット = Box の番号）

  bool moreOpen(int box) const { return box >= 0 && box < 31 && (moreBoxes & (1 << box)) != 0; }
  void setMoreOpen(int box, bool open);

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
