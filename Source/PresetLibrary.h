/*
  ==============================================================================
    PresetLibrary.h
    自作の音色のフォルダ（書類フォルダの SANA_8bit_VST/Presets/）。1 音色 = 1 つの JSON ファイル（PresetFormat）。
    ◀▶ はファクトリープリセット → 自作の音色の順に巡る（位置は 0 からの通し番号）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class PresetLibrary {
 public:
  static constexpr int64 FILE_SIZE_MAX = 1024 * 1024;

  explicit PresetLibrary(File directory = defaultDirectory()) : _directory(std::move(directory)) {}
  static File defaultDirectory();
  const File& directory() const { return _directory; }

  // 自作の音色（*.json）を名前順に
  Array<File> userPresets() const;

  // その名前で保存するときのファイル（名前が空なら File()）
  File fileFor(const String& name) const;

  // 保存する（同じ名前は上書き）。書いたファイルを返し、失敗したら File()
  File save(const String& name, const var& json) const;

  // 読む。読めない・JSON でない・大きすぎるときは void
  static var read(const File& file);

  // ◀▶ の位置: factoryCount 未満はファクトリープリセットの番号、それ以降は userPresets() の順
  static int positionOf(int factoryIndex, const File& userFile, int factoryCount, const Array<File>& users);
  static int wrap(int position, int factoryCount, const Array<File>& users);

 private:
  File _directory;
};
