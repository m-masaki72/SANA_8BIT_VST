/*
  ==============================================================================

    Pages.h
    エディタの右側に出すページ。ページごとに 1 つの Component にまとめ、表示の切り替えはページ単位で行う。
    左の列（オシレータとスコープ）はどのページでも共通なのでエディタが持つ。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "ParametersComponent.h"

class PluginProcessor;

namespace sana_gui {

// 波形メモリとウェーブパターン
class WavePage : public Component {
 public:
  explicit WavePage(PluginProcessor& p);
  void resized() override;

 private:
  WaveformMemoryParametersComponent _waveformMemory;
  WavePatternsComponent _wavePatterns;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WavePage)
};

// ビブラート・スイープ・エコー・フィルタ・発音・オプション
class EffectsPage : public Component {
 public:
  explicit EffectsPage(PluginProcessor& p);
  void resized() override;

 private:
  VibratoParametersComponent _vibrato;
  SweepParametersComponent _sweep;
  MidiEchoParametersComponent _echo;
  FilterParametersComponent _filter;
  VoicingParametersComponent _voicing;
  OptionsParametersComponent _options;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsPage)
};

}  // namespace sana_gui
