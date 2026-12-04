#include "SynthParameters.h"

namespace {
const float MIN_DELTA = 0.0001f;

// 波形名を保存する追加属性のサフィックス（OSC_WAVE_TYPES の並び替えに強くするため）
const String WAVE_NAME_SUFFIX = "_NAME";

// v1（OSC_COLOR_TYPE が存在しない頃）の波形リスト。index で保存されていたため名前で読み替える
const StringArray OSC_WAVE_TYPES_V1 {
  "NES_Square50%",  "NES_Square25%",  "NES_Square12.5%", "NES_Triangle",
  "Pure_Square50%", "Pure_Square25%", "Pure_Square12.5%", "Pure_Triangle",
  "Pure_Sine",      "Pure_Saw",       "NES_LongNoise",    "NES_ShortNoise",
  "Pure_Lo-bitNoise", "Waveform Memory",
};

// パラメータ自身のデフォルト値（実値）を返す
float def(const RangedAudioParameter* p) {
  return p->convertFrom0to1(p->getDefaultValue());
}

int defIndex(const RangedAudioParameter* p) {
  return roundToInt(def(p));
}

bool defBool(const RangedAudioParameter* p) {
  return def(p) >= 0.5f;
}

// v1 ステートかどうか（version 属性があれば新形式。無く OSC_COLOR_TYPE も無いのは v1 の保存データ）
bool isV1State(const XmlElement& xml) {
  if (xml.hasAttribute(STATE_VERSION_ATTRIBUTE)) {
    return false;
  }
  return !xml.hasAttribute("OSC_COLOR_TYPE");
}

void saveWaveChoice(XmlElement& xml, AudioParameterChoice* p) {
  xml.setAttribute(p->paramID, p->getIndex());
  xml.setAttribute(p->paramID + WAVE_NAME_SUFFIX, p->getCurrentChoiceName());
}

int loadWaveChoice(const XmlElement& xml, AudioParameterChoice* p) {
  // 1. 名前が保存されていれば名前で引く
  const auto nameAttr = p->paramID + WAVE_NAME_SUFFIX;
  if (xml.hasAttribute(nameAttr)) {
    const auto idx = p->choices.indexOf(xml.getStringAttribute(nameAttr));
    if (idx >= 0) {
      return idx;
    }
  }

  const auto raw = xml.getIntAttribute(p->paramID, defIndex(p));

  // 2. v1 ステートなら旧リストの名前経由で変換する
  if (xml.hasAttribute(p->paramID) && isV1State(xml) && isPositiveAndBelow(raw, OSC_WAVE_TYPES_V1.size())) {
    auto name = OSC_WAVE_TYPES_V1[raw];
    if (name == "Pure_Lo-bitNoise") {
      name = "Rough_Noise";
    }
    const auto idx = p->choices.indexOf(name);
    if (idx >= 0) {
      return idx;
    }
  }

  // 3. それ以外は index のまま
  return raw;
}
}  // namespace

ChipOscillatorParameters::ChipOscillatorParameters(
    AudioParameterChoice* oscWaveType, AudioParameterFloat* volumeLevel,
    AudioParameterFloat* attack, AudioParameterFloat* decay,
    AudioParameterFloat* sustain, AudioParameterFloat* release,
    AudioParameterChoice* colorType, AudioParameterFloat* colorDuration)
    : OscWaveType(oscWaveType),
      VolumeLevel(volumeLevel),
      Attack(attack),
      Decay(decay),
      Sustain(sustain),
      Release(release),
      ColorType(colorType),
      ColorDuration(colorDuration){
}

void ChipOscillatorParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(OscWaveType);
  processor.addParameter(VolumeLevel);
  processor.addParameter(Attack);
  processor.addParameter(Decay);
  processor.addParameter(Sustain);
  processor.addParameter(Release);
  processor.addParameter(ColorType);
  processor.addParameter(ColorDuration);
}

void ChipOscillatorParameters::saveParameters(XmlElement& xml) {
  // 引数で受け取ったXmlElementクラスの参照を介して各パラメータのIDと値のペアをXMLフォーマットで書き込む。
  saveWaveChoice(xml, OscWaveType);
  xml.setAttribute(VolumeLevel->paramID, (double)VolumeLevel->get());
  xml.setAttribute(Attack->paramID, (double)Attack->get());
  xml.setAttribute(Decay->paramID, (double)Decay->get());
  xml.setAttribute(Sustain->paramID, (double)Sustain->get());
  xml.setAttribute(Release->paramID, (double)Release->get());
  xml.setAttribute(ColorType->paramID, ColorType->getIndex());
  xml.setAttribute(ColorDuration->paramID, (double)ColorDuration->get());
}

void ChipOscillatorParameters::loadParameters(XmlElement& xml) {
  // 引数で受け取ったXmlElementクラスの参照を介してXMLフォーマットのデータから各パラメータに対応する値を読み込んで代入する。
  *OscWaveType = loadWaveChoice(xml, OscWaveType);
  *VolumeLevel = (float)xml.getDoubleAttribute(VolumeLevel->paramID, def(VolumeLevel));
  *Attack = (float)xml.getDoubleAttribute(Attack->paramID, def(Attack));
  *Decay = (float)xml.getDoubleAttribute(Decay->paramID, def(Decay));
  *Sustain = (float)xml.getDoubleAttribute(Sustain->paramID, def(Sustain));
  *Release = (float)xml.getDoubleAttribute(Release->paramID, def(Release));
  *ColorType = xml.getIntAttribute(ColorType->paramID, defIndex(ColorType));
  *ColorDuration = (float)xml.getDoubleAttribute(ColorDuration->paramID, def(ColorDuration));
}

//-----------------------------------------------------------------------------------------

SweepParameters::SweepParameters(AudioParameterChoice* sweepSwitch,
                                 AudioParameterFloat* sweepTime)
    : SweepSwitch(sweepSwitch), SweepTime(sweepTime) {}

void SweepParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(SweepSwitch);
  processor.addParameter(SweepTime);
}

void SweepParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(SweepSwitch->paramID, SweepSwitch->getIndex());
  xml.setAttribute(SweepTime->paramID, (double)SweepTime->get());
}

void SweepParameters::loadParameters(XmlElement& xml) {
  *SweepSwitch = xml.getIntAttribute(SweepSwitch->paramID, defIndex(SweepSwitch));
  *SweepTime = (float)xml.getDoubleAttribute(SweepTime->paramID, def(SweepTime));
}

//-----------------------------------------------------------------------------------------

VibratoParameters::VibratoParameters(
    AudioParameterBool* vibratoEnable,
    AudioParameterBool* vibratoAttackDeleySwitch,
    AudioParameterFloat* vibratoAmount, AudioParameterFloat* vibratoSpeed,
    AudioParameterFloat* vibratoAttackTime)
    : VibratoEnable(vibratoEnable),
      VibratoAttackDeleySwitch(vibratoAttackDeleySwitch),
      VibratoAmount(vibratoAmount),
      VibratoSpeed(vibratoSpeed),
      VibratoAttackTime(vibratoAttackTime) {}

void VibratoParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(VibratoEnable);
  processor.addParameter(VibratoAttackDeleySwitch);
  processor.addParameter(VibratoAmount);
  processor.addParameter(VibratoSpeed);
  processor.addParameter(VibratoAttackTime);
}

void VibratoParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(VibratoEnable->paramID, VibratoEnable->get());
  xml.setAttribute(VibratoAttackDeleySwitch->paramID,
                   VibratoAttackDeleySwitch->get());
  xml.setAttribute(VibratoAmount->paramID, (double)VibratoAmount->get());
  xml.setAttribute(VibratoSpeed->paramID, (double)VibratoSpeed->get());
  xml.setAttribute(VibratoAttackTime->paramID,
                   (double)VibratoAttackTime->get());
}

void VibratoParameters::loadParameters(XmlElement& xml) {
  *VibratoEnable = xml.getBoolAttribute(VibratoEnable->paramID, defBool(VibratoEnable));
  *VibratoAttackDeleySwitch =
      xml.getBoolAttribute(VibratoAttackDeleySwitch->paramID, defBool(VibratoAttackDeleySwitch));
  *VibratoAmount = (float)xml.getDoubleAttribute(VibratoAmount->paramID, def(VibratoAmount));
  *VibratoSpeed = (float)xml.getDoubleAttribute(VibratoSpeed->paramID, def(VibratoSpeed));
  *VibratoAttackTime =
      (float)xml.getDoubleAttribute(VibratoAttackTime->paramID, def(VibratoAttackTime));
}

//-----------------------------------------------------------------------------------------

VoicingParameters::VoicingParameters(AudioParameterChoice* voicingSwitch,
                                     AudioParameterFloat* stepTime)
    : VoicingSwitch(voicingSwitch), StepTime(stepTime) {}

void VoicingParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(VoicingSwitch);
  processor.addParameter(StepTime);
}

void VoicingParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(VoicingSwitch->paramID, VoicingSwitch->getIndex());
  xml.setAttribute(StepTime->paramID, (double)StepTime->get());
}

void VoicingParameters::loadParameters(XmlElement& xml) {
  *VoicingSwitch = xml.getIntAttribute(VoicingSwitch->paramID, defIndex(VoicingSwitch));
  *StepTime = (float)xml.getDoubleAttribute(StepTime->paramID, def(StepTime));
}

//-----------------------------------------------------------------------------------------

OptionsParameters::OptionsParameters(AudioParameterInt* pitchBendRange,
                                     AudioParameterInt* pitchStandard)
    : PitchBendRange(pitchBendRange), PitchStandard(pitchStandard) {}

void OptionsParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(PitchBendRange);
  processor.addParameter(PitchStandard);
}

void OptionsParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(PitchBendRange->paramID, (double)PitchBendRange->get());
  xml.setAttribute(PitchStandard->paramID, (double)PitchStandard->get());
}

void OptionsParameters::loadParameters(XmlElement& xml) {
  *PitchBendRange = xml.getIntAttribute(PitchBendRange->paramID, defIndex(PitchBendRange));
  *PitchStandard = xml.getIntAttribute(PitchStandard->paramID, defIndex(PitchStandard));
}

//-----------------------------------------------------------------------------------------

WaveformMemoryParameters::WaveformMemoryParameters() {
  for (auto i = 0; i < WAVESAMPLE_LENGTH; ++i) {
    std::string name = "w" + std::to_string(i);
    // 4bit (0~15)
    WaveSamplesArray[i] = new AudioParameterInt(name, name, 0, 15, 0);
  }
}

void WaveformMemoryParameters::addAllParameters(AudioProcessor& processor) {
  for (auto i = 0; i < WAVESAMPLE_LENGTH; ++i) {
    processor.addParameter(WaveSamplesArray[i]);
  }
}

void WaveformMemoryParameters::saveParameters(XmlElement& xml) {
  for (auto i = 0; i < WAVESAMPLE_LENGTH; ++i) {
    xml.setAttribute(WaveSamplesArray[i]->paramID,
                     (std::int32_t)WaveSamplesArray[i]->get());
  }
}

void WaveformMemoryParameters::loadParameters(XmlElement& xml) {
  for (auto i = 0; i < WAVESAMPLE_LENGTH; ++i) {
    *WaveSamplesArray[i] = xml.getIntAttribute(WaveSamplesArray[i]->paramID, defIndex(WaveSamplesArray[i]));
  }
}

//-----------------------------------------------------------------------------------------

MidiEchoParameters::MidiEchoParameters(AudioParameterBool* isEchoEnable,
                                       AudioParameterFloat* echoDuration,
                                       AudioParameterInt* echoRepeat,
                                       AudioParameterFloat* volumeOffset)
    : IsEchoEnable(isEchoEnable),
      EchoDuration(echoDuration),
      EchoRepeat(echoRepeat),
      VolumeOffset(volumeOffset) {}

void MidiEchoParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(IsEchoEnable);
  processor.addParameter(EchoDuration);
  processor.addParameter(EchoRepeat);
  processor.addParameter(VolumeOffset);
}

void MidiEchoParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(IsEchoEnable->paramID, IsEchoEnable->get());
  xml.setAttribute(EchoDuration->paramID, (double)EchoDuration->get());
  xml.setAttribute(EchoRepeat->paramID, EchoRepeat->get());
  xml.setAttribute(VolumeOffset->paramID, (double)VolumeOffset->get());
}

void MidiEchoParameters::loadParameters(XmlElement& xml) {
  *IsEchoEnable = xml.getBoolAttribute(IsEchoEnable->paramID, defBool(IsEchoEnable));
  *EchoDuration = (float)xml.getDoubleAttribute(EchoDuration->paramID, def(EchoDuration));
  *EchoRepeat = xml.getIntAttribute(EchoRepeat->paramID, defIndex(EchoRepeat));
  *VolumeOffset = (float)xml.getDoubleAttribute(VolumeOffset->paramID, def(VolumeOffset));
}

//-----------------------------------------------------------------------------------------

FilterParameters::FilterParameters(AudioParameterBool* hicutEnable,
                                   AudioParameterBool* lowcutEnable,
                                   AudioParameterFloat* hicutFreq,
                                   AudioParameterFloat* lowcutFreq)
    : HicutEnable(hicutEnable),
      LowcutEnable(lowcutEnable),
      HicutFreq(hicutFreq),
      LowcutFreq(lowcutFreq) {}

void FilterParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(HicutEnable);
  processor.addParameter(LowcutEnable);
  processor.addParameter(HicutFreq);
  processor.addParameter(LowcutFreq);
}

void FilterParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(HicutEnable->paramID, HicutEnable->get());
  xml.setAttribute(LowcutEnable->paramID, LowcutEnable->get());
  xml.setAttribute(HicutFreq->paramID, (double)HicutFreq->get());
  xml.setAttribute(LowcutFreq->paramID, (double)LowcutFreq->get());
}

void FilterParameters::loadParameters(XmlElement& xml) {
  *HicutEnable = xml.getBoolAttribute(HicutEnable->paramID, defBool(HicutEnable));
  *LowcutEnable = xml.getBoolAttribute(LowcutEnable->paramID, defBool(LowcutEnable));
  *HicutFreq = (float)xml.getDoubleAttribute(HicutFreq->paramID, def(HicutFreq));
  *LowcutFreq = (float)xml.getDoubleAttribute(LowcutFreq->paramID, def(LowcutFreq));
}

//-----------------------------------------------------------------------------------------

PresetsParameters::PresetsParameters() {
  // プリセット選択はホストの program 機能経由で行うため、オートメーション対象にはしない（IDは互換のため不変）
  ProgramIndex = new AudioParameterInt("PROGRAM_INDEX", "Program-Index", 0, NUM_OF_PRESETS - 1, 0,
                                       AudioParameterIntAttributes().withAutomatable(false));
}

void PresetsParameters::addAllParameters(AudioProcessor& processor) {
  processor.addParameter(ProgramIndex);
}

void PresetsParameters::saveParameters(XmlElement& xml) {
  xml.setAttribute(ProgramIndex->paramID, ProgramIndex->get());
}

void PresetsParameters::loadParameters(XmlElement& xml) {
  *ProgramIndex = xml.getIntAttribute(ProgramIndex->paramID, defIndex(ProgramIndex));
}

//-----------------------------------------------------------------------------------------

WavePatternParameters::WavePatternParameters() {
  for (auto i = 0; i < WAVEPATTERN_LENGTH; ++i) {
    std::string name = "WavePattern" + std::to_string(i);
    // WaveTypes のスロット番号 (0 ~ WAVEPATTERN_TYPES-1)
    WavePatternArray[i] = new AudioParameterInt(name, name, 0, WAVEPATTERN_TYPES - 1, 0);
  }

  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    std::string name = "WavePatternType" + std::to_string(i);
    WaveTypes[i] = new AudioParameterChoice(name, name, OSC_WAVE_TYPES, 0);
  }

  PatternEnabled = new AudioParameterBool("PATTERN_ENABLE", "Pattern-Enable", false);
  LoopEnabled = new AudioParameterBool("PATTERN_LOOP_ENABLE", "Pattern-Loop-Enable", true);
  StepTime = new AudioParameterFloat("PATTERN_STEP_TIME", "Pattern-Step-Time", {0.000f, 1.0f, MIN_DELTA}, 0.10f);
}

void WavePatternParameters::addAllParameters(AudioProcessor& processor) {
  for (auto i = 0; i < WAVEPATTERN_LENGTH; ++i) {
    processor.addParameter(WavePatternArray[i]);
  }
  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    processor.addParameter(WaveTypes[i]);
  }
  processor.addParameter(PatternEnabled);
  processor.addParameter(LoopEnabled);
  processor.addParameter(StepTime);
}

void WavePatternParameters::saveParameters(XmlElement& xml) {
  for (auto i = 0; i < WAVEPATTERN_LENGTH; ++i) {
    xml.setAttribute(WavePatternArray[i]->paramID, (std::int32_t)WavePatternArray[i]->get());
  }
  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    saveWaveChoice(xml, WaveTypes[i]);
  }
  xml.setAttribute(PatternEnabled->paramID, PatternEnabled->get());
  xml.setAttribute(LoopEnabled->paramID, LoopEnabled->get());
  xml.setAttribute(StepTime->paramID, (double)StepTime->get());
}

void WavePatternParameters::loadParameters(XmlElement& xml) {
  for (auto i = 0; i < WAVEPATTERN_LENGTH; ++i) {
    *WavePatternArray[i] = xml.getIntAttribute(WavePatternArray[i]->paramID, defIndex(WavePatternArray[i]));
  }
  for (auto i = 0; i < WAVEPATTERN_TYPES; ++i) {
    *WaveTypes[i] = loadWaveChoice(xml, WaveTypes[i]);
  }
  *PatternEnabled = xml.getBoolAttribute(PatternEnabled->paramID, defBool(PatternEnabled));
  *LoopEnabled = xml.getBoolAttribute(LoopEnabled->paramID, defBool(LoopEnabled));
  *StepTime = (float)xml.getDoubleAttribute(StepTime->paramID, def(StepTime));
}

//-----------------------------------------------------------------------------------------
