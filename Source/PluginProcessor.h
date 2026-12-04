#pragma once

#include <JuceHeader.h>
#include "BaseAudioProcessor.h"
#include "DSP/DspUtils.h"
#include "DSP/SynthParameters.h"
#include "GUI/ScopeComponent.hpp"

class PluginProcessor : public BaseAudioProcessor {
 public:
  PluginProcessor ();
  ~PluginProcessor ();
  
  AudioProcessorEditor* createEditor() override;

  // プリセット用関数
  int getNumPrograms() override;
  int getCurrentProgram() override;
  void setCurrentProgram(int index) override;
  const String getProgramName(int index) override;

  void prepareToPlay(double sampleRate, std::int32_t samplesPerBlock) override;
  void processBlock(AudioBuffer<float>&, MidiBuffer&) override;
  
  void getStateInformation(MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  double getTailLengthSeconds() const override;

  // 現在の Voicing で使われるボイス数（テスト・デバッグ用）
  std::int32_t getNumActiveVoices() const;
  
  MidiKeyboardState& getKeyboardState() { return keyboardState; }
  AudioBufferQueue<float>& getAudioBufferQueue() { return scopeDataQueue; }

  const StringArray SWEEP_SWITCH {"OFF", "Positive", "Negative"};
  const StringArray VOICING_SWITCH {"POLY", "MONO", "PORTAMENTO"};

  ChipOscillatorParameters chipOscParameters;
  SweepParameters sweepParameters;
  VibratoParameters vibratoParameters;
  VoicingParameters voicingParameters;
  OptionsParameters optionsParameters;
  WaveformMemoryParameters waveformMemoryParameters;
  MidiEchoParameters midiEchoParameters;
  FilterParameters filterParameters;
  PresetsParameters presetsParameters;
  WavePatternParameters wavePatternParameters;

 private:
  void initProgram();
  bool isPolyMode() const;
  void addVoice(Synthesiser& target);
  static float clippingFunction(float inputValue);
  void initEffecters(dsp::ProcessSpec& spec);
  void processFilters(dsp::ProcessContextReplacing<float>& context);

  // POLY 用 / MONO・PORTAMENTO 用。ボイスは prepareToPlay で確保し、切替時に作り直さない
  Synthesiser polySynth;
  Synthesiser monoSynth;
  bool wasPolyMode = true;
  MidiBuffer emptyMidi;

  // preset index
  std::int32_t currentProgIndex = 0;

  // アップサンプリング用の作業バッファ（オーディオスレッドで確保しないようメンバに持つ）
  AudioBuffer<float> upSampleBuffer;
  MidiBuffer upMidi;

  // フィルタ係数の再計算を変化時のみに抑えるための状態
  float lastHicutFreq = -1.0f;
  float lastLowcutFreq = -1.0f;
  bool wasHicutEnabled = false;
  bool wasLowcutEnabled = false;

  //アンチエイリアスフィルタ用
  antiAliasFilter antiAliasFilter;

  // DSPエフェクト，クリッパー，ドライブ，フィルタ
  dsp::WaveShaper<float> clipper;
  dsp::Gain<float> drive;
  dsp::ProcessorDuplicator<dsp::IIR::Filter<float>,
                           dsp::IIR::Coefficients<float>>
      hicutFilter;
  dsp::ProcessorDuplicator<dsp::IIR::Filter<float>,
                           dsp::IIR::Coefficients<float>>
      lowcutFilter;

  // GUI上のキーボードコンポーネントで生成されたMIDI情報を保持しておくオブジェクト.
  // MIDIキーボードの状態を同期するためのステートオブジェクト
  MidiKeyboardState keyboardState;

  // スコープパネルに波形を表示するためのデータバッファ
  AudioBufferQueue<float> scopeDataQueue;
  ScopeDataCollector<float> scopeDataCollector;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor )
};
