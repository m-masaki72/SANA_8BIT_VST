#pragma once

#include <JuceHeader.h>
#include "GUI/AiBar.h"
#include "GUI/Character.h"
#include "GUI/EditorSettings.h"
#include "GUI/Pages.h"
#include "GUI/PresetBar.h"
#include "GUI/ParametersComponent.h"
#include "GUI/ScopeComponent.hpp"
#include "GUI/Theme.h"

class PluginProcessor;

// 部品はすべて等倍の大きさ（BASE_WIDTH × 高さ）の content に並べ、content ごと拡大縮小する
class EditorGUI : public AudioProcessorEditor {
 public:
  static constexpr int BASE_WIDTH = 960;
  static constexpr int BASE_HEIGHT = 540;  // 鍵盤を除いた高さ
  static constexpr int KEY_HEIGHT = 80;

  using Box = sana_gui::Box;

  // settingsFile: 画面の設定を読み書きするファイル（テストでは一時ファイルを渡す）
  explicit EditorGUI(PluginProcessor& p, File settingsFile = sana_gui::EditorSettings::defaultFile());
  ~EditorGUI() override;
  void paint(Graphics& g) override;
  void resized() override;

  const sana_gui::EditorSettings& settings() const { return _settings; }
  // 設定を画面に反映してファイルに保存する
  void applySettings(const sana_gui::EditorSettings& settings);

  // 通り道の帯で選んでいる箱と、その画面
  Box currentBox() const { return _box; }
  void showBox(Box box);
  sana_gui::SignalFlowBar& flowBar() { return _flowBar; }
  // L1・L2 以外の箱の画面（L1・L2 は nullptr）
  sana_gui::PanelPage* boxPage(Box box) { return _boxPages[(size_t)box].get(); }
  sana_gui::OscillatorPage& oscillatorPage() { return _oscillatorPage; }
  sana_gui::PresetBar& presetBar() { return _presetBar; }
  sana_gui::AiBar& aiBar() { return _aiBar; }
  sana_gui::CharacterView& character() { return _character; }

  // 鍵盤の有無を含めた等倍の大きさ
  static Rectangle<int> baseBounds(const sana_gui::EditorSettings& settings);

 private:
  // 背景と版表示を描く入れ物
  class Content : public Component {
   public:
    void paint(Graphics& g) override;
  };

  void layoutContent();
  void showViewMenu();

  // 部品より先に作り、部品より後に消す
  sana_gui::SanaLookAndFeel _lookAndFeel;
  File _settingsFile;
  sana_gui::EditorSettings _settings;
  Box _box = Box::Layer1;

  Content _content;
  MidiKeyboardComponent _keyboard;
  TextButton _viewButton{"View"};
  TextButton _undoButton{"Undo"};
  TextButton _redoButton{"Redo"};
  sana_gui::PresetBar _presetBar;
  sana_gui::AiBar _aiBar;
  sana_gui::SignalFlowBar _flowBar;

  // 下の帯（どのページでも共通）
  ScopeComponent<float> _scope;
  sana_gui::CharacterView _character;
  bool _voiceAvailable = false;  // Standalone のときだけ声を出せる
  // 箱ごとの画面: L1・L2 は _oscillatorPage（レイヤーを替える）、ほかは _boxPages
  sana_gui::OscillatorPage _oscillatorPage;
  std::array<std::unique_ptr<sana_gui::PanelPage>, sana_gui::BOX_COUNT> _boxPages;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorGUI)
};
