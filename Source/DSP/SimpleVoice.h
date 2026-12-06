#pragma once

#include <JuceHeader.h>

#include <array>

#include "AmpEnvelope.h"
#include "SimpleSound.h"
#include "StateVariableFilter.h"
#include "StepTable.h"
#include "VoiceEngine.h"
#include "Waveforms.h"

// ステップ表（音量・アルペジオ・ピッチ・波形・カットオフ）で鳴らすボイス
class SimpleVoice : public SynthesiserVoice {
 public:
  SimpleVoice(const VoiceEngine* engine, VibratoParameters* vibratoParams, VoicingParameters* voicingParams,
              OptionsParameters* optionsParams, WaveformMemoryParameters* waveformMemoryParams);

  ~SimpleVoice() override = default;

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
  using RowKind = StepTable::RowKind;

  void clear();
  void endVoice();
  void release();
  void startFadeOut();
  float volumeGain() const;
  float rowValue(RowKind kind) const;
  StepTable::Cursor& cursor(RowKind kind) { return cursors[(size_t)kind]; }
  const StepTable::Cursor& cursor(RowKind kind) const { return cursors[(size_t)kind]; }
  const StepTable::Row& row(RowKind kind) const { return _engine->table.row(kind); }
  float angle2wave(float angle, float angleDelta, int waveIndex);
  void updateEnvParams();

  const VoiceEngine* _engine;
  VibratoParameters* _vibratoParamsPtr;
  VoicingParameters* _voicingParamsPtr;
  OptionsParameters* _optionsParamsPtr;
  WaveformMemoryParameters* _waveformMemoryParamsPtr;

  // ビブラート・ポルタメント用のエンベロープ
  AmpEnvelope vibratoEnv, portaEnv;

  // ステップ表の再生位置（行ごと）
  std::array<StepTable::Cursor, StepTable::ROW_COUNT> cursors;

  // Cutoff 行のフィルタ（行が空なら通さない）
  StateVariableFilter filter;
  ValueSmoother cutoffSmoother;
  float filterHz = -1.0f;

  Waveforms waveForms;

  float currentAngle = 0.0f;
  float vibratoAngle = 0.0f;
  float angleDelta = 0.0f;
  float portaAngleDelta = 0.0f;
  float level = 0.0f;
  float pitchBend = 0.0f;
  int noteNumber = 60;

  // ノートオンからノートオフまで（リリース前）
  bool isHeld = false;

  // リリース点へ飛んだ時の音量の段差を、短い時間で 0 へ戻す
  float jumpOffset = 0.0f;
  int jumpRemaining = 0;
  // 止める前の短いフェードアウト（-1 はなし）
  int fadeRemaining = -1;
  // 段差をつなぐ・フェードアウトのサンプル数
  int smoothSamples = 1;
};
