#include "SimpleVoice.h"
#include "DspUtils.h"

namespace {
const float TWO_PI = MathConstants<float>::twoPi;

// リリース点へ飛んだ時の段差をつなぐ時間・止める前のフェードアウトの時間
constexpr double SMOOTH_SECONDS = 0.005;
// Cutoff 行の値の変化をつなぐ時間
constexpr float CUTOFF_SMOOTH_SECONDS = 0.005f;
// Arpeggio 行の「固定」モードの基準（値 0 が C4）
constexpr int FIXED_ARPEGGIO_BASE_NOTE = 60;
constexpr float VOLUME_STEPS = 15.0f;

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

SimpleVoice::SimpleVoice(const VoiceEngine* engine, VibratoParameters* vibratoParams,
                         VoicingParameters* voicingParams, OptionsParameters* optionsParams,
                         WaveformMemoryParameters* waveformMemoryParams)
    : _engine(engine),
      _vibratoParamsPtr(vibratoParams),
      _voicingParamsPtr(voicingParams),
      _optionsParamsPtr(optionsParams),
      _waveformMemoryParamsPtr(waveformMemoryParams),
      vibratoEnv(vibratoParams->VibratoAttackTime->get(), 0.1f, 1.0f, 0.1f),
      portaEnv(voicingParams->StepTime->get(), 0.0f, 1.0f, 0.0f) {
  clear();
}

void SimpleVoice::setCurrentPlaybackSampleRate(double newRate) {
  SynthesiserVoice::setCurrentPlaybackSampleRate(newRate);
  waveForms.setSampleRate(newRate);
  cutoffSmoother.prepare((float)newRate, CUTOFF_SMOOTH_SECONDS);
  smoothSamples = std::max(1, (int)std::lround(newRate * SMOOTH_SECONDS));
}

bool SimpleVoice::canPlaySound(SynthesiserSound* sound) {
  return dynamic_cast<const SimpleSound*>(sound) != nullptr;
}

void SimpleVoice::startNote(int midiNoteNumber, float velocity,
                            SynthesiserSound* sound,
                            int currentPitchWheelPosition) {
  // 押している間は受け付けない（ボイススチールでは先に stopNote でリリースされる）
  if (isHeld) {
    return;
  }
  SimpleSound* soundForPlay = dynamic_cast<SimpleSound*>(sound);
  if (soundForPlay == nullptr) {
    return;
  }
  clear();

  velocity = std::max(0.01f, velocity);
  level = velocity * 0.8f;

  pitchBend = ((float)currentPitchWheelPosition - 8192.0f) / 8192.0f;
  noteNumber = midiNoteNumber;

  // 生成する波形のピッチを再現するサンプルデータ間の角度差⊿θ[rad]の値を決定する。
  float cyclesPerSecond = (float)MidiMessage::getMidiNoteInHertz(
      midiNoteNumber, _optionsParamsPtr->PitchStandard->get());
  float cyclesPerSample = (float)cyclesPerSecond / (float)getSampleRate();
  angleDelta = cyclesPerSample * TWO_PI;

  vibratoEnv.attackStart();
  portaEnv.attackStart();
  for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
    cursors[(size_t)i].start(row((RowKind)i));
  }

  filter.reset();
  filterHz = -1.0f;
  cutoffSmoother.reset(StateVariableFilter::cutoffToHz(rowValue(RowKind::Cutoff)));
  isHeld = true;
}

/// キーリリースだとallowTailOff == true
/// キーリリース直後のボイススチールではallowTailOff == false
void SimpleVoice::stopNote(float /*velocity*/, bool allowTailOff) {
  if (allowTailOff) {
    portaAngleDelta = 0.0f;
    release();
    return;
  }
  // 押している間のボイススチールは、急に音量を 0 にするとノイズになるのでリリースへ移る
  if (isHeld) {
    //ポルタメント処理，一つ前のピッチを記憶しておく
    portaAngleDelta = angleDelta;
    release();
    return;
  }

  portaAngleDelta = 0.0f;
  endVoice();
}

// ノートオフ: 各行をリリース点から先へ進める
void SimpleVoice::release() {
  const float before = volumeGain();
  isHeld = false;
  for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
    cursors[(size_t)i].release(row((RowKind)i));
  }
  // リリース点へ飛んで音量が変わっても、段差にせず短くつなぐ
  jumpOffset = before - rowValue(RowKind::Volume) / VOLUME_STEPS;
  jumpRemaining = exactlyEqual(jumpOffset, 0.0f) ? 0 : smoothSamples;

  // ノートオフ後に終わらない音量の行（空、またはリリース後もループする）は、ここで止める
  const auto& volume = row(RowKind::Volume);
  if (volume.isEmpty() || volume.isLoopActive(true)) {
    startFadeOut();
  }
}

void SimpleVoice::startFadeOut() {
  if (fadeRemaining < 0) {
    fadeRemaining = smoothSamples;
  }
}

float SimpleVoice::rowValue(RowKind kind) const {
  return cursor(kind).value(row(kind), kind);
}

float SimpleVoice::volumeGain() const {
  float gain = rowValue(RowKind::Volume) / VOLUME_STEPS;
  if (jumpRemaining > 0) {
    gain += jumpOffset * (float)jumpRemaining / (float)smoothSamples;
  }
  if (fadeRemaining >= 0) {
    gain *= (float)fadeRemaining / (float)smoothSamples;
  }
  return std::max(0.0f, gain);
}

void SimpleVoice::pitchWheelMoved(int newPitchWheelValue) {
  pitchBend = ((float)newPitchWheelValue - 8192.0f) / 8192.0f;
}

void SimpleVoice::controllerMoved(int /*controllerNumber*/,
                                  int /*newControllerValue*/) {}

void SimpleVoice::renderNextBlock(AudioBuffer<float>& outputBuffer,
                                  int startSample, int numSamples) {
  if (getCurrentlyPlayingSound() == nullptr) {
    return;
  }

  // 現状のパラメータを取得しておく
  // NOTE: 適宜取得すると何度も取得関数が走るため重くなる
  const auto sampleRate = (float)getSampleRate();
  const auto isVibratoEnabled = _vibratoParamsPtr->VibratoEnable->get();
  const auto isInVibratoDelay =
    (_vibratoParamsPtr->VibratoAttackDeleySwitch->get() == false) &&
     (vibratoEnv.getState() == AmpEnvelope::AMPENV_STATE::ATTACK);
  const auto vibratoSpeed = _vibratoParamsPtr->VibratoSpeed->get();
  const auto vibratoAmount = _vibratoParamsPtr->VibratoAmount->get();
  const auto vibratoStep = (vibratoSpeed / sampleRate) * TWO_PI;
  const auto pitchBendRange = _optionsParamsPtr->PitchBendRange->get();
  const auto isPortaMode = (_voicingParamsPtr->VoicingSwitch->getIndex() == VOICING_PORTAMENTO);

  // ピッチベンドはブロック内で変化しない（Synthesiserがイベント位置でブロックを分割する）
  const auto pitchBendFactor = std::pow(2.0f, pitchBend / 12.0f * (float)pitchBendRange);

  updateEnvParams();

  // 表が差し替わって行が短くなっていたら位置を直し、1 サンプルで進むステップ数を求める
  std::array<double, StepTable::ROW_COUNT> stepsPerSample{};
  for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
    const auto& r = row((RowKind)i);
    cursors[(size_t)i].fit(r);
    stepsPerSample[(size_t)i] = 1.0 / (r.length.seconds(_engine->bpm) * (double)sampleRate);
  }
  const auto& palette = _engine->palette.waves;
  const bool useFilter = !row(RowKind::Cutoff).isEmpty();
  const bool fixedArpeggio = row(RowKind::Arpeggio).mode == (int)StepTable::ArpeggioMode::Fixed;

  // 2^(セント / 1200) はセントが変わった時だけ計算し直す
  float tableCents = 0.0f;
  float tableFactor = 1.0f;

  while (--numSamples >= 0) {
    // リリース後に音量の行が終わったら止める（音が残っていれば短くフェードアウトしてから）
    if (!isHeld && fadeRemaining < 0 && cursor(RowKind::Volume).isFinished(row(RowKind::Volume))) {
      if (rowValue(RowKind::Volume) <= 0.0f && jumpRemaining == 0) {
        endVoice();
        break;
      }
      startFadeOut();
    }
    if (fadeRemaining == 0) {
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

    // Arpeggio（半音）と Pitch（セント）
    float semitones = rowValue(RowKind::Arpeggio);
    if (fixedArpeggio) {
      semitones += (float)(FIXED_ARPEGGIO_BASE_NOTE - noteNumber);
    }
    const float cents = semitones * 100.0f + rowValue(RowKind::Pitch);
    if (!exactlyEqual(cents, tableCents)) {
      tableCents = cents;
      tableFactor = fastExp2(cents * (1.0f / 1200.0f));
    }

    auto delta = angleDelta * pitchBendFactor * pitchModulationFactor * tableFactor;
    // ポルタメントを反映
    if (isPortaMode && portaAngleDelta > 0.0f) {
      delta -= (angleDelta - portaAngleDelta) * (1.0f - portaEnv.getValue());
    }

    // 現在のサンプル値を計算する（Wave 行でパレットの枠を選ぶ）
    const int slot = jlimit(0, StepTable::PALETTE_SIZE - 1, (int)rowValue(RowKind::Wave));
    auto currentSample = angle2wave(currentAngle, delta, palette[(size_t)slot]);

    if (useFilter) {
      const float hz = cutoffSmoother.next(StateVariableFilter::cutoffToHz(rowValue(RowKind::Cutoff)));
      if (!exactlyEqual(hz, filterHz)) {
        filterHz = hz;
        filter.setCoefficients(hz, 0.0f, sampleRate);
      }
      currentSample = filter.process(currentSample);
    }

    currentSample *= volumeGain() * level;

    // バッファ書き込み
    for (auto channelNum = outputBuffer.getNumChannels(); --channelNum >= 0;) {
      outputBuffer.addSample(channelNum, startSample, currentSample);
    }
    ++startSample;

    //NOTE: 以降はサイクル更新処理を行う
    currentAngle = wrapAngle(currentAngle + delta);
    vibratoAngle = wrapAngle(vibratoAngle + vibratoStep);

    for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
      cursors[(size_t)i].advance(row((RowKind)i), stepsPerSample[(size_t)i]);
    }
    if (jumpRemaining > 0) {
      --jumpRemaining;
    }
    if (fadeRemaining > 0) {
      --fadeRemaining;
    }

    vibratoEnv.cycle(sampleRate);
    portaEnv.cycle(sampleRate);
  }
}

void SimpleVoice::clear() {
  currentAngle = 0.0f;
  vibratoAngle = 0.0f;
  angleDelta = 0.0f;
  // portaAngleDelta = 0.0f; // portaはリセットしない
  level = 0.0f;
  pitchBend = 0.0f;
  isHeld = false;
  jumpOffset = 0.0f;
  jumpRemaining = 0;
  fadeRemaining = -1;
  waveForms.init();
}

// ボイスを完全に停止する
void SimpleVoice::endVoice() {
  clearCurrentNote();
  clear();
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

void SimpleVoice::updateEnvParams() {
  vibratoEnv.setParameters(_vibratoParamsPtr->VibratoAttackTime->get(), 0.1f, 1.0f, 0.1f);
  portaEnv.setParameters(_voicingParamsPtr->StepTime->get(), 0.0f, 1.0f, 0.0f);
}
