#pragma once

#include <JuceHeader.h>

#include <optional>
#include "BaseAudioProcessor.h"
#include "DSP/DspUtils.h"
#include "DSP/Circuit.h"
#include "DSP/ChannelVolume.h"
#include "DSP/CharacterVoice.h"
#include "DSP/ClickSound.h"
#include "DSP/Chorus.h"
#include "DSP/ReverbFx.h"
#include "DSP/LegacyConversion.h"
#include "DSP/VoiceEngine.h"
#include "DSP/MIDIEcho.h"
#include "DSP/PatchState.h"
#include "DSP/PlayMonitor.h"
#include "DSP/PresetFormat.h"
#include "DSP/SynthParameters.h"
#include "GUI/ScopeComponent.hpp"

class PluginProcessor : public BaseAudioProcessor,
                        private AudioProcessorParameter::Listener,
                        private AsyncUpdater {
 public:
  PluginProcessor ();
  ~PluginProcessor () override;
  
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
  
  // パラメータ ID から探す（見つからなければ nullptr）
  RangedAudioParameter* findParameter(const String& id);
  MidiKeyboardState& getKeyboardState() { return keyboardState; }
  AudioBufferQueue<float>& getAudioBufferQueue() { return scopeDataQueue; }
  // キャラクターが見る演奏の様子（押している鍵・音の数・ピーク）
  PlayMonitor& getPlayMonitor() { return playMonitor; }
  // キャラクターのピコピコ声（Standalone のときだけ出力に足す）
  CharacterVoice& getCharacterVoice() { return characterVoice; }
  ClickSound& getClickSound() { return clickSound; }
  bool voiceEnabled() const { return wrapperType == wrapperType_Standalone; }

  // ステップ表と波形パレット（Undo・保存の対象）。音はいつもパッチから鳴らす。
  // v2 のつまみ（ADSR・Sweep・Color・Wave Pattern・波形メモリ）を動かすと、レイヤー 1 をつまみから作り直す
  Patch::State& getPatch() { return patch; }
  // 今のつまみを変換したパッチ（レイヤー 1。レイヤー 2 は今のパッチのまま）
  Patch::Data patchFromKnobs();
  // 今のつまみからレイヤー 1 を作り直す（Undo の履歴は消す。メッセージスレッドから）
  void usePatch();

  // 音色の名前（ファクトリープリセットの名前か、自作の音色の名前）。状態に保存する。
  // 自作の音色のファイルは ◀▶ の位置を決めるためだけに持つ（保存しない）
  String getPresetName() const {
    const ScopedLock sl(presetLock);
    return presetName;
  }
  File getPresetFile() const {
    const ScopedLock sl(presetLock);
    return presetFile;
  }
  // 読んだ・保存した音色として覚え直す（以後の変更で isModified になる）
  void setPresetSource(const String& name, const File& file);
  // 最後に読んだ・保存した時から音が変わったか（音色名の「*」と、切り替える前の確認に使う）
  bool isModified();
  // ファクトリープリセットを読む（同じ番号でも読み直す。Undo の履歴は消す）
  void loadFactoryPreset(int index);
  // 今の音色を共通形式（JSON）の全項目にする
  var presetJson(const String& name);
  // 共通形式の JSON を当てる（Undo の 1 操作。メッセージスレッドから）。
  // full なら書いていない項目は既定値に戻す（プリセット）。そうでなければ差分
  PresetFormat::Result applyPreset(const var& json, bool full, const String& undoName);
  // 読むだけ（今の音色を土台にする）。適用は applyDecoded（Undo 1 回分）
  PresetFormat::Result decodePreset(const var& json, const PresetFormat::Options& options);
  void applyDecoded(const PresetFormat::Result& result, const String& undoName);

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
  LayerParameters layer1Parameters{0};
  LayerParameters layer2Parameters{1};
  std::array<LayerParameters*, LAYER_COUNT> layerParameters() { return {&layer1Parameters, &layer2Parameters}; }
  // レイヤー 2 のビブラート（レイヤー 1 は vibratoParameters。v1/v2 のビブラートはレイヤー 1 だけ）
  VibratoParameters vibrato2Parameters;
  CircuitParameters circuitParameters;
  ChorusParameters chorusParameters;
  ReverbParameters reverbParameters;

 private:
  void resetSoundToDefaults();
  bool isPolyMode() const;
  void addVoice(Synthesiser& target);
  // いちばん新しく鳴り始めたボイスのステップ位置を PlayMonitor へ（SEQUENCE の再生位置）
  void publishSteps(Synthesiser& synth) noexcept;
  static float clippingFunction(float inputValue);
  void initEffecters(dsp::ProcessSpec& spec);
  void processFilters(dsp::ProcessContextReplacing<float>& context);
  void processEcho(AudioBuffer<float>& stereo, int numSamples);
  Circuit::Settings circuitSettings() const;
  Chorus::Settings chorusSettings() const;
  ReverbFx::Settings reverbSettings() const;
  void updateVoiceEngine();

  // POLY 用 / MONO・PORTAMENTO 用。ボイスは prepareToPlay で確保し、切替時に作り直さない
  // MIDI の CC#7 / CC#11（2 つのシンセで共有。シンセより先に作る）
  ChannelVolume channelVolume;
  ChannelVolumeSynth polySynth{channelVolume};
  ChannelVolumeSynth monoSynth{channelVolume};
  bool wasPolyMode = true;
  MidiBuffer emptyMidi;

  // preset index
  std::atomic<std::int32_t> currentProgIndex{0};

  // アップサンプリング用の作業バッファ（オーディオスレッドで確保しないようメンバに持つ）
  // 内部はステレオ（L/R）。出力のチャンネル数に関わらず 2ch で処理する
  static constexpr int INTERNAL_CHANNELS = 2;
  AudioBuffer<float> upSampleBuffer;
  // ダウンサンプリング後からエフェクトまでの作業バッファ
  AudioBuffer<float> internalBuffer;
  MidiBuffer upMidi;

  // Hi-cut / Low-cut 共通。有効化した瞬間に状態をリセットし、係数は周波数が変わった時だけ作り直す
  struct CutFilter {
    using Coefficients = dsp::IIR::Coefficients<float>;
    using MakeCoefficients = Coefficients::Ptr (*)(double sampleRate, float freq);

    dsp::ProcessorDuplicator<dsp::IIR::Filter<float>, Coefficients> filter;
    float lastFreq = -1.0f;
    bool wasEnabled = false;

    void prepare(const dsp::ProcessSpec& spec);
    void process(dsp::ProcessContextReplacing<float>& context, bool enabled, double sampleRate,
                 float freq, MakeCoefficients makeCoefficients);
  };

  // 登録・保存・読込で共通の並び順（ステートXMLの属性順にもなる）
  std::array<SynthParametersBase*, 16> allParameterGroups();

  //アンチエイリアスフィルタ用
  antiAliasFilter antiAliasFilter;

  // DSPエフェクト，クリッパー，ドライブ，フィルタ
  dsp::WaveShaper<float> clipper;
  dsp::Gain<float> drive;
  CutFilter hicutFilter;
  CutFilter lowcutFilter;

  // GUI上のキーボードコンポーネントで生成されたMIDI情報を保持しておくオブジェクト.
  // MIDIキーボードの状態を同期するためのステートオブジェクト
  MidiKeyboardState keyboardState;
  PlayMonitor playMonitor;
  CharacterVoice characterVoice;
  ClickSound clickSound;  // キーを押した音（Standalone だけ）

  // スコープパネルに波形を表示するためのデータバッファ
  AudioBufferQueue<float> scopeDataQueue;
  ScopeDataCollector<float> scopeDataCollector;

  // MIDI エコー（全ボイスを混ぜた後にかける）。上限ぶんを prepareToPlay で確保し、オーディオスレッドでは確保しない
  std::array<EchoBuffer, 2> echo{EchoBuffer{44100, 0.1f, 1, ECHO_DURATION_MAX, ECHO_REPEAT_MAX},
                                 EchoBuffer{44100, 0.1f, 1, ECHO_DURATION_MAX, ECHO_REPEAT_MAX}};
  bool wasEchoEnabled = false;
  bool wasPingPong = false;

  // エフェクト「回路」（混ぜた後、エコーの前）
  Circuit::Processor circuit;
  // エフェクト「コーラス」（回路の後、エコーの前）
  Chorus chorus;
  // エフェクト「リバーブ」（エコーの後、クリッパーの前）
  ReverbFx reverb;

  // ボイスが読むステップ表と波形パレット（パッチを写したもの）
  VoiceEngine voiceEngine;
  // v2 のつまみ: パッチに写した時の値。読込・プリセット切替の間は写さない（まとめて 1 回だけ写す）
  LegacyConversion::Knobs convertedKnobs;
  std::atomic<bool> knobBridgeSuspended{false};
  std::vector<AudioProcessorParameter*> legacyKnobs();
  LegacyConversion::Knobs readKnobs();
  // v2 のつまみをレイヤー 1 に写す（base のレイヤー 2 はそのまま）
  Patch::Data knobsPatch(Patch::Data base);
  // 同じ変換で、convertedKnobs を書かない（どのスレッドからでも）
  Patch::Data convertKnobs(Patch::Data base);
  void syncPatchWithKnobs();
  void parameterValueChanged(int parameterIndex, float newValue) override;
  void parameterGestureChanged(int, bool) override {}
  void handleAsyncUpdate() override;

  // ホストの読込（setStateInformation / setCurrentProgram）の仕上げ。どのスレッドからでも呼べる。
  // パッチのツリー・Undo・cleanJson はメッセージスレッドのものなので、別のスレッドからは
  // 音（オーディオスレッドへ）と名前だけ先に変え、残りは handleAsyncUpdate で揃える
  void finishLoad(Patch::Data data, const String& name);
  void commitLoad(const Patch::Data& data);
  CriticalSection pendingLock;
  std::optional<Patch::Data> pendingLoad;

  Patch::State patch;
  // GUI のつまみの操作を Undo の 1 操作にする（パラメータを全部足した後で作る）
  std::unique_ptr<Patch::GestureUndo> gestureUndo;
  // 最後に読んだ・保存した時の音（共通形式の JSON 文字列）
  String cleanJson;
  void markClean();
  // ホストの保存（getStateInformation）がどのスレッドからでも読むので、ロックで守る
  mutable CriticalSection presetLock;
  String presetName;
  File presetFile;
  // voiceEngine に写したパッチ（オーディオスレッドだけが触る）
  const Patch::Data* appliedPatch = nullptr;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor )
};
