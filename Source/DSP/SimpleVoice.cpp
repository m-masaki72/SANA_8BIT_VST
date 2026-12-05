#include "SimpleVoice.h"
#include "DspUtils.h"

namespace {
const float TWO_PI = MathConstants<float>::twoPi;

// OSC_WAVE_TYPES の並びと一致させること
enum WaveIndex {
  WAVE_NES_SQUARE = 0,
  WAVE_NES_SQUARE25,
  WAVE_NES_SQUARE125,
  WAVE_NES_TRIANGLE,
  WAVE_NES_LONG_NOISE,
  WAVE_NES_SHORT_NOISE,
  WAVE_SQUARE,
  WAVE_SQUARE25,
  WAVE_SQUARE125,
  WAVE_TRIANGLE,
  WAVE_SINE,
  WAVE_SAW,
  WAVE_NOISE,
  WAVE_ROUGH_SINE,
  WAVE_ROUGH_SAW,
  WAVE_ROUGH_NOISE,
  WAVE_MEMORY,
};

// VOICING_SWITCH {"POLY", "MONO", "PORTAMENTO"}
const int VOICING_PORTAMENTO = 2;
// SWEEP_SWITCH {"OFF", "Positive", "Negative"}
const int SWEEP_POSITIVE = 1;
const int SWEEP_NEGATIVE = 2;

// 角度を 0 <= a < 2π に戻す。1サンプルの進みは通常 2π 未満なので引き算1回で済ませる。
// [2π, 4π) では a - 2π は誤差なく計算できる（Sterbenz の補題）ため fmod と結果はビット一致する
inline float wrapAngle(float a) {
  if (a >= TWO_PI) {
    a -= TWO_PI;
    if (a >= TWO_PI) {
      a = std::fmod(a, TWO_PI);
    }
  } else if (a < 0.0f) {
    a = std::fmod(a, TWO_PI);
    if (a < 0.0f) {
      a += TWO_PI;
    }
  }
  return a;
}
}  // namespace

SimpleVoice::SimpleVoice(
  ChipOscillatorParameters* chipOscParams,
  SweepParameters* sweepParams,
  VibratoParameters* vibratoParams,
  VoicingParameters* voicingParams,
  OptionsParameters* optionsParams,
  MidiEchoParameters* midiEchoParams,
  WaveformMemoryParameters* waveformMemoryParams,
  WavePatternParameters* wavePatternParams)
  : _chipOscParamsPtr(chipOscParams),
    _sweepParamsPtr(sweepParams),
    _vibratoParamsPtr(vibratoParams),
    _voicingParamsPtr(voicingParams),
    _optionsParamsPtr(optionsParams),
    _midiEchoParamsPtr(midiEchoParams),
    _waveformMemoryParamsPtr(waveformMemoryParams),
    _wavePatternParams(wavePatternParams),
    ampEnv(chipOscParams->Attack->get(), chipOscParams->Decay->get(),
            chipOscParams->Sustain->get(), chipOscParams->Release->get(),
            midiEchoParams->EchoDuration->get() * midiEchoParams->EchoRepeat->get()),
    vibratoEnv(vibratoParams->VibratoAttackTime->get(), 0.1f, 1.0f, 0.1f, 0.0f),
    portaEnv(voicingParams->StepTime->get(), 0.0f, 1.0f, 0.0f, 0.0f),
    colorEnv(chipOscParams),
    eb((std::int32_t)getSampleRate(),
       (float)midiEchoParams->EchoDuration->get(),
       midiEchoParams->EchoRepeat->get(),
       ECHO_DURATION_MAX, ECHO_REPEAT_MAX) {
  clear();
}

void SimpleVoice::setCurrentPlaybackSampleRate(double newRate) {
  SynthesiserVoice::setCurrentPlaybackSampleRate(newRate);
  eb.setSampleRate((std::int32_t)newRate);
  waveForms.setSampleRate(newRate);
}

bool SimpleVoice::canPlaySound(SynthesiserSound* sound) {
  return dynamic_cast<const SimpleSound*>(sound) != nullptr;
}

void SimpleVoice::startNote(int midiNoteNumber, float velocity,
                            SynthesiserSound* sound,
                            int currentPitchWheelPosition) {
  if (!canStartNote()) {
    return;
  }
  SimpleSound* soundForPlay = dynamic_cast<SimpleSound*>(sound);
  if (soundForPlay == nullptr) {
    return;
  }
  // NOTE: エコーバッファはここではクリアしない（レガート時に前のノートのエコーを残すため）
  clear();

  eb.updateParam(_midiEchoParamsPtr->EchoDuration->get(),
                 _midiEchoParamsPtr->EchoRepeat->get());

  velocity = std::max(0.01f, velocity);
  level = velocity * 0.8f;

  pitchBend = ((float)currentPitchWheelPosition - 8192.0f) / 8192.0f;

  // 生成する波形のピッチを再現するサンプルデータ間の角度差⊿θ[rad]の値を決定する。
  float cyclesPerSecond = (float)MidiMessage::getMidiNoteInHertz(
      midiNoteNumber, _optionsParamsPtr->PitchStandard->get());
  float cyclesPerSample = (float)cyclesPerSecond / (float)getSampleRate();
  angleDelta = cyclesPerSample * TWO_PI;

  ampEnv.attackStart();
  vibratoEnv.attackStart();
  portaEnv.attackStart();
  colorEnv.clear();
  patternWaveClear();

  // 波形パターン初期設定（パターンの0ステップ目の波形から開始する）
  if (_wavePatternParams->PatternEnabled->get()) {
    currentWaveIndex = patternWaveIndex(0);
  } else {
    currentWaveIndex = _chipOscParamsPtr->OscWaveType->getIndex();
  }
}

/// キーリリースだとallowTailOff == true
/// キーリリース直後のボイススチールではallowTailOff == false
void SimpleVoice::stopNote(float /*velocity*/, bool allowTailOff) {
  if (allowTailOff) {
    portaAngleDelta = 0.0f;
    ampEnv.releaseStart();
    return;
  }
  // キーホールド中(ADSのいずれか)であればangleDeltaをリリース状態に移行
  if (ampEnv.isHolding()) {
    //ポルタメント処理，一つ前のピッチを記憶しておく
    portaAngleDelta = angleDelta;

    // NOTE: ボイススチールを受けて直ぐに音量を0にしてしまうと、急峻な変化となりノイズの発生を引き起こすため、それを予防する処理。
    ampEnv.releaseStart();
    return;
  }

  portaAngleDelta = 0.0f;
  ampEnv.releaseEnd();
  endVoice();
}

void SimpleVoice::pitchWheelMoved(int newPitchWheelValue) {
  pitchBend = ((float)newPitchWheelValue - 8192.0f) / 8192.0f;
}

void SimpleVoice::controllerMoved(int /*controllerNumber*/,
                                  int /*newControllerValue*/) {}

void SimpleVoice::renderNextBlock(AudioBuffer<float>& outputBuffer,
                                  int startSample, int numSamples) {
  SimpleSound* playingSound = static_cast<SimpleSound*>(getCurrentlyPlayingSound().get());
  if (playingSound == nullptr) {
    return;
  }

  // 現状のパラメータを取得しておく
  // NOTE: 適宜取得すると何度も取得関数が走るため重くなる
  const auto sampleRate = (float)getSampleRate();
  const auto isEchoEnabled = _midiEchoParamsPtr->IsEchoEnable->get();
  const auto echoRepeatCount = _midiEchoParamsPtr->EchoRepeat->get();
  const auto echoVolume = _midiEchoParamsPtr->VolumeOffset->get() / 100.0f;
  const auto isVibratoEnabled = _vibratoParamsPtr->VibratoEnable->get();
  const auto isInVibratoDelay =
    (_vibratoParamsPtr->VibratoAttackDeleySwitch->get() == false) &&
     (vibratoEnv.getState() == AmpEnvelope::AMPENV_STATE::ATTACK);
  const auto vibratoSpeed = _vibratoParamsPtr->VibratoSpeed->get();
  const auto vibratoAmount = _vibratoParamsPtr->VibratoAmount->get();
  const auto vibratoStep = (vibratoSpeed / sampleRate) * TWO_PI;
  const auto pitchBendRange = _optionsParamsPtr->PitchBendRange->get();
  const auto isPortaMode = (_voicingParamsPtr->VoicingSwitch->getIndex() == VOICING_PORTAMENTO);
  const auto sweepIndex = _sweepParamsPtr->SweepSwitch->getIndex();
  const auto isPositiveSweepEnabled = (sweepIndex == SWEEP_POSITIVE);
  const auto isNegativeSweepEnabled = (sweepIndex == SWEEP_NEGATIVE);
  const auto sweepTime = std::max(0.0001f, (float)_sweepParamsPtr->SweepTime->get());
  const auto sweepStep = 1.0f / sampleRate / sweepTime;
  const auto isPatternWaveEnabled = _wavePatternParams->PatternEnabled->get();
  const auto isPatternLoopEnabled = _wavePatternParams->LoopEnabled->get();
  patternStepNum = (float)_wavePatternParams->StepTime->get() * sampleRate;

  if (!isPatternWaveEnabled) {
    currentWaveIndex = _chipOscParamsPtr->OscWaveType->getIndex();
  }

  // ピッチベンドはブロック内で変化しない（Synthesiserがイベント位置でブロックを分割する）
  const auto pitchBendFactor = std::pow(2.0f, pitchBend / 12.0f * pitchBendRange);

  updateEnvParams(ampEnv, vibratoEnv, portaEnv);
  eb.updateParam(_midiEchoParamsPtr->EchoDuration->get(), _midiEchoParamsPtr->EchoRepeat->get());

  // pow(2, pitchSweep) は pitchSweep が変わった時だけ計算し直す（スイープOFF時は毎サンプルの pow が不要）
  float sweepFactorOf = pitchSweep;
  float sweepFactor = fastExp2(pitchSweep);

  while (--numSamples >= 0) {
    // エコー有効時はエコー時間の経過後、無効時はリリース終了でボイスを止める
    const bool isEnded = isEchoEnabled ? ampEnv.isEchoEnded() : ampEnv.isReleaseEnded();
    if (isEnded) {
      endVoice();
      break;
    }

    // Vibratoのモジュレーション影響度計算
    float modulationFactor = 0.0f;
    if (isVibratoEnabled && !isInVibratoDelay) {
      modulationFactor = waveForms.sine(vibratoAngle) * vibratoAmount * vibratoEnv.getValue();
    }

    // このサンプルで進める角度（ノイズのクロックにも使う）
    // pow(2, 0) == 1 なので、ビブラートが掛かっていない時は pow を省く
    const auto pitchModulationFactor =
        (modulationFactor != 0.0f) ? fastExp2(modulationFactor * (1.0f / 12.0f)) : 1.0f;
    if (pitchSweep != sweepFactorOf) {
      sweepFactorOf = pitchSweep;
      sweepFactor = fastExp2(pitchSweep);
    }
    const auto colorFactor = colorEnv.getManipulateAngle() + 1.0f;
    auto delta = angleDelta * pitchBendFactor * pitchModulationFactor * sweepFactor * colorFactor;
    // ポルタメントを反映
    if (isPortaMode && portaAngleDelta > 0.0f) {
      delta -= (angleDelta - portaAngleDelta) * (1.0f - portaEnv.getValue());
    }

    // 現在のサンプル値を計算する
    auto currentSample = angle2wave(currentAngle, delta, currentWaveIndex);
    currentSample *= ampEnv.getValue() * level;

    //エコー処理とエコーレンダリング
    // 書き込む前に読む: getSample(i) は (i+1)×エコー時間 前のサンプル × 音量^(i+1) になる
    if (isEchoEnabled) {
      float echoSum = 0.0f;
      for (auto i = 0; i < echoRepeatCount; ++i) {
        echoSum += eb.getSample(i);
      }
      eb.addSample(currentSample, echoVolume);
      eb.cycle();
      currentSample += echoSum;
    }

    // バッファ書き込み
    for (auto channelNum = outputBuffer.getNumChannels(); --channelNum >= 0;) {
      outputBuffer.addSample(channelNum, startSample, currentSample);
    }
    ++startSample;

    //NOTE: 以降はサイクル更新処理を行う
    currentAngle += delta;

    // ビブラート更新
    vibratoAngle += vibratoStep;

    // スイープ更新
    if (isPositiveSweepEnabled) {
      pitchSweep += sweepStep;
      pitchSweep = std::min(10.0f, pitchSweep);
    } else if (isNegativeSweepEnabled) {
      pitchSweep -= sweepStep;
      pitchSweep = std::max(-10.0f, pitchSweep);
    }

    // パターンエンベロープ
    if (isPatternWaveEnabled) {
      patternCounter++;

      // パターン更新処理
      if (patternCounter >= patternStepNum) {
        patternCounter = 0;

        patternIndex++;
        if (patternIndex >= WAVEPATTERN_LENGTH) {
          patternIndex = isPatternLoopEnabled ? 0 : WAVEPATTERN_LENGTH - 1;
        }
        currentWaveIndex = patternWaveIndex(patternIndex);
      }
    }

    // 周期切り捨て（負方向にも対応）
    currentAngle = wrapAngle(currentAngle);
    vibratoAngle = wrapAngle(vibratoAngle);

    // エンベロープパラメータを更新して時間分進める
    ampEnv.cycle(sampleRate);
    vibratoEnv.cycle(sampleRate);
    portaEnv.cycle(sampleRate);
    colorEnv.cycle(sampleRate);
  }
}

void SimpleVoice::clear() {
  currentAngle = 0.0f;
  vibratoAngle = 0.0f;
  angleDelta = 0.0f;
  // portaAngleDelta = 0.0f; // portaはリセットしない
  level = 0.0f;
  pitchBend = 0.0f;
  pitchSweep = 0.0f;
  patternWaveClear();
  waveForms.init();
}

// ボイスを完全に停止する（エコーの残りも破棄する）
void SimpleVoice::endVoice() {
  clearCurrentNote();
  clear();
  eb.clear();
}

void SimpleVoice::patternWaveClear() {
  patternCounter = 0;
  patternIndex = 0;
  patternStepNum = 0.0f;
}

int SimpleVoice::patternWaveIndex(int step) const {
  step = jlimit(0, WAVEPATTERN_LENGTH - 1, step);
  const auto value = jlimit(0, WAVEPATTERN_TYPES - 1,
                            _wavePatternParams->WavePatternArray[step]->get());
  return _wavePatternParams->WaveTypes[(WAVEPATTERN_TYPES - 1) - value]->getIndex();
}

float SimpleVoice::angle2wave(float angle, float delta, int waveIndex) {
  switch (waveIndex) {
    case WAVE_NES_SQUARE:      return waveForms.nesSquare(angle);
    case WAVE_NES_SQUARE25:    return waveForms.nesSquare25(angle);
    case WAVE_NES_SQUARE125:   return waveForms.nesSquare125(angle);
    case WAVE_NES_TRIANGLE:    return waveForms.nesTriangle(angle);
    case WAVE_NES_LONG_NOISE:  return waveForms.longNoise(delta);
    case WAVE_NES_SHORT_NOISE: return waveForms.shortNoise(delta);
    case WAVE_SQUARE:          return waveForms.square(angle);
    case WAVE_SQUARE25:        return waveForms.square25(angle);
    case WAVE_SQUARE125:       return waveForms.square125(angle);
    case WAVE_TRIANGLE:        return waveForms.triangle(angle);
    case WAVE_SINE:            return waveForms.sine(angle);
    case WAVE_SAW:             return waveForms.saw(angle);
    case WAVE_NOISE:           return waveForms.noise(delta);
    case WAVE_ROUGH_SINE:      return waveForms.roughSine(angle);
    case WAVE_ROUGH_SAW:       return waveForms.roughSaw(angle);
    case WAVE_ROUGH_NOISE:     return waveForms.lobitNoise(delta);
    case WAVE_MEMORY:          return waveForms.waveformMemory(angle, _waveformMemoryParamsPtr);
    default:                   return 0.0f;
  }
}

bool SimpleVoice::canStartNote() {
  return ampEnv.isReleasing() || ampEnv.isReleaseEnded() || ampEnv.isEchoEnded();
}

void SimpleVoice::updateEnvParams(AmpEnvelope& ampEnv, AmpEnvelope& vibratoEnv, AmpEnvelope& portaEnv) {
  ampEnv.setParameters(_chipOscParamsPtr->Attack->get(),
                      _chipOscParamsPtr->Decay->get(),
                      _chipOscParamsPtr->Sustain->get(),
                      _chipOscParamsPtr->Release->get(),
                      _midiEchoParamsPtr->EchoDuration->get() *
                          _midiEchoParamsPtr->EchoRepeat->get());
  vibratoEnv.setParameters(_vibratoParamsPtr->VibratoAttackTime->get(), 0.1f, 1.0f, 0.1f, 0.0f);
  portaEnv.setParameters(_voicingParamsPtr->StepTime->get(), 0.0f, 1.0f, 0.0f, 0.0f);
}
