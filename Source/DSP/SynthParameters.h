#pragma once
#include <JuceHeader.h>

namespace {
const std::int32_t WAVESAMPLE_LENGTH = 32;
const std::int32_t WAVEPATTERN_LENGTH = 16;
const std::int32_t WAVEPATTERN_TYPES = 4;
const std::int32_t NUM_OF_PRESETS = 12;
const std::int32_t VOICE_MAX = 8;
const std::int32_t UP_SAMPLING_FACTOR = 2;

// ステートXMLの形式バージョン（v1 は属性なし）。読込時にこれがあれば v1 判定をスキップする
const std::int32_t STATE_VERSION = 3;
const String STATE_VERSION_ATTRIBUTE = "version";
// エコーの上限（パラメータ範囲と一致させ、バッファを事前確保するのに使う）
const float ECHO_DURATION_MAX = 3.0f;
const std::int32_t ECHO_REPEAT_MAX = 5;

const StringArray OSC_WAVE_TYPES {
  "NES_Square50%",    "NES_Square25%",  "NES_Square12.5%",
  "NES_Triangle",     "NES_LongNoise",  "NES_ShortNoise",
  "Pure_Square50%",   "Pure_Square25%",
  "Pure_Square12.5%", "Pure_Triangle",
  "Pure_Sine",        "Pure_Saw",       "Pure_Noise",       
  "Rough_Sine",       "Rough_Saw",      "Rough_Noise",      
  "Waveform Memory",
};

const StringArray OSC_COLOR_TYPES {
  "NONE",
  "ARP_Octave",
  "ARP_4th",
  "ARP_5th",
  "ARP_Major",
  "ARP_Major7th",
  "ORC_HIT",
  "ORC_HIT2",
  "ORC_HIT3",
};
}

using ParameterList = std::vector<RangedAudioParameter*>;

// 登録・保存・読込は getParameters() の並び順で、パラメータの型ごとの共通処理で行う
class SynthParametersBase {
 public:
  virtual ~SynthParametersBase() = default;

  virtual ParameterList getParameters() = 0;

  void addAllParameters(AudioProcessor& processor);
  void saveParameters(XmlElement& xml);
  void loadParameters(const XmlElement& xml);
};

class ChipOscillatorParameters : public SynthParametersBase {
 public:
  AudioParameterChoice* OscWaveType;
  AudioParameterFloat* VolumeLevel;
  AudioParameterFloat* Attack;
  AudioParameterFloat* Decay;
  AudioParameterFloat* Sustain;
  AudioParameterFloat* Release;
  AudioParameterChoice* ColorType;
  AudioParameterFloat* ColorDuration;

  ChipOscillatorParameters(AudioParameterChoice* OscWaveType,
                           AudioParameterFloat* volumeLevel,
                           AudioParameterFloat* attack,
                           AudioParameterFloat* decay,
                           AudioParameterFloat* sustain,
                           AudioParameterFloat* release,
                           AudioParameterChoice* colorType,
                           AudioParameterFloat* colorDuration);

  ParameterList getParameters() override;

 private:
  ChipOscillatorParameters(){};
};

class SweepParameters : public SynthParametersBase {
 public:
  AudioParameterChoice* SweepSwitch;
  AudioParameterFloat* SweepTime;

  SweepParameters(AudioParameterChoice* SweepSwitch,
                  AudioParameterFloat* SweepTime);

  ParameterList getParameters() override;

 private:
  SweepParameters(){};
};

class VibratoParameters : public SynthParametersBase {
 public:
  AudioParameterBool* VibratoEnable;
  AudioParameterBool* VibratoAttackDeleySwitch;
  AudioParameterFloat* VibratoAmount;
  AudioParameterFloat* VibratoSpeed;
  AudioParameterFloat* VibratoAttackTime;

  VibratoParameters(AudioParameterBool* vibratoEnable,
                    AudioParameterBool* attackDeleySwitch,
                    AudioParameterFloat* vibratoAmount,
                    AudioParameterFloat* vibratoSpeed,
                    AudioParameterFloat* vibratoAttackTime);

  ParameterList getParameters() override;

 private:
  VibratoParameters(){};
};

class VoicingParameters : public SynthParametersBase {
 public:
  AudioParameterChoice* VoicingSwitch;
  AudioParameterFloat* StepTime;

  VoicingParameters(AudioParameterChoice* sweepSwitch,
                    AudioParameterFloat* stepTime);

  ParameterList getParameters() override;

 private:
  VoicingParameters(){};
};

class OptionsParameters : public SynthParametersBase {
 public:
  AudioParameterInt* PitchBendRange;
  AudioParameterInt* PitchStandard;

  OptionsParameters(AudioParameterInt* pitchBendRange,
                    AudioParameterInt* pitchStandard);

  ParameterList getParameters() override;

 private:
  OptionsParameters(){};
};

class WaveformMemoryParameters : public SynthParametersBase {
 public:
  AudioParameterInt* WaveSamplesArray[WAVESAMPLE_LENGTH];

  WaveformMemoryParameters();

  ParameterList getParameters() override;

 private:
};

class MidiEchoParameters : public SynthParametersBase {
 public:
  AudioParameterBool* IsEchoEnable;
  AudioParameterFloat* EchoDuration;
  AudioParameterInt* EchoRepeat;
  AudioParameterFloat* VolumeOffset;

  MidiEchoParameters(AudioParameterBool* isEchoEnable,
                     AudioParameterFloat* echoDuration,
                     AudioParameterInt* echoRepeat,
                     AudioParameterFloat* volumeOffset);

  ParameterList getParameters() override;

 private:
  MidiEchoParameters(){};
};

class FilterParameters : public SynthParametersBase {
 public:
  AudioParameterBool* HicutEnable;
  AudioParameterBool* LowcutEnable;
  AudioParameterFloat* HicutFreq;
  AudioParameterFloat* LowcutFreq;

  FilterParameters(AudioParameterBool* hicutEnable,
                   AudioParameterBool* lowcutEnable,
                   AudioParameterFloat* hicutFreq,
                   AudioParameterFloat* lowcutFreq);

  ParameterList getParameters() override;

 private:
  FilterParameters(){};
};

class PresetsParameters : public SynthParametersBase {
 public:
  AudioParameterInt* ProgramIndex;
  PresetsParameters();

  ParameterList getParameters() override;

 private:
};

class WavePatternParameters : public SynthParametersBase {
 public:
  AudioParameterInt* WavePatternArray[WAVEPATTERN_LENGTH];
  AudioParameterChoice* WaveTypes[WAVEPATTERN_TYPES];
  AudioParameterBool* PatternEnabled;
  AudioParameterBool* LoopEnabled;
  AudioParameterFloat* StepTime;

  WavePatternParameters();

  ParameterList getParameters() override;

 private:
};