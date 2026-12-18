/*
  ==============================================================================
    AiSession.h
    AI の案（最大 3 つ）の聴き比べ（§3 の AI バー）。
    案を読むときの音色を「元」として覚え、案は Undo の履歴に残さず仮に当てて鳴らす。
    適用は元に戻してから Undo 1 回分として当て直すので、適用 → Undo で元へ完全に戻る。
    メッセージスレッドから使う。
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "DSP/PresetFormat.h"

class PluginProcessor;

class AiSession {
 public:
  // 差分プレビューの区分（§3: 3 段に分けて表示）
  enum Section { SECTION_OSCILLATOR = 0, SECTION_EFFECTS, SECTION_LAYERS, SECTION_COUNT };
  static juce::String sectionName(int section);

  struct Proposal {
    PresetFormat::Result result;
    // 区分ごとの「項目: 前 → 後」の行
    std::array<juce::StringArray, SECTION_COUNT> changes;
    // 変わるステップ行（レイヤー, 行）。AI パネルの小さな線に使う
    std::vector<std::pair<int, StepTable::RowKind>> rows;
    // 変わる項目の数（行・パレット・パラメータ）
    int changeCount() const;
    bool hasChanges(int section) const { return !changes[(size_t)section].isEmpty(); }
    // プレビュー全体（区分ごとの変更と棄却した項目）
    juce::String previewText() const;
  };

  static constexpr int ORIGINAL = -1;

  explicit AiSession(PluginProcessor& processor);
  // 聴き比べの途中なら元に戻す
  ~AiSession();

  // AI の応答（3 案）か 1 案の差分を読む。今の音色を元にし、scope の外は棄却する。
  // 読めなければ何もせず問題を返す（空なら成功）。前の聴き比べは元に戻して捨てる
  juce::String load(const juce::var& json, int scope);
  juce::String loadText(const juce::String& text, int scope);

  bool active() const { return !_proposals.empty(); }
  int size() const { return (int)_proposals.size(); }
  // 最後の load で、今の音と何も変わらないので外した案の数
  int droppedUnchanged() const { return _droppedUnchanged; }
  const Proposal& proposal(int index) const { return _proposals[(size_t)index]; }
  // 今鳴らしている案（ORIGINAL は元）
  int auditioning() const { return _auditioning; }
  // 読んだときの元の音（パッチ）
  const Patch::Data& original() const { return _originalPatch; }

  // 案を仮に当てる（ORIGINAL で元に戻す）。Undo の履歴には残さない
  void audition(int index);
  // 案を Undo 1 回分として当てて聴き比べを終える
  bool apply(int index);
  // 元に戻して聴き比べを終える（試聴の後で触った値はそのまま）
  void discard();
  // 試聴中にパッチの編集やプリセットの読み込みで音色が変わったか（そうなら元には戻さない）
  bool overtaken() const;
  // 元に戻さずに聴き比べを終える
  void forget();

 private:
  // 自分が置いた値のまま残っているものだけを元に戻す
  void restoreOriginal();
  // 今のパッチとつまみを「自分が置いた値」として覚える
  void rememberPlaced();
  Proposal describe(PresetFormat::Result result) const;

  PluginProcessor& _processor;
  std::vector<Proposal> _proposals;
  int _droppedUnchanged = 0;
  Patch::Data _originalPatch;
  std::vector<std::pair<juce::AudioProcessorParameter*, float>> _originalParams;
  juce::ValueTree _placedPatch;
  std::vector<float> _placedParams;
  juce::String _presetName;
  juce::File _presetFile;
  int _auditioning = ORIGINAL;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AiSession)
};
