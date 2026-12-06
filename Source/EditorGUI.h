#pragma once

#include <JuceHeader.h>
#include "GUI/EditorSettings.h"
#include "GUI/Pages.h"
#include "GUI/ParametersComponent.h"
#include "GUI/ScopeComponent.hpp"
#include "GUI/Theme.h"

class PluginProcessor;

// 部品はすべて等倍の大きさ（BASE_WIDTH × 高さ）の content に並べ、content ごと拡大縮小する
class EditorGUI : public AudioProcessorEditor, public Button::Listener {
 public:
  static constexpr int BASE_WIDTH = 960;
  static constexpr int BASE_HEIGHT = 540;  // 鍵盤を除いた高さ
  static constexpr int KEY_HEIGHT = 80;

  enum class Page { Wave, Effects };

  // settingsFile: 画面の設定を読み書きするファイル（テストでは一時ファイルを渡す）
  explicit EditorGUI(PluginProcessor& p, File settingsFile = sana_gui::EditorSettings::defaultFile());
  ~EditorGUI() override;
  void paint(Graphics& g) override;
  void resized() override;
  void buttonClicked(Button* button) override;

  const sana_gui::EditorSettings& settings() const { return _settings; }
  // 設定を画面に反映してファイルに保存する
  void applySettings(const sana_gui::EditorSettings& settings);

  Page currentPage() const { return _page; }
  void showPage(Page page);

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
  Page _page = Page::Wave;

  Content _content;
  MidiKeyboardComponent _keyboard;
  PageButton _waveButton;
  PageButton _effectsButton;
  TextButton _viewButton{"View"};

  // 左の列（どのページでも共通）
  ScopeComponent<float> _scope;
  ChipOscillatorComponent _chipOsc;
  // 右側のページ
  sana_gui::WavePage _wavePage;
  sana_gui::EffectsPage _effectsPage;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorGUI)
};
