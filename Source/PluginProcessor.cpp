#include "PluginProcessor.h"

#include "DSP/SimpleSound.h"
#include "DSP/SimpleVoice.h"
#include "EditorGUI.h"

namespace {
const float MIN_DELTA = 0.0001f;
}

// This creates new instances of the plugin..
AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new PluginProcessor();
}

PluginProcessor ::PluginProcessor ()
    : BaseAudioProcessor(),
      presetsParameters(),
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
        new AudioParameterFloat("STEP_TIME", "Step-Time", {0.0f, 3.0f, MIN_DELTA}, 0.5f)),
      optionsParameters(
        new AudioParameterInt("PITCH_BEND_RANGE", "Pitch-Bend-Range", 0, 24, 2),
        new AudioParameterInt("PITCH_STANDARD", "Pitch-Standard", 400, 500, 440)),
      midiEchoParameters(
        new AudioParameterBool("ECHO_ENABLE", "Echo-Enable", false),
        new AudioParameterFloat("ECHO_DURATION", "Echo-Duration", {0.01f, ECHO_DURATION_MAX, MIN_DELTA}, 0.1f),
        new AudioParameterInt("ECHO_REPEAT", "Echo-Repeat", 1, ECHO_REPEAT_MAX, 1),
        new AudioParameterFloat("ECHO_VOLUMEOFFSET", "Echo-VolumeOffset", 0.0f, 200.0f, 50.0f)),
      filterParameters(
        new AudioParameterBool("HICUT_ENABLE", "Filter-Hicut-Enable", false),
        new AudioParameterBool("LOWCUT_ENABLE", "Filter-Lowcut-Enable", false),
        new AudioParameterFloat("FILTER_HICUT-FREQ", "Filter-Hicut-Freq", 40.0f, 20000.0f, 20000.0f),
        new AudioParameterFloat("FILTER_LOWCUT-FREQ", "Filter-Lowcut-Freq", 40.0f, 20000.0f, 40.0f)),
      waveformMemoryParameters(),
      wavePatternParameters(),
      scopeDataCollector(scopeDataQueue) {
  for (auto* group : allParameterGroups()) {
    group->addAllParameters(*this);
  }
}

PluginProcessor ::~PluginProcessor () {}

std::array<SynthParametersBase*, 10> PluginProcessor::allParameterGroups() {
  return {&presetsParameters,  &chipOscParameters,  &sweepParameters,          &vibratoParameters,
          &voicingParameters,  &optionsParameters,  &midiEchoParameters,       &waveformMemoryParameters,
          &filterParameters,   &wavePatternParameters};
}

int PluginProcessor::getNumPrograms() { return NUM_OF_PRESETS; }

int PluginProcessor::getCurrentProgram() {
  return presetsParameters.ProgramIndex->get();
}

void PluginProcessor::setCurrentProgram(int index) {
  if (currentProgIndex != index) {
    initProgram();
    const auto noiseWaveIndex = OSC_WAVE_TYPES.indexOf("NES_LongNoise");

    switch (index) {
      case 0:
        break;
      case 1:
        *chipOscParameters.OscWaveType = 2;
        *chipOscParameters.Decay = 5.000f;
        *chipOscParameters.Sustain = 0.0f;
        *vibratoParameters.VibratoAmount = 0.05f;
        *vibratoParameters.VibratoSpeed = 13.0f;
        break;
      case 2:
        *chipOscParameters.Attack = 1.000f;
        *vibratoParameters.VibratoAmount = 0.05f;
        *vibratoParameters.VibratoSpeed = 5.0f;
        break;
      case 3:
        *chipOscParameters.Decay = 0.500f;
        *chipOscParameters.Sustain = 0.0f;
        break;
      case 4:
        *chipOscParameters.OscWaveType = 1;
        *chipOscParameters.Decay = 0.050f;
        *chipOscParameters.Sustain = 0.60f;
        *vibratoParameters.VibratoAmount = 0.05f;
        *vibratoParameters.VibratoSpeed = 6.0f;
        break;
      case 5:
        *vibratoParameters.VibratoAmount = 1.0f;
        *vibratoParameters.VibratoSpeed = 6.0f;
        *vibratoParameters.VibratoAttackTime = 3.0f;
        break;
      case 6:
        *chipOscParameters.Decay = 0.300f;
        *chipOscParameters.Sustain = 0.5f;
        break;
      case 7:
        *sweepParameters.SweepSwitch = 1;
        *sweepParameters.SweepTime = 3.0f;
        break;
      case 8:
        *chipOscParameters.OscWaveType = noiseWaveIndex;
        *chipOscParameters.Decay = 0.200f;
        *chipOscParameters.Sustain = 0.0f;
        break;
      case 9:
        *chipOscParameters.OscWaveType = noiseWaveIndex;
        *chipOscParameters.Decay = 0.800f;
        *chipOscParameters.Sustain = 0.0f;
        break;
      case 10:
        *chipOscParameters.OscWaveType = noiseWaveIndex;
        *chipOscParameters.Attack = 0.100f;
        *chipOscParameters.Decay = 2.500f;
        *chipOscParameters.Sustain = 0.0f;
        break;
      case 11:
        *chipOscParameters.Decay = 0.200f;
        *chipOscParameters.Sustain = 0.0f;
        *sweepParameters.SweepSwitch = 2;
        *sweepParameters.SweepTime = 0.4f;
        break;
      default:
        break;
    }
    *presetsParameters.ProgramIndex = currentProgIndex = index;
  }
}

const String PluginProcessor::getProgramName(int index) {
  static const char* const names[NUM_OF_PRESETS] = {
      "Initial Program", "Voice Lead",   "String",      "Mallet",       "Brass",        "Modulated Lead",
      "Backing Lead",    "Riser Lead",   "Noise Hihat", "Noise Snare",  "Noise Cymbal", "Pulse Bass&Tom",
  };
  return isPositiveAndBelow(index, NUM_OF_PRESETS) ? String(names[index]) : String();
}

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

  dsp::ProcessSpec spec = dsp::ProcessSpec();
  spec.sampleRate = sampleRate;
  spec.numChannels = getTotalNumOutputChannels();
  spec.maximumBlockSize = samplesPerBlock;
  initEffecters(spec);

  antiAliasFilter.prepare((int32_t)sampleRate, UP_SAMPLING_FACTOR);

  // 全ボイスは全チャンネルに同じ値を書くので、内部処理はモノラル1chで行い最後に複製する
  upSampleBuffer.setSize(1, samplesPerBlock * UP_SAMPLING_FACTOR);
  upMidi.ensureSize(4096);
}

void PluginProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midiMessages) {
  // IIRフィルタやエンベロープの減衰末尾で出るデノーマルを FTZ/DAZ で潰す（CPU負荷急増とpluginval失敗の防止）
  ScopedNoDenormals noDenormals;
  const auto numSamples = buffer.getNumSamples();
  const auto upNumSamples = numSamples * UP_SAMPLING_FACTOR;

  // 高サンプルのバッファを用意しておく（容量内ならメモリ確保は発生しない）
  buffer.clear();
  upSampleBuffer.setSize(1, upNumSamples, false, false, true);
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
  activeSynth.renderNextBlock(upSampleBuffer, upMidi, 0, upNumSamples);
  // 非アクティブ側はリリース中のボイスだけを鳴らす（アクティブなボイスが無ければ何もしない）
  inactiveSynth.renderNextBlock(upSampleBuffer, emptyMidi, 0, upNumSamples);

  // アンチエイリアス + ダウンサンプリング
  antiAliasFilter.process(buffer, upSampleBuffer);

  // エフェクトセクション
  if (buffer.getNumChannels() == 0) {
    return;
  }
  // ch0 だけ処理して他チャンネルへ複製（各段はチャンネル独立なので結果は全ch処理と同一）
  dsp::AudioBlock<float> audioBlock = dsp::AudioBlock<float>(buffer).getSingleChannelBlock(0);
  dsp::ProcessContextReplacing<float> context(audioBlock);

  // ゲインを上げる
  drive.setGainDecibels(chipOscParameters.VolumeLevel->get());
  drive.process(context);

  // フィルタ処理
  processFilters(context);

  // クリッピング処理
  clipper.process(context);
  for (auto ch = 1; ch < buffer.getNumChannels(); ++ch) {
    buffer.copyFrom(ch, 0, buffer, 0, 0, numSamples);
  }

  // ⑧現時点でオーディオバッファで保持しているサンプルデータをScopeDataCollectorクラスのオブジェクトに渡す。
  scopeDataCollector.process(buffer.getReadPointer(0),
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
      for (auto* group : allParameterGroups()) {
        group->loadParameters(*xmlState);
      }
    }

    // Preset用のパラメータを更新（変数をローカルintで保存しないとシンセ終了時にフリーズする
    currentProgIndex = presetsParameters.ProgramIndex->get();
  }
}

void PluginProcessor::initProgram() {
  *chipOscParameters.OscWaveType = 0;
  *chipOscParameters.VolumeLevel = -20.0f;
  *chipOscParameters.Attack = 0.000f;
  *chipOscParameters.Decay = 0.000f;
  *chipOscParameters.Sustain = 1.0f;
  *chipOscParameters.Release = 0.000f;
  *chipOscParameters.ColorType = 0;
  *chipOscParameters.ColorDuration = 0.1f;

  *sweepParameters.SweepSwitch = 0;
  *sweepParameters.SweepTime = 1.0f;

  *vibratoParameters.VibratoEnable = true;
  *vibratoParameters.VibratoAttackDeleySwitch = true;
  *vibratoParameters.VibratoAmount = 0.0f;
  *vibratoParameters.VibratoSpeed = 0.1000f;
  *vibratoParameters.VibratoAttackTime = 0.0f;

  *midiEchoParameters.IsEchoEnable = false;

  *filterParameters.HicutEnable = false;
  *filterParameters.LowcutEnable = false;

  *wavePatternParameters.PatternEnabled = false;
}

bool PluginProcessor::isPolyMode() const {
  return voicingParameters.VoicingSwitch->getIndex() == 0;
}

std::int32_t PluginProcessor::getNumActiveVoices() const {
  return isPolyMode() ? polySynth.getNumVoices() : monoSynth.getNumVoices();
}

void PluginProcessor::addVoice(Synthesiser& target) {
  target.addVoice(new SimpleVoice(&chipOscParameters, &sweepParameters,
                                  &vibratoParameters, &voicingParameters,
                                  &optionsParameters, &midiEchoParameters,
                                  &waveformMemoryParameters, &wavePatternParameters));
}

// ホストに知らせる残響時間: リリース + (エコー有効なら エコー間隔 × 回数)
double PluginProcessor::getTailLengthSeconds() const {
  double tail = chipOscParameters.Release->get();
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
    if (freq != lastFreq) {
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
