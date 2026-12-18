#pragma once

#include <JuceHeader.h>

#include <array>

#include "AmpEnvelope.h"
#include "ChannelVolume.h"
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
  SimpleVoice(const VoiceEngine* engine, std::array<VibratoParameters*, ENGINE_LAYERS> vibratoParams,
              VoicingParameters* voicingParams, OptionsParameters* optionsParams,
              const ChannelVolume* channelVolume = nullptr);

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

  // 行の今のステップ位置（レイヤーが鳴っていない・行が空なら -1）。SEQUENCE の再生位置の表示用
  int stepPosition(int layer, int row) const;

 private:
  using RowKind = StepTable::RowKind;

  // レイヤー 1 枚ぶんの再生の状態
  struct Layer {
    const LayerEngine* engine = nullptr;
    VibratoParameters* vibratoParams = nullptr;
    bool active = false;

    // ステップ表の再生位置（行ごと）
    std::array<StepTable::Cursor, StepTable::ROW_COUNT> cursors;

    // Cutoff 行のフィルタ（行が空なら通さない）
    StateVariableFilter filter;
    ValueSmoother cutoffSmoother;
    float filterHz = -1.0f;
    float filterResonance = -1.0f;
    float keytrackFactor = 1.0f;  // Cutoff のキー追従（ノートの頭で決める周波数の倍率）

    // ビブラート（レイヤーごと）
    AmpEnvelope vibratoEnv{0.0f, 0.1f, 1.0f, 0.1f};
    float vibratoAngle = 0.0f;
    float vibratoFactor = 1.0f;  // 今のピッチの倍率（間引いて計算した値を直線で結ぶ）
    float vibratoSlope = 0.0f;
    int vibratoCountdown = 0;

    Waveforms waveForms;
    float currentAngle = 0.0f;

    // リリース点へ飛んだ時の音量の段差を、短い時間で 0 へ戻す
    float jumpOffset = 0.0f;
    int jumpRemaining = 0;
    // 止める前のフェードアウト（-1 はなし）。長さは余韻のつまみ（最短は段差をつなぐ長さ）
    int fadeRemaining = -1;
    int fadeLength = 1;
    int releaseSamples = 1;  // ブロックの頭で決める余韻のサンプル数

    // ブロックの頭で決めるもの
    std::array<double, StepTable::ROW_COUNT> stepsPerSample{};
    bool useFilter = false;
    bool fixedArpeggio = false;
    float velocityLevel = 0.0f;  // ベロシティ感度をかけた音量
    bool vibratoOn = false;      // 有効で、遅れの途中でない
    float vibratoAmount = 0.0f;
    float vibratoStep = 0.0f;
    // 2^(セント / 1200) はセントが変わった時だけ計算し直す
    float tableCents = 0.0f;
    float tableFactor = 1.0f;

    const StepTable::Row& row(RowKind kind) const { return engine->table.row(kind); }
    StepTable::Cursor& cursor(RowKind kind) { return cursors[(size_t)kind]; }
    const StepTable::Cursor& cursor(RowKind kind) const { return cursors[(size_t)kind]; }
    float rowValue(RowKind kind) const { return cursor(kind).value(row(kind), kind); }
    float volumeGain(int smooth) const;
    float cutoffHz() const;  // Cutoff 行・深さ・キー追従から
    void clear();
    void start(int note);
    void release(int smooth, int fade);
    void startFadeOut(int samples);
  };

  void clear();
  void endVoice();
  void release();
  void updateEnvParams();
  bool anyLayerActive() const;
  int releaseSamplesOf(const Layer& l) const;

  const VoiceEngine* _engine;
  VoicingParameters* _voicingParamsPtr;
  OptionsParameters* _optionsParamsPtr;
  // MIDI の CC#7 / CC#11（nullptr なら掛けない）
  const ChannelVolume* _channelVolume;
  int midiChannel = 1;
  ValueSmoother channelGain;

  std::array<Layer, ENGINE_LAYERS> layers;

  // ポルタメント用のエンベロープ（両レイヤー共通）
  AmpEnvelope portaEnv;

  float angleDelta = 0.0f;
  float portaAngleDelta = 0.0f;
  float noteVelocity = 0.0f;
  float pitchBend = 0.0f;
  int noteNumber = 60;

  // ノートオンからノートオフまで（リリース前）
  bool isHeld = false;

  // 段差をつなぐ・フェードアウトのサンプル数
  int smoothSamples = 1;

  // ボイススチールのデクリック: 最後に出した値と、次の音の頭に足して 0 へ戻す段差（clear では消さない）
  float lastOutL = 0.0f, lastOutR = 0.0f;
  float declickL = 0.0f, declickR = 0.0f;
  int declickRemaining = 0;
};
