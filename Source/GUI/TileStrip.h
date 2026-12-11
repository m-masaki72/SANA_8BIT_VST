/*
  ==============================================================================
    TileStrip.h
    型のタイル（GUI 計画 §5.4・G6）: 名前付きのボタンを並べ、今の音と同じ型を点灯（縦は枠で囲む）。どれとも違えば見出しに Custom。
    - 横長なら見出しを左に置いてタイルを横に、縦長なら見出しの下にタイルを縦に積む
    - 押すと onPick(index)。今の型は setCurrent で渡すか、currentProvider を置けば表示中だけ 10 Hz で尋ねる
    エフェクトの型（CIRCUIT / CHORUS / ECHO / REVERB）もここに置く。押すとパラメータをまとめて変える（Undo 1 回）。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "FlowMap.h"
#include "Theme.h"

class PluginProcessor;

namespace sana_gui {

class TileStrip : public Component, private Timer {
 public:
  static constexpr int TILE_HEIGHT = CONTROL_H;
  static constexpr int STRIP_HEIGHT = TILE_HEIGHT;  // 横長のときの高さ（見出しはタイルの左）
  static constexpr float TITLE_FONT = 13.0f;

  explicit TileStrip(String title);
  ~TileStrip() override;

  void setTitle(const String& title);
  void setTiles(const StringArray& names, const StringArray& tooltips = {});
  int tileCount() const { return (int)_tiles.size(); }
  TextButton& tile(int index) { return *_tiles[(size_t)index]; }

  // 今の音と同じ型（-1 = どれでもない）
  void setCurrent(int index);
  int current() const { return _current; }
  String caption() const;  // 見出し（「Preset: Lead」「Preset: Custom」）

  std::function<void(int index)> onPick;
  std::function<int()> currentProvider;
  // true の間は見出しを「オフ」にする（ECHO のように型と別にオン・オフがある箱）
  std::function<bool()> offProvider;

  void paint(Graphics& g) override;
  void paintOverChildren(Graphics& g) override;
  void resized() override;
  void visibilityChanged() override;
  void parentHierarchyChanged() override;

  // 表示中の今の型を読み直す（タイマーから。テストからも）
  void poll();

  // 縦に積む（エフェクトの型）。縦のときに全部のタイルがちょうど入る高さ
  void setVertical(bool vertical);
  // 筐体の型キー（E4 のエフェクト）: 見出しは描かず（ページが筐体に印刷する）、キーを幅いっぱいに並べる
  void setKeys(bool keys);
  bool keys() const { return _keys; }
  int preferredHeight() const;

 private:
  void timerCallback() override { poll(); }
  void updateTimer();
  bool vertical() const { return _vertical; }
  Rectangle<int> titleBounds() const;
  int titleWidth() const;
  void updateToggles();

  String _title;
  int _current = -1;
  bool _off = false;
  bool _vertical = false;
  bool _keys = false;
  std::vector<std::unique_ptr<TextButton>> _tiles;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TileStrip)
};

// エフェクトの型: パラメータ ID → 値（実際の単位。選択肢は番号、オン・オフは 0 / 1）
struct EffectType {
  String name;
  String description;
  std::vector<std::pair<String, float>> values;
  String sub;  // キーの下の小さな字（2A03 など。空なら 1 段）
};

// 箱の型（CIRCUIT / CHORUS / ECHO / REVERB だけ。ほかは空）
std::vector<EffectType> effectTypes(Box box);
// 今のパラメータがどの型と同じか（-1 = Custom）
int matchEffectType(PluginProcessor& p, const std::vector<EffectType>& types);
// 型のパラメータをまとめて変える（Undo 1 回）
void applyEffectType(PluginProcessor& p, Box box, const EffectType& type);
// 箱の型のキー（筐体）。型の無い箱は nullptr
std::unique_ptr<TileStrip> makeEffectTypeStrip(PluginProcessor& p, Box box);

}  // namespace sana_gui
