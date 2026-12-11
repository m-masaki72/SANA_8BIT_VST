#pragma once
#include <JuceHeader.h>

namespace {
const std::int32_t WAVESAMPLE_LENGTH = 32;
const std::int32_t WAVEPATTERN_LENGTH = 16;
const std::int32_t WAVEPATTERN_TYPES = 4;
const std::int32_t NUM_OF_PRESETS = 80;  // v2 の 12 個 + V3 の 68 個
const std::int32_t VOICE_MAX = 8;
const std::int32_t UP_SAMPLING_FACTOR = 2;

// ステートXMLの形式バージョン（v1 は属性なし）。読込時にこれがあれば v1 判定をスキップする
const std::int32_t STATE_VERSION = 4;
const String STATE_VERSION_ATTRIBUTE = "version";
const String PRESET_NAME_ATTRIBUTE = "presetName";  // 音色の名前（v3 から）
// エコーの上限（パラメータ範囲と一致させ、バッファを事前確保するのに使う）
const float ECHO_DURATION_MAX = 3.0f;
const std::int32_t ECHO_REPEAT_MAX = 5;

// 選択肢の番号と表示名は下の表 1 か所で決める（並びがそのまま保存値の番号になる）
#define SANA_WAVE_TYPES(X)                    \
  X(WAVE_NES_SQUARE, "NES_Square50%")         \
  X(WAVE_NES_SQUARE25, "NES_Square25%")       \
  X(WAVE_NES_SQUARE125, "NES_Square12.5%")    \
  X(WAVE_NES_TRIANGLE, "NES_Triangle")        \
  X(WAVE_NES_LONG_NOISE, "NES_LongNoise")     \
  X(WAVE_NES_SHORT_NOISE, "NES_ShortNoise")   \
  X(WAVE_SQUARE, "Pure_Square50%")            \
  X(WAVE_SQUARE25, "Pure_Square25%")          \
  X(WAVE_SQUARE125, "Pure_Square12.5%")       \
  X(WAVE_TRIANGLE, "Pure_Triangle")           \
  X(WAVE_SINE, "Pure_Sine")                   \
  X(WAVE_SAW, "Pure_Saw")                     \
  X(WAVE_NOISE, "Pure_Noise")                 \
  X(WAVE_ROUGH_SINE, "Rough_Sine")            \
  X(WAVE_ROUGH_SAW, "Rough_Saw")              \
  X(WAVE_ROUGH_NOISE, "Rough_Noise")          \
  X(WAVE_MEMORY, "Waveform Memory")

#define SANA_COLOR_TYPES(X)                   \
  X(COLOR_NONE, "NONE")                       \
  X(COLOR_ARP_OCTAVE, "ARP_Octave")           \
  X(COLOR_ARP_4TH, "ARP_4th")                 \
  X(COLOR_ARP_5TH, "ARP_5th")                 \
  X(COLOR_ARP_MAJOR, "ARP_Major")             \
  X(COLOR_ARP_MAJOR7TH, "ARP_Major7th")       \
  X(COLOR_ORC_HIT, "ORC_HIT")                 \
  X(COLOR_ORC_HIT2, "ORC_HIT2")               \
  X(COLOR_ORC_HIT3, "ORC_HIT3")

#define SANA_SWEEP_TYPES(X) X(SWEEP_OFF, "OFF") X(SWEEP_POSITIVE, "Positive") X(SWEEP_NEGATIVE, "Negative")

#define SANA_VOICING_TYPES(X) X(VOICING_POLY, "POLY") X(VOICING_MONO, "MONO") X(VOICING_PORTAMENTO, "PORTAMENTO")

#define SANA_ENUM_ENTRY(id, name) id,
#define SANA_NAME_ENTRY(id, name) name,
enum WaveIndex { SANA_WAVE_TYPES(SANA_ENUM_ENTRY) WAVE_TYPE_COUNT };
enum ColorIndex { SANA_COLOR_TYPES(SANA_ENUM_ENTRY) COLOR_TYPE_COUNT };
enum SweepIndex { SANA_SWEEP_TYPES(SANA_ENUM_ENTRY) SWEEP_TYPE_COUNT };
enum VoicingIndex { SANA_VOICING_TYPES(SANA_ENUM_ENTRY) VOICING_TYPE_COUNT };

const StringArray OSC_WAVE_TYPES {SANA_WAVE_TYPES(SANA_NAME_ENTRY)};
const StringArray OSC_COLOR_TYPES {SANA_COLOR_TYPES(SANA_NAME_ENTRY)};
const StringArray SWEEP_SWITCH {SANA_SWEEP_TYPES(SANA_NAME_ENTRY)};
const StringArray VOICING_SWITCH {SANA_VOICING_TYPES(SANA_NAME_ENTRY)};
// レイヤーのフィルタの種類（StateVariableFilter::Type と同じ並び）
const StringArray LAYER_FILTER_TYPES {"LowPass", "HighPass", "BandPass"};
// エフェクト「回路」の機種（Circuit::Model と同じ並び）
const StringArray CIRCUIT_MODELS {"None", "NES", "GameBoy", "PSG", "C64"};
#undef SANA_ENUM_ENTRY
#undef SANA_NAME_ENTRY
}

using ParameterList = std::vector<RangedAudioParameter*>;

// 登録・保存・読込は getParameters() の並び順で、パラメータの型ごとの共通処理で行う
class SynthParametersBase {
 public:
  virtual ~SynthParametersBase() = default;

  virtual ParameterList getParameters() = 0;

  // isHidden が真のパラメータはホストに出さず、このグループが持つ（古い状態の変換にだけ使う）
  void addAllParameters(AudioProcessor& processor,
                        const std::function<bool(const RangedAudioParameter*)>& isHidden = nullptr);
  void saveParameters(XmlElement& xml);
  void loadParameters(const XmlElement& xml);

 private:
  std::vector<std::unique_ptr<RangedAudioParameter>> _hidden;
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
  ChipOscillatorParameters() {}
};

class SweepParameters : public SynthParametersBase {
 public:
  AudioParameterChoice* SweepSwitch;
  AudioParameterFloat* SweepTime;

  SweepParameters(AudioParameterChoice* SweepSwitch,
                  AudioParameterFloat* SweepTime);

  ParameterList getParameters() override;

 private:
  SweepParameters() {}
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
  VibratoParameters() {}
};

class VoicingParameters : public SynthParametersBase {
 public:
  AudioParameterChoice* VoicingSwitch;
  AudioParameterFloat* StepTime;
  AudioParameterFloat* StepSpeed;  // ステップ表の再生速度の倍率 %（両レイヤー共通）

  VoicingParameters(AudioParameterChoice* sweepSwitch,
                    AudioParameterFloat* stepTime,
                    AudioParameterFloat* stepSpeed);

  ParameterList getParameters() override;

 private:
  VoicingParameters() {}
};

class OptionsParameters : public SynthParametersBase {
 public:
  AudioParameterInt* PitchBendRange;
  AudioParameterInt* PitchStandard;

  OptionsParameters(AudioParameterInt* pitchBendRange,
                    AudioParameterInt* pitchStandard);

  ParameterList getParameters() override;

 private:
  OptionsParameters() {}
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
  AudioParameterBool* PingPong;  // V3: 繰り返しを左右交互に返す

  MidiEchoParameters(AudioParameterBool* isEchoEnable,
                     AudioParameterFloat* echoDuration,
                     AudioParameterInt* echoRepeat,
                     AudioParameterFloat* volumeOffset,
                     AudioParameterBool* pingPong);

  ParameterList getParameters() override;

 private:
  MidiEchoParameters() {}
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
  FilterParameters() {}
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

// レイヤーの重ね方（V3）。レイヤー 1 は接頭辞なし、レイヤー 2 は "L2_" の ID
constexpr int LAYER_COUNT = 2;

class LayerParameters : public SynthParametersBase {
 public:
  AudioParameterBool* Enable;
  AudioParameterFloat* Level;       // %（0〜100）
  AudioParameterInt* DetuneSemi;    // 半音
  AudioParameterFloat* DetuneCent;  // セント
  AudioParameterFloat* Pan;         // -100（左）〜 100（右）

  // 音源のつまみ（オシレーター段）
  AudioParameterChoice* FilterType;     // LAYER_FILTER_TYPES
  AudioParameterFloat* Resonance;       // %
  AudioParameterFloat* VelocitySense;   // %（100 で v2 と同じ、0 で常に最大）
  AudioParameterFloat* CutoffKeytrack;  // %（100 で音程と同じだけ Cutoff が動く。基準は C4）
  AudioParameterFloat* ArpeggioDepth;   // %（Arpeggio 行の効き）
  AudioParameterFloat* PitchDepth;      // %（Pitch 行の効き）
  AudioParameterFloat* CutoffDepth;     // %（Cutoff 行の効き。0 で全開）
  AudioParameterFloat* Release;         // ms（余韻: 鍵盤を離して音量の行が終わった後のフェードの長さ。0 で 5 ms）

  explicit LayerParameters(int layerIndex);

  ParameterList getParameters() override;

  static String idPrefix(int layerIndex) { return layerIndex == 0 ? String() : "L" + String(layerIndex + 1) + "_"; }
};

// エフェクト「回路」（V3）。既定値では何もしない
class CircuitParameters : public SynthParametersBase {
 public:
  AudioParameterChoice* Model;   // CIRCUIT_MODELS
  AudioParameterFloat* LowCut;   // Hz（0 でなし）
  AudioParameterFloat* HiCut;    // Hz（20000 でなし）
  AudioParameterFloat* Drive;    // %（DAC の非線形）
  AudioParameterInt* Bits;       // 16 でなし
  AudioParameterFloat* Rate;     // Hz（48000 でなし）
  AudioParameterFloat* Mix;      // %

  CircuitParameters();

  ParameterList getParameters() override;
};

// エフェクト「コーラス」（V3）。量 0（既定）では処理しない
class ChorusParameters : public SynthParametersBase {
 public:
  AudioParameterFloat* Rate;    // Hz
  AudioParameterFloat* Depth;   // %
  AudioParameterFloat* Detune;  // セント
  AudioParameterFloat* Width;   // %
  AudioParameterFloat* Mix;     // %

  ChorusParameters();

  ParameterList getParameters() override;
};

// エフェクト「リバーブ」（V3）。量 0（既定）では処理しない
class ReverbParameters : public SynthParametersBase {
 public:
  AudioParameterFloat* Size;     // %
  AudioParameterFloat* Damping;  // %（高域の減衰）
  AudioParameterFloat* Mix;      // %

  ReverbParameters();

  ParameterList getParameters() override;
};
