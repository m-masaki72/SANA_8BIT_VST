#pragma once

#include <JuceHeader.h>

#include <array>

#include "AmpEnvelope.h"
#include "SimpleSound.h"
#include "StateVariableFilter.h"
#include "StepTable.h"
#include "SynthParameters.h"
#include "VoiceEngine.h"
#include "Waveforms.h"

// ステップ表（音量・アルペジオ・ピッチ・波形・カットオフ）で鳴らすボイス。
// 1 ノートで有効なレイヤー（最大 2 枚）をそれぞれの表で鳴らし、パンを付けて L/R に足す
class SimpleVoice : public SynthesiserVoice {
 public:
  SimpleVoice(const VoiceEngine* engine, VibratoParameters* vibratoParams, VoicingParameters* voicingParams,
              OptionsParameters* optionsParams);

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

  // レイヤー 1 枚ぶんの再生の状態
  struct Layer {
    const LayerEngine* engine = nullptr;
    bool active = false;

    // ステップ表の再生位置（行ごと）
    std::array<StepTable::Cursor, StepTable::ROW_COUNT> cursors;

    // Cutoff 行のフィルタ（行が空なら通さない）
    StateVariableFilter filter;
    ValueSmoother cutoffSmoother;
    float filterHz = -1.0f;

    Waveforms waveForms;
    float currentAngle = 0.0f;

    // リリース点へ飛んだ時の音量の段差を、短い時間で 0 へ戻す
    float jumpOffset = 0.0f;
    int jumpRemaining = 0;
    // 止める前の短いフェードアウト（-1 はなし）
    int fadeRemaining = -1;

    // ブロックの頭で決めるもの
    std::array<double, StepTable::ROW_COUNT> stepsPerSample{};
    bool useFilter = false;
    bool fixedArpeggio = false;
    // 2^(セント / 1200) はセントが変わった時だけ計算し直す
    float tableCents = 0.0f;
    float tableFactor = 1.0f;

    const StepTable::Row& row(RowKind kind) const { return engine->table.row(kind); }
    StepTable::Cursor& cursor(RowKind kind) { return cursors[(size_t)kind]; }
    const StepTable::Cursor& cursor(RowKind kind) const { return cursors[(size_t)kind]; }
    float rowValue(RowKind kind) const { return cursor(kind).value(row(kind), kind); }
    float volumeGain(int smoothSamples) const;
    void clear();
    void start();
    void release(int smoothSamples);
    void startFadeOut(int smoothSamples);
  };

  void clear();
  void endVoice();
  void release();
  void updateEnvParams();
  bool anyLayerActive() const;

  const VoiceEngine* _engine;
  VibratoParameters* _vibratoParamsPtr;
  VoicingParameters* _voicingParamsPtr;
  OptionsParameters* _optionsParamsPtr;

  std::array<Layer, ENGINE_LAYERS> layers;

  // ビブラート・ポルタメント用のエンベロープ（ビブラートはレイヤー 1 だけ）
  AmpEnvelope vibratoEnv, portaEnv;

  float vibratoAngle = 0.0f;
  float angleDelta = 0.0f;
  float portaAngleDelta = 0.0f;
  float level = 0.0f;
  float pitchBend = 0.0f;
  int noteNumber = 60;

  // ノートオンからノートオフまで（リリース前）
  bool isHeld = false;

  // 段差をつなぐ・フェードアウトのサンプル数
  int smoothSamples = 1;
};
