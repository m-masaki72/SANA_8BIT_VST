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
class EditorGUI : public AudioProcessorEditor, public Button::Listener {
 public:
  static constexpr int BASE_WIDTH = 960;
  static constexpr int BASE_HEIGHT = 540;  // 鍵盤を除いた高さ
  static constexpr int KEY_HEIGHT = 80;

  enum class Page { Oscillator, Effects, Layer };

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
  Page _page = Page::Oscillator;

  Content _content;
  MidiKeyboardComponent _keyboard;
  PageButton _oscillatorButton;
  PageButton _effectsButton;
  PageButton _layerButton;
  TextButton _viewButton{"View"};
  TextButton _undoButton{"Undo"};
  TextButton _redoButton{"Redo"};
  sana_gui::PresetBar _presetBar;
  sana_gui::AiBar _aiBar;

  // 下の帯（どのページでも共通）
  ScopeComponent<float> _scope;
  sana_gui::CharacterView _character;
  bool _voiceAvailable = false;  // Standalone のときだけ声を出せる
  // ページ
  sana_gui::OscillatorPage _oscillatorPage;
  sana_gui::EffectsPage _effectsPage;
  sana_gui::LayerPage _layerPage;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorGUI)
};
