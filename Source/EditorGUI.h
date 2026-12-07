#pragma once

#include <JuceHeader.h>

#include <atomic>

#include "GUI/AiBar.h"
#include "GUI/Character.h"
#include "GUI/EditorSettings.h"
#include "GUI/FlowMap.h"
#include "GUI/Pages.h"
#include "GUI/PresetBar.h"
#include "GUI/Theme.h"

class PluginProcessor;

// G12 の画面。部品はすべて等倍（BASE_WIDTH × 高さ）の content に並べ、content ごと拡大縮小する
//   上: ⚙・Undo・Redo・プリセット
//   左: いまの音の流れ（FlowMap）  真ん中: タブ（波形をつくる / レイヤー / エフェクト）と画面、下に「いま触っている」
//   右: SANA とのチャット（AiBar）と、その下のキャラクター
class EditorGUI : public AudioProcessorEditor, private AudioProcessorParameter::Listener, private Timer {
 public:
  static constexpr int BASE_WIDTH = 960;
  static constexpr int BASE_HEIGHT = 540;  // 鍵盤を除いた高さ
  static constexpr int KEY_HEIGHT = 80;

  using Box = sana_gui::Box;
  using Screen = sana_gui::Screen;

  // settingsFile: 画面の設定を読み書きするファイル（テストでは一時ファイルを渡す）
  explicit EditorGUI(PluginProcessor& p, File settingsFile = sana_gui::EditorSettings::defaultFile());
  ~EditorGUI() override;
  void paint(Graphics& g) override;
  void resized() override;

  const sana_gui::EditorSettings& settings() const { return _settings; }
  // 設定を画面に反映してファイルに保存する
  void applySettings(const sana_gui::EditorSettings& settings);

  // 画面を替える（Settings は ⚙ / チャットから）
  void showScreen(Screen screen);
  Screen currentScreen() const { return _screen; }
  // 流れの図の箱を押したときと同じ: その箱の画面を開いて枠を付ける
  void showBox(Box box);
  // ヘルプの答えの場所を開く
  void showPlace(const sana_gui::Help::Answer& answer);
  // 下の「いま触っている」を書き直す（タイマーから。テストでは直接呼ぶ）
  void updateStatus();
  String statusLine() const { return _statusLine.getText(); }

  sana_gui::Places& places() { return _places; }
  sana_gui::FlowMap& flowMap() { return _flowMap; }
  sana_gui::WavePage& wavePage() { return _wavePage; }
  sana_gui::LayerPage& layerPage() { return _layerPage; }
  sana_gui::EffectsPage& effectsPage() { return _effectsPage; }
  sana_gui::SettingsPage& settingsPage() { return _settingsPage; }
  sana_gui::PresetBar& presetBar() { return _presetBar; }
  sana_gui::AiBar& aiBar() { return _aiBar; }
  sana_gui::CharacterView& character() { return _character; }
  TextButton& tabButton(int index) { return _tabs[(size_t)index]; }

  // 鍵盤の有無を含めた等倍の大きさ
  static Rectangle<int> baseBounds(const sana_gui::EditorSettings& settings);

 private:
  // 背景を描く入れ物
  class Content : public Component {
   public:
    void paint(Graphics& g) override;
  };

  void layoutContent();
  void showMenu();
  void updateAiTarget();
  void setStatus(const String& text, Box focus);
  void parameterValueChanged(int, float) override {}
  void parameterGestureChanged(int parameterIndex, bool starting) override;
  void timerCallback() override { updateStatus(); }

  // 部品より先に作り、部品より後に消す
  sana_gui::SanaLookAndFeel _lookAndFeel;
  PluginProcessor& _processor;
  File _settingsFile;
  sana_gui::EditorSettings _settings;
  sana_gui::Places _places;
  Screen _screen = Screen::Wave;
  Screen _lastTab = Screen::Wave;
  std::atomic<int> _touched{-1};  // いちばん最近つまみを掴んだパラメータ（音声以外のスレッドからも来る）
  int _shownTouched = -1;
  String _shownValue;

  Content _content;
  MidiKeyboardComponent _keyboard;
  TextButton _menuButton{String::fromUTF8("⚙")};
  TextButton _undoButton{"Undo"};
  TextButton _redoButton{"Redo"};
  sana_gui::PresetBar _presetBar;
  std::array<TextButton, sana_gui::TAB_COUNT> _tabs;
  sana_gui::FlowMap _flowMap;
  sana_gui::WavePage _wavePage;
  sana_gui::LayerPage _layerPage;
  sana_gui::EffectsPage _effectsPage;
  sana_gui::SettingsPage _settingsPage;
  Label _statusLine;
  sana_gui::AiBar _aiBar;
  sana_gui::CharacterView _character;
  bool _voiceAvailable = false;  // Standalone のときだけ声を出せる

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorGUI)
};
