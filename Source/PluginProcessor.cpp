#include "PluginProcessor.h"

#include "DSP/FactoryPresets.h"
#include "DSP/SimpleSound.h"
#include "DSP/SimpleVoice.h"
#include "EditorGUI.h"

namespace {
const float MIN_DELTA = 0.0001f;
// 残響時間の見積もり（getTailLengthSeconds）: 離した後に音量の行が鳴り切るまでの目安と、リバーブの響き
constexpr double VOLUME_ROW_TAIL_SECONDS = 1.0;
constexpr double REVERB_TAIL_MIN_SECONDS = 0.5;
constexpr double REVERB_TAIL_SIZE_SECONDS = 4.5;
}

// This creates new instances of the plugin..
AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new PluginProcessor();
}

PluginProcessor ::PluginProcessor ()
    : BaseAudioProcessor(),
      chipOscParameters(
        new AudioParameterChoice("OSC_WAVE_TYPE", "Osc-WaveType", OSC_WAVE_TYPES, 0),
        new AudioParameterFloat("VOLUME", "Volume", -32.0f, 8.0f, -20.0f),
        new AudioParameterFloat("AMPENV_ATTACK", "Attack", {0.000f, 10.0f, MIN_DELTA}, 0.000f),
        new AudioParameterFloat("AMPENV_DECAY", "Decay", {0.000f, 10.0f, MIN_DELTA}, 0.000f),
        new AudioParameterFloat("AMPENV_SUSTAIN", "Sustain", {0.000f, 1.0f, MIN_DELTA}, 1.0f),
        new AudioParameterFloat("AMPENV_RELEASE", "Release",  {0.000f, 10.0f, MIN_DELTA}, 0.000f),
        new AudioParameterChoice("OSC_COLOR_TYPE", "Osc-ColorType", OSC_COLOR_TYPES, 0),
        new AudioParameterFloat("COLOR_DURATION", "Color-Duration", {0.001f, 0.5f, MIN_DELTA}, 0.1f)),
      sweepParameters(
        new AudioParameterChoice("SWEEP_SWITCH", "Sweep-Switch", SWEEP_SWITCH, 0),
        new AudioParameterFloat("SWEEP_TIME", "Sweep-Time", 0.01f, 10.0f, 1.0f)),
      vibratoParameters(
        new AudioParameterBool("VIBRATO_ENABLE", "Vibrato-Enable", false),
        new AudioParameterBool("VIBRATO_ATTACK-DELEY-SWITCH", "Vibrato-Attack-Deley-Switch", true),
        new AudioParameterFloat("VIBRATO_DEPTH", "Vibrato-Depth", {0.0f, 12.0f, MIN_DELTA}, 0.5f),
        new AudioParameterFloat("VIBRATO_SPEED", "Vibrato-Speed", {0.0f, 20.0f, MIN_DELTA}, 4.f),
        new AudioParameterFloat("VIBRATO_ATTACKTIME", "Vibrato-AttackTime", {0.0f, 15.0f, MIN_DELTA}, 0.0f)),
      voicingParameters(
        new AudioParameterChoice("VOICING_TYPE", "Voicing-Type", VOICING_SWITCH, 0),
        new AudioParameterFloat("STEP_TIME", "Step-Time", {0.0f, 3.0f, MIN_DELTA}, 0.5f),
        new AudioParameterFloat("STEP_SPEED", "Step-Speed", {25.0f, 400.0f, 0.1f, 0.5f}, 100.0f)),
      optionsParameters(
        new AudioParameterInt("PITCH_BEND_RANGE", "Pitch-Bend-Range", 0, 24, 2),
        new AudioParameterInt("PITCH_STANDARD", "Pitch-Standard", 400, 500, 440)),
      midiEchoParameters(
        new AudioParameterBool("ECHO_ENABLE", "Echo-Enable", false),
        new AudioParameterFloat("ECHO_DURATION", "Echo-Duration", {0.01f, ECHO_DURATION_MAX, MIN_DELTA}, 0.1f),
        new AudioParameterInt("ECHO_REPEAT", "Echo-Repeat", 1, ECHO_REPEAT_MAX, 1),
        new AudioParameterFloat("ECHO_VOLUMEOFFSET", "Echo-VolumeOffset", 0.0f, 200.0f, 50.0f),
        new AudioParameterBool("ECHO_PINGPONG", "Echo-PingPong", false)),
      filterParameters(
        new AudioParameterBool("HICUT_ENABLE", "Filter-Hicut-Enable", false),
        new AudioParameterBool("LOWCUT_ENABLE", "Filter-Lowcut-Enable", false),
        new AudioParameterFloat("FILTER_HICUT-FREQ", "Filter-Hicut-Freq", 40.0f, 20000.0f, 20000.0f),
        new AudioParameterFloat("FILTER_LOWCUT-FREQ", "Filter-Lowcut-Freq", 40.0f, 20000.0f, 40.0f)),
      wavePatternParameters(),
      vibrato2Parameters(
        new AudioParameterBool("L2_VIBRATO_ENABLE", "Layer2-Vibrato-Enable", false),
        new AudioParameterBool("L2_VIBRATO_ATTACK-DELEY-SWITCH", "Layer2-Vibrato-Attack-Deley-Switch", true),
        new AudioParameterFloat("L2_VIBRATO_DEPTH", "Layer2-Vibrato-Depth", {0.0f, 12.0f, MIN_DELTA}, 0.5f),
        new AudioParameterFloat("L2_VIBRATO_SPEED", "Layer2-Vibrato-Speed", {0.0f, 20.0f, MIN_DELTA}, 4.f),
        new AudioParameterFloat("L2_VIBRATO_ATTACKTIME", "Layer2-Vibrato-AttackTime", {0.0f, 15.0f, MIN_DELTA}, 0.0f)),
      scopeDataCollector(scopeDataQueue) {
  // 廃止した v2 のつまみ（ADSR・Sweep・Color・波形・Wave Pattern・波形メモリ）はホストに出さない。
  // 古い状態とファクトリープリセットの変換にだけ使う。マスター音量は残す
  const auto legacy = legacyKnobs();
  const auto isHidden = [&](const RangedAudioParameter* p) {
    return p != chipOscParameters.VolumeLevel && std::find(legacy.begin(), legacy.end(), p) != legacy.end();
  };
  for (auto* group : allParameterGroups()) {
    group->addAllParameters(*this, isHidden);
  }
  for (auto& layer : voiceEngine.layers) {
    LegacyConversion::reserve(layer.table);
  }
  usePatch();
  presetName = FactoryPresets::getName(0);
  for (auto* p : legacyKnobs()) {
    p->addListener(this);
  }
  gestureUndo = std::make_unique<Patch::GestureUndo>(patch, getParameters());
  markClean();
}

PluginProcessor ::~PluginProcessor () {
  gestureUndo.reset();
  for (auto* p : legacyKnobs()) {
    p->removeListener(this);
  }
  cancelPendingUpdate();
}

std::vector<AudioProcessorParameter*> PluginProcessor::legacyKnobs() {
  std::vector<AudioProcessorParameter*> knobs;
  for (auto* group : std::initializer_list<SynthParametersBase*>{&chipOscParameters, &sweepParameters,
                                                                  &wavePatternParameters, &waveformMemoryParameters}) {
    for (auto* p : group->getParameters()) {
      knobs.push_back(p);
    }
  }
  return knobs;
}

LegacyConversion::Knobs PluginProcessor::readKnobs() {
  return LegacyConversion::read(chipOscParameters, sweepParameters, wavePatternParameters, waveformMemoryParameters);
}

// v2 のつまみが動いたら（古い状態・v2 のファクトリープリセットの読込）、レイヤー 1 を作り直す。
// オーディオスレッドからの変更はメッセージスレッドへ回す
void PluginProcessor::parameterValueChanged(int, float) {
  if (knobBridgeSuspended.load()) {
    return;
  }
  if (MessageManager::existsAndIsCurrentThread()) {
    syncPatchWithKnobs();
  } else {
    triggerAsyncUpdate();
  }
}

void PluginProcessor::syncPatchWithKnobs() {
  if (!knobBridgeSuspended.load() && readKnobs() != convertedKnobs) {
    usePatch();
  }
}

std::array<SynthParametersBase*, 16> PluginProcessor::allParameterGroups() {
  return {&presetsParameters,  &chipOscParameters,  &sweepParameters,          &vibratoParameters,
          &voicingParameters,  &optionsParameters,  &midiEchoParameters,       &waveformMemoryParameters,
          &filterParameters,   &wavePatternParameters, &layer1Parameters,      &layer2Parameters,
          &vibrato2Parameters, &circuitParameters, &chorusParameters, &reverbParameters};
}

int PluginProcessor::getNumPrograms() { return NUM_OF_PRESETS; }

int PluginProcessor::getCurrentProgram() {
  return presetsParameters.ProgramIndex->get();
}

void PluginProcessor::setCurrentProgram(int index) {
  // 自作の音色を読んだ後は、同じ番号でもファクトリーの音色に戻す
  if (currentProgIndex.load() != index || getPresetFile() != File()) {
    loadFactoryPreset(index);
  }
}

void PluginProcessor::loadFactoryPreset(int index) {
  {
    // ファクトリープリセットはつまみの値。全部設定してから、まとめてパッチに変換する（レイヤー 2 は既定に戻す）
    knobBridgeSuspended.store(true);
    resetSoundToDefaults();
    if (auto* params = FactoryPresets::getParams(index).getDynamicObject()) {
      for (const auto& [id, value] : params->getProperties()) {
        auto* param = findParameter(id.toString());
        const bool applied = param != nullptr && setParameterFromVar(*param, value);
        jassertquiet(applied);  // ファクトリープリセットの ID と値はテストで確認している
      }
    }
    // V3 のプリセットは共通形式の JSON。全部を既定値から作る（Undo 履歴には積まない。v2 のプリセットと同じ）
    const auto v3 = FactoryPresets::getPreset(index);
    PresetFormat::Result decoded;
    if (v3.isObject()) {
      // full なので今のパッチは使わない（ホストのスレッドからも呼ばれるので、ツリーを読まない）
      decoded = PresetFormat::decode(v3, Patch::Data(), PresetFormat::Options{true, PresetFormat::SCOPE_ALL, false},
                                     [this](const String& id) { return findParameter(id); });
      jassert(decoded.ok && decoded.rejected.isEmpty());  // テストで確認している
      // 演奏の設定は v2 のプリセットと同じく変えない
      const std::initializer_list<const AudioProcessorParameter*> keep{
          voicingParameters.VoicingSwitch, voicingParameters.StepTime, optionsParameters.PitchBendRange,
          optionsParameters.PitchStandard};
      for (const auto& [param, value] : decoded.params) {
        if (std::find(keep.begin(), keep.end(), param) == keep.end()) {
          param->setValueNotifyingHost(value);
        }
      }
    }
    *presetsParameters.ProgramIndex = index;
    currentProgIndex.store(index);
    knobBridgeSuspended.store(false);
    // V3 はプリセットのパッチが正（既定に戻したつまみは写さない）。v2 はつまみから変換する
    finishLoad(v3.isObject() ? decoded.patch : convertKnobs(Patch::Data()), FactoryPresets::getName(index));
  }
}

namespace {
// メッセージスレッドか（メッセージスレッドの無いテスト・コマンドラインもそう扱う）
bool onMessageThread() {
  const auto* mm = MessageManager::getInstanceWithoutCreating();
  return mm == nullptr || mm->isThisTheMessageThread();
}
}  // namespace

void PluginProcessor::finishLoad(Patch::Data data, const String& name) {
  {
    const ScopedLock sl(presetLock);
    presetName = name;
    presetFile = File();
  }
  if (onMessageThread()) {
    {
      const ScopedLock sl(pendingLock);
      pendingLoad.reset();  // 別のスレッドからの、まだ揃えていない読込より新しい
    }
    commitLoad(data);
    return;
  }
  // 音はすぐ変える（直後のオフラインレンダリング・getStateInformation もこの中身になる）
  patch.publishDirect(data);
  {
    const ScopedLock sl(pendingLock);
    pendingLoad = std::move(data);
  }
  triggerAsyncUpdate();
}

void PluginProcessor::commitLoad(const Patch::Data& data) {
  convertedKnobs = readKnobs();
  patch.load(data);
  markClean();
}

void PluginProcessor::handleAsyncUpdate() {
  std::optional<Patch::Data> load;
  {
    const ScopedLock sl(pendingLock);
    load.swap(pendingLoad);
  }
  if (load.has_value()) {
    commitLoad(*load);
  }
  syncPatchWithKnobs();
}

void PluginProcessor::setPresetSource(const String& name, const File& file) {
  {
    const ScopedLock sl(presetLock);
    presetName = name;
    presetFile = file;
  }
  markClean();
}

void PluginProcessor::markClean() { cleanJson = JSON::toString(presetJson({}), true); }

bool PluginProcessor::isModified() { return JSON::toString(presetJson({}), true) != cleanJson; }

var PluginProcessor::presetJson(const String& name) {
  return PresetFormat::encode(name, patch.snapshot(), [this](const String& id) { return findParameter(id); });
}

PresetFormat::Result PluginProcessor::decodePreset(const var& json, const PresetFormat::Options& options) {
  return PresetFormat::decode(json, patch.snapshot(), options, [this](const String& id) { return findParameter(id); });
}

void PluginProcessor::applyDecoded(const PresetFormat::Result& result, const String& undoName) {
  if (!result.ok) {
    return;
  }
  patch.beginTransaction(undoName);
  patch.setAll(result.patch);
  for (const auto& [param, value] : result.params) {
    if (!exactlyEqual(param->getValue(), value)) {
      patch.setParameter(*param, value);
    }
  }
}

PresetFormat::Result PluginProcessor::applyPreset(const var& json, bool full, const String& undoName) {
  PresetFormat::Options options;
  options.full = full;
  auto result = decodePreset(json, options);
  applyDecoded(result, undoName);
  if (result.ok && full && result.name.isNotEmpty()) {
    const ScopedLock sl(presetLock);
    presetName = result.name;
  }
  return result;
}

const String PluginProcessor::getProgramName(int index) { return FactoryPresets::getName(index); }

void PluginProcessor::prepareToPlay(double sampleRate, int32_t samplesPerBlock) {
  // サウンド再生可能なノート番号の範囲を定義する。setRange(開始, ビット数, 値) なので 0～127 の128個
  BigInteger canPlayNotes;
  canPlayNotes.setRange(0, 128, true);
  // サウンド再生可能なチャンネル番号の範囲を定義する。MIDIチャンネル 1～16
  BigInteger canPlayChannels;
  canPlayChannels.setRange(1, 16, true);

  // ボイスはここで全て確保し、Voicing 切替時はオーディオスレッドで new/delete しない。
  // POLY 用 (VOICE_MAX ボイス) と MONO/PORTAMENTO 用 (1ボイス) の2つのシンセを持ち、使う方を切り替える
  const std::pair<Synthesiser*, std::int32_t> synths[] = {{&polySynth, VOICE_MAX}, {&monoSynth, 1}};
  for (const auto& [s, voiceNum] : synths) {
    s->clearSounds();
    s->clearVoices();
    s->setCurrentPlaybackSampleRate(sampleRate * UP_SAMPLING_FACTOR);
    s->addSound(new SimpleSound(canPlayNotes, canPlayChannels));
    for (auto i = 0; i < voiceNum; ++i) {
      addVoice(*s);
    }
  }
  wasPolyMode = isPolyMode();
  channelVolume.reset();

  dsp::ProcessSpec spec = dsp::ProcessSpec();
  spec.sampleRate = sampleRate;
  spec.numChannels = (uint32)INTERNAL_CHANNELS;
  spec.maximumBlockSize = (uint32)samplesPerBlock;
  initEffecters(spec);
  characterVoice.prepare(sampleRate);
  clickSound.prepare(sampleRate);

  antiAliasFilter.prepare((int32_t)sampleRate, UP_SAMPLING_FACTOR);
  circuit.prepare(sampleRate);
  chorus.prepare(sampleRate);
  reverb.prepare(sampleRate, samplesPerBlock);

  for (auto& e : echo) {
    e.setSampleRate((int)sampleRate);
    e.clear();
  }

  // 内部はステレオ 2ch で処理し、出力が 1ch なら最後に混ぜる
  upSampleBuffer.setSize(INTERNAL_CHANNELS, samplesPerBlock * UP_SAMPLING_FACTOR);
  internalBuffer.setSize(INTERNAL_CHANNELS, samplesPerBlock);
  upMidi.ensureSize(4096);
}

void PluginProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midiMessages) {
  // IIRフィルタやエンベロープの減衰末尾で出るデノーマルを FTZ/DAZ で潰す（CPU負荷急増とpluginval失敗の防止）
  ScopedNoDenormals noDenormals;
  const auto numSamples = buffer.getNumSamples();
  const auto upNumSamples = numSamples * UP_SAMPLING_FACTOR;

  // 高サンプルのバッファを用意しておく（容量内ならメモリ確保は発生しない）
  buffer.clear();
  upSampleBuffer.setSize(INTERNAL_CHANNELS, upNumSamples, false, false, true);
  upSampleBuffer.clear();

  // MIDIキーボードUI情報の更新
  keyboardState.processNextMidiBuffer(midiMessages, 0, numSamples, true);

  // Voicing が切り替わったら、それまで使っていたシンセのノートはリリースさせて残響ごと鳴らし切る
  const bool polyMode = isPolyMode();
  if (polyMode != wasPolyMode) {
    (wasPolyMode ? polySynth : monoSynth).allNotesOff(0, true);
    wasPolyMode = polyMode;
  }
  auto& activeSynth = polyMode ? polySynth : monoSynth;
  auto& inactiveSynth = polyMode ? monoSynth : polySynth;

  // MIDIのタイムスタンプをアップサンプリング後のサンプル位置に合わせる
  upMidi.clear();
  for (const auto meta : midiMessages) {
    upMidi.addEvent(meta.getMessage(), meta.samplePosition * UP_SAMPLING_FACTOR);
  }

  // 波形生成
  updateVoiceEngine();
  activeSynth.renderNextBlock(upSampleBuffer, upMidi, 0, upNumSamples);
  publishSteps(activeSynth);
  // 非アクティブ側はリリース中のボイスだけを鳴らす（アクティブなボイスが無ければ何もしない）
  inactiveSynth.renderNextBlock(upSampleBuffer, emptyMidi, 0, upNumSamples);

  // アンチエイリアス + ダウンサンプリング（内部のステレオ 2ch）
  internalBuffer.setSize(INTERNAL_CHANNELS, numSamples, false, false, true);
  antiAliasFilter.process(internalBuffer, upSampleBuffer);

  // エフェクトセクション（ステレオ）
  dsp::AudioBlock<float> audioBlock(internalBuffer);
  dsp::ProcessContextReplacing<float> context(audioBlock);

  // 回路（機種の出力回路の癖。既定値では何もしない）
  circuit.process(internalBuffer, numSamples, circuitSettings());
  // コーラス（量 0 では何もしない）
  chorus.process(internalBuffer, numSamples, chorusSettings());

  // エコー（ボイスを混ぜた後。遅延した写しの足し算なので、ボイスごとにかけた v2 とほぼ同じ音）
  processEcho(internalBuffer, numSamples);
  // リバーブ（量 0 では何もしない）
  reverb.process(internalBuffer, numSamples, reverbSettings());

  // ゲインを上げる
  drive.setGainDecibels(chipOscParameters.VolumeLevel->get());
  drive.process(context);

  // フィルタ処理
  processFilters(context);

  // キャラクター用: 鍵盤の画面から足した音も含む MIDI と、クリップ前のピーク
  playMonitor.process(midiMessages, internalBuffer, numSamples);

  // キャラクターの声（Standalone だけ。モニターには入れず、クリッパーは通す）
  if (voiceEnabled()) {
    characterVoice.render(internalBuffer, numSamples);
    clickSound.render(internalBuffer, numSamples);
  }

  // クリッピング処理
  clipper.process(context);

  // 出力へ: 2ch 以上なら L/R をそのまま（3ch 目以降は無音）、1ch なら L と R の平均
  const auto outChannels = buffer.getNumChannels();
  if (outChannels == 0) {
    return;
  }
  if (outChannels == 1) {
    buffer.copyFrom(0, 0, internalBuffer.getReadPointer(0), numSamples, 0.5f);
    buffer.addFrom(0, 0, internalBuffer, 1, 0, numSamples, 0.5f);
  } else {
    for (int ch = 0; ch < INTERNAL_CHANNELS; ++ch) {
      buffer.copyFrom(ch, 0, internalBuffer, ch, 0, numSamples);
    }
  }

  // ⑧現時点でオーディオバッファで保持しているサンプルデータをScopeDataCollectorクラスのオブジェクトに渡す。
  scopeDataCollector.process(internalBuffer.getReadPointer(0),
                             (size_t)buffer.getNumSamples());
}

AudioProcessorEditor* PluginProcessor::createEditor() {
  return new EditorGUI(*this);
}


void PluginProcessor::getStateInformation(MemoryBlock& destData) {
  // You should use this method to store your parameters in the memory block.
  // You could do that either as raw data, or use the XML or ValueTree classes
  // as intermediaries to make it easy to save and load complex data.

  std::unique_ptr<XmlElement> xml(new XmlElement("SimpleSynthParameters"));
  xml->setAttribute(STATE_VERSION_ATTRIBUTE, STATE_VERSION);

  for (auto* group : allParameterGroups()) {
    group->saveParameters(*xml);
  }
  // ホストはどのスレッドからでも呼ぶので、ツリーではなくオーディオスレッドへ渡した中身を保存する
  xml->addChildElement(Patch::toValueTree(patch.published()).createXml().release());
  xml->setAttribute(PRESET_NAME_ATTRIBUTE, getPresetName());

  copyXmlToBinary(*xml, destData);
}

void PluginProcessor::setStateInformation(const void* data,
                                                    int sizeInBytes) {
  // You should use this method to restore your parameters from this memory
  // block, whose contents will have been created by the getStateInformation()
  // call.

  std::unique_ptr<XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

  if (xmlState.get() != nullptr) {
    if (xmlState->hasTagName("SimpleSynthParameters")) {
      knobBridgeSuspended.store(true);
      for (auto* group : allParameterGroups()) {
        group->loadParameters(*xmlState);
      }
      knobBridgeSuspended.store(false);
      // 保存したパッチが正（つまみは写さない）。パッチの無い状態（v1〜v3）は、つまみから変換する
      const auto* patchXml = xmlState->getChildByName(Patch::patchType().toString());
      auto loaded = patchXml != nullptr ? Patch::fromValueTree(ValueTree::fromXml(*patchXml)) : convertKnobs(Patch::Data());

      const int program = presetsParameters.ProgramIndex->get();
      currentProgIndex.store(program);
      finishLoad(std::move(loaded),
                 xmlState->getStringAttribute(PRESET_NAME_ATTRIBUTE, FactoryPresets::getName(program)));
    }
  }
}

// プリセット切替で音色を既定値（パラメータ宣言時の値）に戻す。
// ボイシング・オプション・波形メモリ・パターンの中身・エコーやフィルタの数値はユーザーの設定として残す（v2 と同じ範囲）
void PluginProcessor::resetSoundToDefaults() {
  auto reset = [](RangedAudioParameter* p) { p->setValueNotifyingHost(p->getDefaultValue()); };
  for (auto* group : std::initializer_list<SynthParametersBase*>{&chipOscParameters, &sweepParameters, &vibratoParameters,
                                                                  &layer1Parameters, &layer2Parameters,
                                                                  &vibrato2Parameters, &circuitParameters, &chorusParameters,
                                                                  &reverbParameters}) {
    for (auto* p : group->getParameters()) {
      reset(p);
    }
  }
  reset(voicingParameters.StepSpeed);
  reset(midiEchoParameters.IsEchoEnable);
  reset(filterParameters.HicutEnable);
  reset(filterParameters.LowcutEnable);
  reset(wavePatternParameters.PatternEnabled);
}

RangedAudioParameter* PluginProcessor::findParameter(const String& id) {
  for (auto* group : allParameterGroups()) {
    for (auto* p : group->getParameters()) {
      if (p->getParameterID() == id) {
        return p;
      }
    }
  }
  return nullptr;
}

bool PluginProcessor::isPolyMode() const {
  return voicingParameters.VoicingSwitch->getIndex() == 0;
}

std::int32_t PluginProcessor::getNumActiveVoices() const {
  return isPolyMode() ? polySynth.getNumVoices() : monoSynth.getNumVoices();
}

void PluginProcessor::publishSteps(Synthesiser& synth) noexcept {
  static_assert(PlayMonitor::STEP_LAYERS == ENGINE_LAYERS && PlayMonitor::STEP_ROWS == StepTable::ROW_COUNT);
  const SimpleVoice* newest = nullptr;
  for (int i = 0; i < synth.getNumVoices(); ++i) {
    const auto* voice = static_cast<const SimpleVoice*>(synth.getVoice(i));
    if (voice->isVoiceActive() && (newest == nullptr || newest->wasStartedBefore(*voice))) {
      newest = voice;
    }
  }
  for (int layer = 0; layer < ENGINE_LAYERS; ++layer) {
    for (int row = 0; row < StepTable::ROW_COUNT; ++row) {
      playMonitor.setStep(layer, row, newest == nullptr ? -1 : newest->stepPosition(layer, row));
    }
  }
}

void PluginProcessor::addVoice(Synthesiser& target) {
  target.addVoice(new SimpleVoice(&voiceEngine, {&vibratoParameters, &vibrato2Parameters}, &voicingParameters,
                                  &optionsParameters, &channelVolume));
}

Patch::Data PluginProcessor::knobsPatch(Patch::Data base) {
  convertedKnobs = readKnobs();
  return convertKnobs(std::move(base));
}

Patch::Data PluginProcessor::convertKnobs(Patch::Data base) {
  auto& first = base.layers[0];
  LegacyConversion::convert(readKnobs(), first.table, first.palette, first.dcBlock);
  return base;
}

Patch::Data PluginProcessor::patchFromKnobs() { return knobsPatch(patch.snapshot()); }

void PluginProcessor::usePatch() { patch.load(patchFromKnobs()); }

// ボイスが読む表を、パッチか今のつまみから作り直す（変わったブロックだけ。メモリは確保しない）
void PluginProcessor::updateVoiceEngine() {
  if (auto* host = getPlayHead()) {
    if (const auto position = host->getPosition()) {
      if (const auto bpm = position->getBpm(); bpm.hasValue() && *bpm > 0.0) {
        voiceEngine.bpm = *bpm;
      }
    }
  }

  // レイヤーの重ね方（つまみ）
  const auto layerParams = layerParameters();
  for (size_t i = 0; i < voiceEngine.layers.size(); ++i) {
    auto& layer = voiceEngine.layers[i];
    const auto* params = layerParams[i];
    layer.enabled = params->Enable->get();
    layer.level = params->Level->get() / 100.0f;
    const float cents = (float)params->DetuneSemi->get() * 100.0f + params->DetuneCent->get();
    layer.detuneFactor = exactlyEqual(cents, 0.0f) ? 1.0f : std::exp2(cents / 1200.0f);
    layer.setPan(params->Pan->get() / 100.0f);
    layer.filterType = (StateVariableFilter::Type)params->FilterType->getIndex();
    layer.resonance = params->Resonance->get() / 100.0f;
    layer.velocitySense = params->VelocitySense->get() / 100.0f;
    layer.cutoffKeytrack = params->CutoffKeytrack->get() / 100.0f;
    layer.arpeggioDepth = params->ArpeggioDepth->get() / 100.0f;
    layer.pitchDepth = params->PitchDepth->get() / 100.0f;
    layer.cutoffDepth = params->CutoffDepth->get() / 100.0f;
    layer.releaseSeconds = params->Release->get() / 1000.0f;
  }
  voiceEngine.stepSpeed = (double)voicingParameters.StepSpeed->get() / 100.0;

  // 表とパレットはパッチから（表の行は reserve 済みなので、コピーで確保は起きない）
  const auto* data = patch.acquire();
  if (data != nullptr && data != appliedPatch) {
    for (size_t i = 0; i < voiceEngine.layers.size(); ++i) {
      voiceEngine.layers[i].table = data->layers[i].table;
      voiceEngine.layers[i].palette = data->layers[i].palette;
      voiceEngine.layers[i].dcBlock = data->layers[i].dcBlock;
    }
    appliedPatch = data;
  }
}

Circuit::Settings PluginProcessor::circuitSettings() const {
  Circuit::Settings s;
  s.model = (Circuit::Model)circuitParameters.Model->getIndex();
  s.lowCutHz = circuitParameters.LowCut->get();
  s.hiCutHz = circuitParameters.HiCut->get();
  s.drive = circuitParameters.Drive->get() / 100.0f;
  s.bits = circuitParameters.Bits->get();
  s.rateHz = circuitParameters.Rate->get();
  s.mix = circuitParameters.Mix->get() / 100.0f;
  return s;
}

Chorus::Settings PluginProcessor::chorusSettings() const {
  Chorus::Settings s;
  s.rateHz = chorusParameters.Rate->get();
  s.depth = chorusParameters.Depth->get() / 100.0f;
  s.detuneCents = chorusParameters.Detune->get();
  s.width = chorusParameters.Width->get() / 100.0f;
  s.mix = chorusParameters.Mix->get() / 100.0f;
  return s;
}

ReverbFx::Settings PluginProcessor::reverbSettings() const {
  ReverbFx::Settings s;
  s.size = reverbParameters.Size->get() / 100.0f;
  s.damping = reverbParameters.Damping->get() / 100.0f;
  s.mix = reverbParameters.Mix->get() / 100.0f;
  return s;
}

void PluginProcessor::processEcho(AudioBuffer<float>& stereo, int numSamples) {
  const bool enabled = midiEchoParameters.IsEchoEnable->get();
  if (!enabled) {
    // 無効にしたら残りを捨てる（次に有効にした時に古い音が鳴らないように）
    if (wasEchoEnabled) {
      for (auto& e : echo) {
        e.clear();
      }
    }
    wasEchoEnabled = false;
    return;
  }
  wasEchoEnabled = true;
  const auto amp = midiEchoParameters.VolumeOffset->get() / 100.0f;
  const bool pingPong = midiEchoParameters.PingPong->get();
  if (pingPong != wasPingPong) {  // 切り替えたら残りを捨てる（持ち方が変わるので）
    for (auto& e : echo) {
      e.clear();
    }
    wasPingPong = pingPong;
  }
  if (pingPong) {
    // 左右を混ぜた音を 1 本に溜め、繰り返しを 左 → 右 → 左 … と交互に返す
    auto& e = echo[0];
    e.updateParam(midiEchoParameters.EchoDuration->get(), midiEchoParameters.EchoRepeat->get());
    const auto repeats = e.getEchoCount();
    auto* left = stereo.getWritePointer(0);
    auto* right = stereo.getWritePointer(1);
    for (int i = 0; i < numSamples; ++i) {
      float sumL = 0.0f;
      float sumR = 0.0f;
      for (int r = 0; r < repeats; ++r) {
        ((r & 1) == 0 ? sumL : sumR) += e.getSample(r);
      }
      e.addSample(0.5f * (left[i] + right[i]), amp);
      e.cycle();
      left[i] += sumL;
      right[i] += sumR;
    }
    return;
  }
  for (int ch = 0; ch < INTERNAL_CHANNELS; ++ch) {
    auto& e = echo[(size_t)ch];
    e.updateParam(midiEchoParameters.EchoDuration->get(), midiEchoParameters.EchoRepeat->get());
    const auto repeats = e.getEchoCount();
    auto* samples = stereo.getWritePointer(ch);
    for (int i = 0; i < numSamples; ++i) {
      // 書き込む前に読む: getSample(r) は (r+1)×エコー時間 前のサンプル × 音量^(r+1)
      float sum = 0.0f;
      for (int r = 0; r < repeats; ++r) {
        sum += e.getSample(r);
      }
      e.addSample(samples[i], amp);
      e.cycle();
      samples[i] += sum;
    }
  }
}

// ホストに知らせる残響時間: 有効なレイヤーの余韻のいちばん長いもの + 音量の行の残りの目安
// + (エコー有効なら エコー間隔 × 回数) + (リバーブがあれば 大きさに応じた響き)
// パッチ（ValueTree）はホストのどのスレッドからでも呼ばれうるので読まず、つまみだけで見積もる
double PluginProcessor::getTailLengthSeconds() const {
  double release = 0.0;
  for (const auto* layer : {&layer1Parameters, &layer2Parameters}) {
    if (layer->Enable->get()) {
      release = std::max(release, (double)layer->Release->get() / 1000.0);
    }
  }
  double tail = release + VOLUME_ROW_TAIL_SECONDS;
  if (reverbParameters.Mix->get() > 0.0f) {
    tail += REVERB_TAIL_MIN_SECONDS + REVERB_TAIL_SIZE_SECONDS * (double)reverbParameters.Size->get() / 100.0;
  }
  if (midiEchoParameters.IsEchoEnable->get()) {
    tail += (double)midiEchoParameters.EchoDuration->get() * (double)midiEchoParameters.EchoRepeat->get();
  }
  return tail;
}

// ソフトクリッパー（tanh）。出力は常に -1.0 ～ 1.0 に収まる
float PluginProcessor::clippingFunction(float inputValue) {
  return tanhf(inputValue);
}

void PluginProcessor::initEffecters(dsp::ProcessSpec& spec) {
  drive.prepare(spec);

  clipper.prepare(spec);
  clipper.functionToUse = clippingFunction;

  hicutFilter.prepare(spec);
  lowcutFilter.prepare(spec);
}

void PluginProcessor::CutFilter::prepare(const dsp::ProcessSpec& spec) {
  filter.prepare(spec);
  lastFreq = -1.0f;
  wasEnabled = false;
}

void PluginProcessor::CutFilter::process(dsp::ProcessContextReplacing<float>& context, bool enabled,
                                         double sampleRate, float freq, MakeCoefficients makeCoefficients) {
  if (enabled) {
    if (!wasEnabled) {
      filter.reset();
    }
    if (!exactlyEqual(freq, lastFreq)) {
      *filter.state = *makeCoefficients(sampleRate, freq);
      lastFreq = freq;
    }
    filter.process(context);
  }
  wasEnabled = enabled;
}

void PluginProcessor::processFilters(dsp::ProcessContextReplacing<float>& context) {
  const auto sampleRate = getSampleRate();
  if (sampleRate <= 0.0) {
    return;
  }
  const auto maxFreq = (float)(sampleRate * 0.49);
  using Coefficients = CutFilter::Coefficients;

  hicutFilter.process(context, filterParameters.HicutEnable->get(), sampleRate,
                      std::min(filterParameters.HicutFreq->get(), maxFreq),
                      [](double sr, float f) { return Coefficients::makeLowPass(sr, f); });
  lowcutFilter.process(context, filterParameters.LowcutEnable->get(), sampleRate,
                       std::min(filterParameters.LowcutFreq->get(), maxFreq),
                       [](double sr, float f) { return Coefficients::makeHighPass(sr, f); });
}
