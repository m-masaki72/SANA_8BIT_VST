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

// 波形選択（OSC_WAVE_TYPES）は名前も保存し、並び替えや v1 からの読込に対応する
bool isWaveChoice(const AudioParameterChoice* p) {
  return p->choices == OSC_WAVE_TYPES;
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

// 型ごとの保存形式: Float=実数, Int/Bool=整数, Choice=index（波形は名前も）
void saveParam(XmlElement& xml, RangedAudioParameter* param) {
  if (auto* f = dynamic_cast<AudioParameterFloat*>(param)) {
    xml.setAttribute(f->paramID, (double)f->get());
  } else if (auto* i = dynamic_cast<AudioParameterInt*>(param)) {
    xml.setAttribute(i->paramID, i->get());
  } else if (auto* b = dynamic_cast<AudioParameterBool*>(param)) {
    xml.setAttribute(b->paramID, b->get());
  } else if (auto* c = dynamic_cast<AudioParameterChoice*>(param)) {
    if (isWaveChoice(c)) {
      saveWaveChoice(xml, c);
    } else {
      xml.setAttribute(c->paramID, c->getIndex());
    }
  } else {
    jassertfalse;
  }
}

// 属性が無ければパラメータ自身のデフォルト値に戻す
void loadParam(const XmlElement& xml, RangedAudioParameter* param) {
  if (auto* f = dynamic_cast<AudioParameterFloat*>(param)) {
    *f = (float)xml.getDoubleAttribute(f->paramID, def(f));
  } else if (auto* i = dynamic_cast<AudioParameterInt*>(param)) {
    *i = xml.getIntAttribute(i->paramID, defIndex(i));
  } else if (auto* b = dynamic_cast<AudioParameterBool*>(param)) {
    *b = xml.getBoolAttribute(b->paramID, defBool(b));
  } else if (auto* c = dynamic_cast<AudioParameterChoice*>(param)) {
    *c = isWaveChoice(c) ? loadWaveChoice(xml, c) : xml.getIntAttribute(c->paramID, defIndex(c));
  } else {
    jassertfalse;
  }
}
}  // namespace

void SynthParametersBase::addAllParameters(AudioProcessor& processor,
                                           const std::function<bool(const RangedAudioParameter*)>& isHidden) {
  for (auto* p : getParameters()) {
    if (isHidden != nullptr && isHidden(p)) {
      _hidden.emplace_back(p);
    } else {
      processor.addParameter(p);
    }
  }
}

void SynthParametersBase::saveParameters(XmlElement& xml) {
  for (auto* p : getParameters()) {
    saveParam(xml, p);
  }
}

void SynthParametersBase::loadParameters(const XmlElement& xml) {
  for (auto* p : getParameters()) {
    loadParam(xml, p);
  }
}

//-----------------------------------------------------------------------------------------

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

ParameterList ChipOscillatorParameters::getParameters() {
  return {OscWaveType, VolumeLevel, Attack, Decay, Sustain, Release, ColorType, ColorDuration};
}

//-----------------------------------------------------------------------------------------

SweepParameters::SweepParameters(AudioParameterChoice* sweepSwitch,
                                 AudioParameterFloat* sweepTime)
    : SweepSwitch(sweepSwitch), SweepTime(sweepTime) {}

ParameterList SweepParameters::getParameters() {
  return {SweepSwitch, SweepTime};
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

ParameterList VibratoParameters::getParameters() {
  return {VibratoEnable, VibratoAttackDeleySwitch, VibratoAmount, VibratoSpeed, VibratoAttackTime};
}

//-----------------------------------------------------------------------------------------

VoicingParameters::VoicingParameters(AudioParameterChoice* voicingSwitch,
                                     AudioParameterFloat* stepTime,
                                     AudioParameterFloat* stepSpeed)
    : VoicingSwitch(voicingSwitch), StepTime(stepTime), StepSpeed(stepSpeed) {}

ParameterList VoicingParameters::getParameters() {
  return {VoicingSwitch, StepTime, StepSpeed};
}

//-----------------------------------------------------------------------------------------

OptionsParameters::OptionsParameters(AudioParameterInt* pitchBendRange,
                                     AudioParameterInt* pitchStandard)
    : PitchBendRange(pitchBendRange), PitchStandard(pitchStandard) {}

ParameterList OptionsParameters::getParameters() {
  return {PitchBendRange, PitchStandard};
}

//-----------------------------------------------------------------------------------------

WaveformMemoryParameters::WaveformMemoryParameters() {
  for (auto i = 0; i < WAVESAMPLE_LENGTH; ++i) {
    std::string name = "w" + std::to_string(i);
    // 4bit (0~15)
    WaveSamplesArray[i] = new AudioParameterInt(name, name, 0, 15, 0);
  }
}

ParameterList WaveformMemoryParameters::getParameters() {
  return ParameterList(std::begin(WaveSamplesArray), std::end(WaveSamplesArray));
}

//-----------------------------------------------------------------------------------------

MidiEchoParameters::MidiEchoParameters(AudioParameterBool* isEchoEnable,
                                       AudioParameterFloat* echoDuration,
                                       AudioParameterInt* echoRepeat,
                                       AudioParameterFloat* volumeOffset,
                                       AudioParameterBool* pingPong)
    : IsEchoEnable(isEchoEnable),
      EchoDuration(echoDuration),
      EchoRepeat(echoRepeat),
      VolumeOffset(volumeOffset),
      PingPong(pingPong) {}

ParameterList MidiEchoParameters::getParameters() {
  return {IsEchoEnable, EchoDuration, EchoRepeat, VolumeOffset, PingPong};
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

ParameterList FilterParameters::getParameters() {
  return {HicutEnable, LowcutEnable, HicutFreq, LowcutFreq};
}

//-----------------------------------------------------------------------------------------

PresetsParameters::PresetsParameters() {
  // プリセット選択はホストの program 機能経由で行うため、オートメーション対象にはしない（IDは互換のため不変）
  ProgramIndex = new AudioParameterInt("PROGRAM_INDEX", "Program-Index", 0, NUM_OF_PRESETS - 1, 0,
                                       AudioParameterIntAttributes().withAutomatable(false));
}

ParameterList PresetsParameters::getParameters() {
  return {ProgramIndex};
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

ParameterList WavePatternParameters::getParameters() {
  ParameterList list(std::begin(WavePatternArray), std::end(WavePatternArray));
  list.insert(list.end(), std::begin(WaveTypes), std::end(WaveTypes));
  list.insert(list.end(), {PatternEnabled, LoopEnabled, StepTime});
  return list;
}

//-----------------------------------------------------------------------------------------

LayerParameters::LayerParameters(int layerIndex) {
  const auto prefix = idPrefix(layerIndex);
  const auto name = "Layer" + String(layerIndex + 1) + "-";
  Enable = new AudioParameterBool(prefix + "LAYER_ENABLE", name + "Enable", layerIndex == 0);
  Level = new AudioParameterFloat(prefix + "LAYER_LEVEL", name + "Level", {0.0f, 100.0f, 0.1f}, 100.0f);
  DetuneSemi = new AudioParameterInt(prefix + "LAYER_DETUNE_SEMI", name + "Detune-Semi", -24, 24, 0);
  DetuneCent = new AudioParameterFloat(prefix + "LAYER_DETUNE_CENT", name + "Detune-Cent", {-100.0f, 100.0f, 0.1f}, 0.0f);
  Pan = new AudioParameterFloat(prefix + "LAYER_PAN", name + "Pan", {-100.0f, 100.0f, 0.1f}, 0.0f);
  const NormalisableRange<float> percent{0.0f, 100.0f, 0.1f};
  FilterType = new AudioParameterChoice(prefix + "LAYER_FILTER_TYPE", name + "Filter-Type", LAYER_FILTER_TYPES, 0);
  Resonance = new AudioParameterFloat(prefix + "LAYER_RESONANCE", name + "Resonance", percent, 0.0f);
  VelocitySense = new AudioParameterFloat(prefix + "LAYER_VELOCITY_SENSE", name + "Velocity-Sense", percent, 100.0f);
  CutoffKeytrack = new AudioParameterFloat(prefix + "LAYER_CUTOFF_KEYTRACK", name + "Cutoff-Keytrack", percent, 0.0f);
  ArpeggioDepth = new AudioParameterFloat(prefix + "LAYER_ARPEGGIO_DEPTH", name + "Arpeggio-Depth", percent, 100.0f);
  PitchDepth = new AudioParameterFloat(prefix + "LAYER_PITCH_DEPTH", name + "Pitch-Depth", percent, 100.0f);
  CutoffDepth = new AudioParameterFloat(prefix + "LAYER_CUTOFF_DEPTH", name + "Cutoff-Depth", percent, 100.0f);
  Release = new AudioParameterFloat(prefix + "LAYER_RELEASE", name + "Release", {0.0f, 5000.0f, 1.0f, 0.35f}, 0.0f);
}

ParameterList LayerParameters::getParameters() {
  return {Enable,        Level,          DetuneSemi,    DetuneCent, Pan,         FilterType, Resonance,
          VelocitySense, CutoffKeytrack, ArpeggioDepth, PitchDepth, CutoffDepth, Release};
}

//-----------------------------------------------------------------------------------------

CircuitParameters::CircuitParameters() {
  Model = new AudioParameterChoice("CIRCUIT_TYPE", "Circuit-Type", CIRCUIT_MODELS, 0);
  LowCut = new AudioParameterFloat("CIRCUIT_LOWCUT", "Circuit-LowCut", {0.0f, 2000.0f, 0.1f, 0.3f}, 0.0f);
  HiCut = new AudioParameterFloat("CIRCUIT_HICUT", "Circuit-HiCut", {1000.0f, 20000.0f, 1.0f, 0.4f}, 20000.0f);
  Drive = new AudioParameterFloat("CIRCUIT_DRIVE", "Circuit-Drive", {0.0f, 100.0f, 0.1f}, 0.0f);
  Bits = new AudioParameterInt("CIRCUIT_BITS", "Circuit-Bits", 1, 16, 16);
  Rate = new AudioParameterFloat("CIRCUIT_RATE", "Circuit-Rate", {1000.0f, 48000.0f, 1.0f, 0.4f}, 48000.0f);
  Mix = new AudioParameterFloat("CIRCUIT_MIX", "Circuit-Mix", {0.0f, 100.0f, 0.1f}, 100.0f);
}

ParameterList CircuitParameters::getParameters() { return {Model, LowCut, HiCut, Drive, Bits, Rate, Mix}; }

//-----------------------------------------------------------------------------------------

ChorusParameters::ChorusParameters() {
  Rate = new AudioParameterFloat("CHORUS_RATE", "Chorus-Rate", {0.05f, 8.0f, 0.01f, 0.4f}, 0.8f);
  Depth = new AudioParameterFloat("CHORUS_DEPTH", "Chorus-Depth", {0.0f, 100.0f, 0.1f}, 30.0f);
  Detune = new AudioParameterFloat("CHORUS_DETUNE", "Chorus-Detune", {0.0f, 50.0f, 0.1f}, 0.0f);
  Width = new AudioParameterFloat("CHORUS_WIDTH", "Chorus-Width", {0.0f, 100.0f, 0.1f}, 70.0f);
  Mix = new AudioParameterFloat("CHORUS_MIX", "Chorus-Mix", {0.0f, 100.0f, 0.1f}, 0.0f);
}

ParameterList ChorusParameters::getParameters() { return {Rate, Depth, Detune, Width, Mix}; }

//-----------------------------------------------------------------------------------------

ReverbParameters::ReverbParameters() {
  Size = new AudioParameterFloat("REVERB_SIZE", "Reverb-Size", {0.0f, 100.0f, 0.1f}, 50.0f);
  Damping = new AudioParameterFloat("REVERB_DAMPING", "Reverb-Damping", {0.0f, 100.0f, 0.1f}, 50.0f);
  Mix = new AudioParameterFloat("REVERB_MIX", "Reverb-Mix", {0.0f, 100.0f, 0.1f}, 0.0f);
}

ParameterList ReverbParameters::getParameters() { return {Size, Damping, Mix}; }
