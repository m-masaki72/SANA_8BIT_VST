#pragma once

#include <JuceHeader.h>

#include <atomic>

#include "GUI/AiBar.h"
#include "GUI/Character.h"
#include "GUI/Console.h"
#include "GUI/EditorSettings.h"
#include "GUI/FlowMap.h"
#include "GUI/Pages.h"
#include "GUI/PresetBar.h"
#include "GUI/Theme.h"

class PluginProcessor;

// ≡ の 3 本線を描くメニューボタン（⚙ の字はフォントによって「...」に化けるので描く）
class MenuButton : public TextButton {
 public:
  MenuButton() { setTitle("Menu"); }

  void paintButton(Graphics& g, bool highlighted, bool down) override {
    TextButton::paintButton(g, highlighted, down);
    // 15x12 の丸い端の 3 本線（キーが沈んだぶん下げる）
    const auto area = getLocalBounds().toFloat().withTrimmedBottom(3.0f).translated(0.0f, down ? 2.0f : 0.0f)
                          .withSizeKeepingCentre(15.0f, 12.0f);
    g.setColour(findColour(TextButton::textColourOffId));
    for (int i = 0; i < 3; ++i) {
      const float y = area.getY() + 1.0f + 5.0f * (float)i;
      g.drawLine(area.getX() + 1.0f, y, area.getRight() - 1.0f, y, 2.0f);
    }
  }
};

// G12 の画面。部品はすべて等倍（BASE_WIDTH × 高さ）の content に並べ、content ごと拡大縮小する
//   上: ≡・戻す・やり直す・プリセット
//   左: いまの音の流れ（FlowMap）  真ん中: タブ（波形をつくる / レイヤー / エフェクト / 設定）と画面、下に「いま触っている」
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
  String statusLine() const { return sana_gui::L("いま触っている: ", "Now touching: ") + _statusLine.getText(); }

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
  // 押すとカチッと鳴る部品か（効くボタンと流れの図の箱）
  static bool makesClickSound(const Component& component);

 private:
  // 筐体（背景）を描く入れ物
  class Content : public Component {
   public:
    std::function<void(Graphics&)> onPaint;
    void paint(Graphics& g) override;
  };

  // 筐体の面・溝・くぼみ・液晶を描く（Content の座標）
  void paintShell(Graphics& g);
  void layoutContent();
  // 下の帯の小さな液晶（字の長さに合わせて伸びる）
  void layoutStatus();
  // 画面の枠の上に出す名前（DOT MATRIX ・ L1 など）
  String screenCaption() const;
  void showMenu();
  void updateAiTarget();
  void setStatus(const String& text, Box focus);
  void parameterValueChanged(int, float) override {}
  void parameterGestureChanged(int parameterIndex, bool starting) override;
  void timerCallback() override { updateStatus(); }
  // キーを押した・離したときのカチッ（Standalone で設定がオンのときだけ）
  void mouseDown(const MouseEvent& e) override;
  void mouseUp(const MouseEvent& e) override;

  // 部品より先に作り、部品より後に消す
  sana_gui::SanaLookAndFeel _lookAndFeel;
  // 液晶の中（ページ・チャット・下の帯）の色
  sana_gui::SanaLookAndFeel _screenLookAndFeel{sana_gui::DEFAULT_THEME, sana_gui::Surface::Screen};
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
  sana_gui::console::Keyboard _keyboard;
  MenuButton _menuButton;
  TextButton _undoButton{sana_gui::L("戻す", "Undo")};
  TextButton _redoButton{sana_gui::L("やり直す", "Redo")};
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
  sana_gui::console::ScreenGlass _pageGlass, _aiGlass;  // いちばん上に重ねる
  Rectangle<int> _header, _flowTray, _tabBadge, _pageScreen, _pageLcd, _footer, _statusLcd, _statusCaption, _slot, _brand;
  bool _voiceAvailable = false;  // Standalone のときだけ声を出せる
  bool _clickPressed = false;    // 押す音を鳴らした（離すときはボタンが無効・隠れになっていても鳴らす）

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorGUI)
};
