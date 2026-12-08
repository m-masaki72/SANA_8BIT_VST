/*
  ==============================================================================
    PresetBar.h
    上の帯のプリセット: ◀ 音色名 ▶・保存・開く。◀▶ はファクトリープリセット → 自作の音色の順に巡る。
    音色名を押すと一覧（ファクトリー・自作・フォルダを開く）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../PresetLibrary.h"

class PluginProcessor;

namespace sana_gui {

class PresetBar : public Component, private Timer {
 public:
  explicit PresetBar(PluginProcessor& processor, PresetLibrary library = PresetLibrary());
  ~PresetBar() override;

  // ◀▶（delta = -1 / +1）。読めない自作ファイルは飛ばし、飛ばしたファイル名を返す
  StringArray step(int delta);
  // 通し番号の音色を読む（範囲外は巡回）
  void loadPosition(int position);
  int currentPosition() const;
  // 自作の音色を読む（Undo できる）。戻り値は問題の説明（空なら問題なし）
  String loadUserPreset(const File& file);
  // 今の音色を名前を付けて保存する。書いたファイル（失敗なら File()）
  File saveAs(const String& name);
  // 保存に使う名前（前後の空白を落とし、PRESET_NAME_MAX 文字まで）
  static String savedName(const String& name);

  const PresetLibrary& library() const { return _library; }
  String displayedName() const { return _name.getButtonText(); }

  void resized() override;

 private:
  void timerCallback() override { refresh(); }
  void refresh();
  void showMenu();
  void stepAndReport(int delta);
  // 変更が保存されていなければ、別の音色を読む前に確かめてから then を呼ぶ
  void confirmDiscard(std::function<void()> then);
  void showSaveDialog();
  void confirmAndSave(const String& name);
  void showOpenDialog();
  void showProblems(const String& title, const String& problems);

  PluginProcessor& _processor;
  PresetLibrary _library;
  TextButton _prev{"<"};
  TextButton _name;
  TextButton _next{">"};
  TextButton _save{"Save"};
  TextButton _open{"Open"};
  std::unique_ptr<AlertWindow> _saveWindow;
  std::unique_ptr<FileChooser> _chooser;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBar)
};

}  // namespace sana_gui
