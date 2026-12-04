#pragma once

#include <JuceHeader.h>
#include "AmpEnvelope.h"
#include "ColorEnvelope.h"
#include "MIDIEcho.h"
#include "SimpleSound.h"
#include "Waveforms.h"

class SimpleVoice : public SynthesiserVoice {
 public:
  SimpleVoice(ChipOscillatorParameters* chipOscParams,
              SweepParameters* sweepParams, VibratoParameters* vibratoParams,
              VoicingParameters* voicingParams,
              OptionsParameters* optionsParams,
              MidiEchoParameters* midiEchoParams,
              WaveformMemoryParameters* waveformMemoryParams,
              WavePatternParameters* wavePatternParams);

  virtual ~SimpleVoice() = default;

  virtual bool canPlaySound(SynthesiserSound* sound) override;
  virtual void startNote(int midiNoteNumber, float velocity,
                         SynthesiserSound* sound,
                         int currentPitchWheelPosition) override;
  virtual void stopNote(float velocity, bool allowTailOff) override;
  virtual void pitchWheelMoved(int newPitchWheelValue) override;
  virtual void controllerMoved(int controllerNumber,
                               int newControllerValue) override;
  virtual void renderNextBlock(AudioBuffer<float>& outputBuffer,
                               int startSample, int numSamples) override;
  virtual void setCurrentPlaybackSampleRate(double newRate) override;

 private:
  void clear();
  void endVoice();
  void patternWaveClear();
  int patternWaveIndex(int step) const;
  float calcModulationFactor(float angle);
  float angle2wave(float angle, float angleDelta, int waveIndex);
  bool canStartNote();
  void updateEnvParams(AmpEnvelope& ampEnv, AmpEnvelope& vibratoEnv, AmpEnvelope& portaEnv);

  // パラメータを管理するオブジェクトのポインタ変数。
  ChipOscillatorParameters* _chipOscParamsPtr;
  SweepParameters* _sweepParamsPtr;
  VibratoParameters* _vibratoParamsPtr;
  VoicingParameters* _voicingParamsPtr;
  OptionsParameters* _optionsParamsPtr;
  MidiEchoParameters* _midiEchoParamsPtr;
  WaveformMemoryParameters* _waveformMemoryParamsPtr;
  WavePatternParameters* _wavePatternParams;

  //各種エンベロープ， アンプ， ビブラート， ポルタメント用
  AmpEnvelope ampEnv, vibratoEnv, portaEnv;
  // 音色エンベロープ
  ColorEnvelope colorEnv;

  EchoBuffer eb;

  // Waveform用のパラメータ
  Waveforms waveForms;

  float currentAngle = 0.0f;
  float vibratoAngle = 0.0f;
  float angleDelta = 0.0f;
  float portaAngleDelta = 0.0f;
  float level = 0.0f;
  float pitchBend = 0.0f;
  float pitchSweep = 0.0f;

  // このボイスで現在鳴らしている波形のindex（OSC_WAVE_TYPES準拠）
  int currentWaveIndex = 0;

  int patternCounter = 0;
  int patternIndex = 0;
  float patternStepNum = 0.0f;
};
