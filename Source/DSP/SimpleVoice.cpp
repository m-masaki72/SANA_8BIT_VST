#include "SimpleVoice.h"
#include "DspUtils.h"

namespace {
const float TWO_PI = MathConstants<float>::twoPi;

// リリース点へ飛んだ時の段差をつなぐ時間・止める前のフェードアウトの時間
constexpr double SMOOTH_SECONDS = 0.005;
// Cutoff 行の値の変化をつなぐ時間
constexpr float CUTOFF_SMOOTH_SECONDS = 0.005f;
// CC#7 / CC#11 の変化をつなぐ時間（値が飛んでもプチッと鳴らない）
constexpr float CHANNEL_GAIN_SMOOTH_SECONDS = 0.01f;
// Arpeggio 行の「固定」モードの基準（値 0 が C4）
constexpr int FIXED_ARPEGGIO_BASE_NOTE = 60;
// ビブラートの sin・2^x を計算する間隔（サンプル。96 kHz で約 6 kHz ごと。間は直線で結ぶ）
constexpr int VIBRATO_INTERVAL = 16;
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

SimpleVoice::SimpleVoice(const VoiceEngine* engine, std::array<VibratoParameters*, ENGINE_LAYERS> vibratoParams,
                         VoicingParameters* voicingParams, OptionsParameters* optionsParams,
                         const ChannelVolume* channelVolume)
    : _engine(engine),
      _voicingParamsPtr(voicingParams),
      _optionsParamsPtr(optionsParams),
      _channelVolume(channelVolume),
      portaEnv(voicingParams->StepTime->get(), 0.0f, 1.0f, 0.0f) {
  for (size_t i = 0; i < layers.size(); ++i) {
    layers[i].engine = &engine->layers[i];
    layers[i].vibratoParams = vibratoParams[i];
  }
  clear();
}

void SimpleVoice::setCurrentPlaybackSampleRate(double newRate) {
  SynthesiserVoice::setCurrentPlaybackSampleRate(newRate);
  for (auto& l : layers) {
    l.waveForms.setSampleRate(newRate);
    l.cutoffSmoother.prepare((float)newRate, CUTOFF_SMOOTH_SECONDS);
  }
  smoothSamples = std::max(1, (int)std::lround(newRate * SMOOTH_SECONDS));
  channelGain.prepare((float)newRate, CHANNEL_GAIN_SMOOTH_SECONDS);
}

bool SimpleVoice::canPlaySound(SynthesiserSound* sound) {
  return dynamic_cast<const SimpleSound*>(sound) != nullptr;
}

void SimpleVoice::startNote(int midiNoteNumber, float velocity,
                            SynthesiserSound* sound,
                            int currentPitchWheelPosition) {
  // 押している間は受け付けない（念のため。ボイススチールでは Synthesiser が先に stopNote を呼ぶので、ここには来ない）
  if (isHeld) {
    return;
  }
  SimpleSound* soundForPlay = dynamic_cast<SimpleSound*>(sound);
  if (soundForPlay == nullptr) {
    return;
  }
  // ボイススチール: 前の音の最後の値から短く 0 へ戻す段差を足し、切り替わりでプチッと鳴らさない
  declickL = lastOutL;
  declickR = lastOutR;
  declickRemaining = (exactlyEqual(declickL, 0.0f) && exactlyEqual(declickR, 0.0f)) ? 0 : smoothSamples;
  clear();

  noteVelocity = std::max(0.01f, velocity);

  // CC#7 / CC#11 は鳴り始めの値から（なめらかにするのは鳴っている間の変化だけ）
  midiChannel = 1;
  for (int ch = 1; ch <= ChannelVolume::CHANNELS; ++ch) {
    if (isPlayingChannel(ch)) {
      midiChannel = ch;
      break;
    }
  }
  channelGain.reset(_channelVolume != nullptr ? _channelVolume->gain(midiChannel) : 1.0f);

  pitchBend = ((float)currentPitchWheelPosition - 8192.0f) / 8192.0f;
  noteNumber = midiNoteNumber;

  // 生成する波形のピッチを再現するサンプルデータ間の角度差⊿θ[rad]の値を決定する。
  float cyclesPerSecond = (float)MidiMessage::getMidiNoteInHertz(
      midiNoteNumber, _optionsParamsPtr->PitchStandard->get());
  float cyclesPerSample = (float)cyclesPerSecond / (float)getSampleRate();
  angleDelta = cyclesPerSample * TWO_PI;

  portaEnv.attackStart();
  // 無効なレイヤーは処理しない（すべて無効なら次のブロックの頭で止める）
  for (auto& l : layers) {
    if (l.engine->enabled) {
      l.start(midiNoteNumber);
    }
  }
  isHeld = true;
}

void SimpleVoice::Layer::start(int note) {
  active = true;
  for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
    cursors[(size_t)i].start(row((RowKind)i));
  }
  const float keytrack = engine->cutoffKeytrack;
  keytrackFactor = exactlyEqual(keytrack, 0.0f)
                       ? 1.0f
                       : std::exp2((float)(note - FIXED_ARPEGGIO_BASE_NOTE) * keytrack / 12.0f);
  filter.reset();
  filterHz = -1.0f;
  filterResonance = -1.0f;
  cutoffSmoother.reset(cutoffHz());
  vibratoEnv.attackStart();
}

float SimpleVoice::Layer::cutoffHz() const {
  float cutoff = rowValue(RowKind::Cutoff);
  const float depth = engine->cutoffDepth;
  if (!exactlyEqual(depth, 1.0f)) {
    cutoff = 100.0f + (cutoff - 100.0f) * depth;
  }
  return StateVariableFilter::cutoffToHz(cutoff) * keytrackFactor;
}

/// キーリリースだとallowTailOff == true
/// キーリリース直後のボイススチールではallowTailOff == false
int SimpleVoice::stepPosition(int layer, int row) const {
  if (layer < 0 || layer >= ENGINE_LAYERS || row < 0 || row >= StepTable::ROW_COUNT) {
    return -1;
  }
  const auto& l = layers[(size_t)layer];
  if (!l.active || l.engine == nullptr || l.row((RowKind)row).isEmpty()) {
    return -1;
  }
  return l.cursors[(size_t)row].index();
}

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

// ノートオフ: 各レイヤーの各行をリリース点から先へ進める
void SimpleVoice::release() {
  isHeld = false;
  for (auto& l : layers) {
    if (l.active) {
      l.release(smoothSamples, releaseSamplesOf(l));
    }
  }
}

int SimpleVoice::releaseSamplesOf(const Layer& l) const {
  const double seconds = (double)l.engine->releaseSeconds;
  return std::max(smoothSamples, (int)std::lround(seconds * getSampleRate()));
}

void SimpleVoice::Layer::release(int smooth, int fade) {
  const float before = volumeGain(smooth);
  for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
    cursors[(size_t)i].release(row((RowKind)i));
  }
  // リリース点へ飛んで音量が変わっても、段差にせず短くつなぐ
  jumpOffset = before - rowValue(RowKind::Volume) / VOLUME_STEPS;
  jumpRemaining = exactlyEqual(jumpOffset, 0.0f) ? 0 : smooth;

  // ノートオフ後に終わらない音量の行（空、またはリリース後もループする）は、ここで止める
  const auto& volume = row(RowKind::Volume);
  if (volume.isEmpty() || volume.isLoopActive(true)) {
    startFadeOut(fade);
  }
}

void SimpleVoice::Layer::startFadeOut(int samples) {
  if (fadeRemaining < 0) {
    fadeLength = std::max(1, samples);
    fadeRemaining = fadeLength;
  }
}

float SimpleVoice::Layer::volumeGain(int smooth) const {
  float gain = rowValue(RowKind::Volume) / VOLUME_STEPS;
  if (jumpRemaining > 0) {
    gain += jumpOffset * (float)jumpRemaining / (float)smooth;
  }
  if (fadeRemaining >= 0) {
    // 短いフェード（段差をつなぐ長さ）はまっすぐ、余韻は 2 乗のカーブで自然に消す
    const float t = (float)fadeRemaining / (float)fadeLength;
    gain *= fadeLength > smooth ? t * t : t;
  }
  return std::max(0.0f, gain);
}

void SimpleVoice::pitchWheelMoved(int newPitchWheelValue) {
  pitchBend = ((float)newPitchWheelValue - 8192.0f) / 8192.0f;
}

void SimpleVoice::controllerMoved(int /*controllerNumber*/,
                                  int /*newControllerValue*/) {}

bool SimpleVoice::anyLayerActive() const {
  for (const auto& l : layers) {
    if (l.active) {
      return true;
    }
  }
  return false;
}

void SimpleVoice::renderNextBlock(AudioBuffer<float>& outputBuffer,
                                  int startSample, int numSamples) {
  if (getCurrentlyPlayingSound() == nullptr) {
    return;
  }
  if (!anyLayerActive()) {
    lastOutL = lastOutR = 0.0f;
    endVoice();
    return;
  }

  // 現状のパラメータを取得しておく
  // NOTE: 適宜取得すると何度も取得関数が走るため重くなる
  const auto sampleRate = (float)getSampleRate();
  const auto pitchBendRange = _optionsParamsPtr->PitchBendRange->get();
  const auto isPortaMode = (_voicingParamsPtr->VoicingSwitch->getIndex() == VOICING_PORTAMENTO);

  // ピッチベンドはブロック内で変化しない（Synthesiserがイベント位置でブロックを分割する）
  const auto pitchBendFactor = std::pow(2.0f, pitchBend / 12.0f * (float)pitchBendRange);

  updateEnvParams();

  // 表が差し替わって行が短くなっていたら位置を直し、1 サンプルで進むステップ数を求める
  for (auto& l : layers) {
    if (!l.active) {
      continue;
    }
    for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
      const auto& r = l.row((RowKind)i);
      l.cursors[(size_t)i].fit(r);
      l.stepsPerSample[(size_t)i] = 1.0 / (r.length.seconds(_engine->bpm) * (double)sampleRate) * _engine->stepSpeed;
    }
    l.releaseSamples = releaseSamplesOf(l);
    l.useFilter = !l.row(RowKind::Cutoff).isEmpty();
    l.filter.setType(l.engine->filterType);
    l.fixedArpeggio = l.row(RowKind::Arpeggio).mode == (int)StepTable::ArpeggioMode::Fixed;

    // ベロシティ感度: 1 で v2 と同じ（ベロシティ × 0.8）、0 で常に 0.8
    const float sense = l.engine->velocitySense;
    l.velocityLevel = (exactlyEqual(sense, 1.0f) ? noteVelocity : 1.0f - sense + sense * noteVelocity) * 0.8f;

    // ビブラート（「遅れ」がオンならアタックの間は揺らさない）
    const auto* vib = l.vibratoParams;
    const bool inDelay = !vib->VibratoAttackDeleySwitch->get() &&
                         l.vibratoEnv.getState() == AmpEnvelope::AMPENV_STATE::ATTACK;
    l.vibratoOn = vib->VibratoEnable->get() && !inDelay;
    l.vibratoAmount = vib->VibratoAmount->get();
    l.vibratoStep = (vib->VibratoSpeed->get() / sampleRate) * TWO_PI;
  }
  const bool stereo = outputBuffer.getNumChannels() >= 2;
  // CC#7 / CC#11（Synthesiser が CC の位置でブロックを分けるので、ブロックの頭で読めばよい）
  const float channelTarget = _channelVolume != nullptr ? _channelVolume->gain(midiChannel) : 1.0f;
  const bool useChannelGain = !exactlyEqual(channelTarget, 1.0f) || !exactlyEqual(channelGain.current(), 1.0f);

  while (--numSamples >= 0) {
    const float portaAmount = (isPortaMode && portaAngleDelta > 0.0f) ? 1.0f - portaEnv.getValue() : 0.0f;

    float outL = 0.0f;
    float outR = 0.0f;
    for (size_t li = 0; li < layers.size(); ++li) {
      auto& l = layers[li];
      if (!l.active) {
        continue;
      }
      // リリース後に音量の行が終わったら止める（音が残っていれば短くフェードアウトしてから）
      if (!isHeld && l.fadeRemaining < 0 && l.cursor(RowKind::Volume).isFinished(l.row(RowKind::Volume))) {
        if (l.rowValue(RowKind::Volume) <= 0.0f && l.jumpRemaining == 0) {
          l.active = false;
          continue;
        }
        l.startFadeOut(l.releaseSamples);
      }
      if (l.fadeRemaining == 0) {
        l.active = false;
        continue;
      }

      // Arpeggio（半音）と Pitch（セント）。深さは行の値にだけかける（固定モードの基準はそのまま）
      float semitones = l.rowValue(RowKind::Arpeggio) * l.engine->arpeggioDepth;
      if (l.fixedArpeggio) {
        semitones += (float)(FIXED_ARPEGGIO_BASE_NOTE - noteNumber);
      }
      const float cents = semitones * 100.0f + l.rowValue(RowKind::Pitch) * l.engine->pitchDepth;
      if (!exactlyEqual(cents, l.tableCents)) {
        l.tableCents = cents;
        l.tableFactor = fastExp2(cents * (1.0f / 1200.0f));
      }

      // ビブラート。sin と 2^x は VIBRATO_INTERVAL サンプルごとに先の値を計算し、その間は直線で結ぶ
      if (l.vibratoOn) {
        if (--l.vibratoCountdown <= 0) {
          l.vibratoCountdown = VIBRATO_INTERVAL;
          const float ahead = l.vibratoAngle + l.vibratoStep * (float)VIBRATO_INTERVAL;
          const float modulation = l.waveForms.sine(ahead) * l.vibratoAmount * l.vibratoEnv.getValue();
          const float target = (modulation != 0.0f) ? fastExp2(modulation * (1.0f / 12.0f)) : 1.0f;
          l.vibratoSlope = (target - l.vibratoFactor) * (1.0f / (float)VIBRATO_INTERVAL);
        }
        l.vibratoFactor += l.vibratoSlope;
      } else {
        l.vibratoFactor = 1.0f;
        l.vibratoSlope = 0.0f;
        l.vibratoCountdown = 0;
      }
      const float vibratoFactor = l.vibratoFactor;

      // このサンプルで進める角度（ノイズのクロックにも使う）
      const float detune = l.engine->detuneFactor;
      auto delta = angleDelta * pitchBendFactor * vibratoFactor * l.tableFactor * detune;
      // ポルタメントを反映
      if (portaAmount > 0.0f) {
        delta -= (angleDelta - portaAngleDelta) * portaAmount * detune;
      }

      // 現在のサンプル値を計算する（Wave 行でパレットの枠を選ぶ）
      const int slot = jlimit(0, Wave::PALETTE_SIZE - 1, (int)l.rowValue(RowKind::Wave));
      auto currentSample = l.waveForms.render(l.engine->palette.slots[(size_t)slot], l.currentAngle, delta);
      if (l.engine->dcBlock) {
        currentSample = l.waveForms.dcBlock(currentSample);
      }

      if (l.useFilter) {
        const float hz = l.cutoffSmoother.next(l.cutoffHz());
        const float resonance = l.engine->resonance;
        if (!exactlyEqual(hz, l.filterHz) || !exactlyEqual(resonance, l.filterResonance)) {
          l.filterHz = hz;
          l.filterResonance = resonance;
          l.filter.setCoefficients(hz, resonance, sampleRate);
        }
        currentSample = l.filter.process(currentSample);
      }

      currentSample *= l.volumeGain(smoothSamples) * l.velocityLevel;
      currentSample *= l.engine->level;
      outL += currentSample * l.engine->gainL;
      outR += currentSample * l.engine->gainR;

      //NOTE: 以降はサイクル更新処理を行う
      l.currentAngle = wrapAngle(l.currentAngle + delta);
      for (int i = 0; i < StepTable::ROW_COUNT; ++i) {
        l.cursors[(size_t)i].advance(l.row((RowKind)i), l.stepsPerSample[(size_t)i]);
      }
      if (l.jumpRemaining > 0) {
        --l.jumpRemaining;
      }
      if (l.fadeRemaining > 0) {
        --l.fadeRemaining;
      }
      l.vibratoAngle = wrapAngle(l.vibratoAngle + l.vibratoStep);
      l.vibratoEnv.cycle(sampleRate);
    }

    if (!anyLayerActive()) {
      lastOutL = lastOutR = 0.0f;  // 鳴り切った（フェードで 0 になっている）
      endVoice();
      break;
    }

    if (useChannelGain) {
      const float g = channelGain.next(channelTarget);
      outL *= g;
      outR *= g;
    }
    if (declickRemaining > 0) {
      const float k = (float)declickRemaining / (float)smoothSamples;
      outL += declickL * k;
      outR += declickR * k;
      --declickRemaining;
    }
    lastOutL = outL;
    lastOutR = outR;

    // バッファ書き込み（1ch なら L と R の平均）
    if (stereo) {
      outputBuffer.addSample(0, startSample, outL);
      outputBuffer.addSample(1, startSample, outR);
    } else {
      outputBuffer.addSample(0, startSample, 0.5f * (outL + outR));
    }
    ++startSample;

    portaEnv.cycle(sampleRate);
  }
}

void SimpleVoice::Layer::clear() {
  active = false;
  currentAngle = 0.0f;
  jumpOffset = 0.0f;
  jumpRemaining = 0;
  fadeRemaining = -1;
  fadeLength = 1;
  tableCents = 0.0f;
  tableFactor = 1.0f;
  vibratoAngle = 0.0f;
  vibratoFactor = 1.0f;
  vibratoSlope = 0.0f;
  vibratoCountdown = 0;
  keytrackFactor = 1.0f;
  waveForms.init();
}

void SimpleVoice::clear() {
  angleDelta = 0.0f;
  // portaAngleDelta = 0.0f; // portaはリセットしない
  noteVelocity = 0.0f;
  pitchBend = 0.0f;
  isHeld = false;
  for (auto& l : layers) {
    l.clear();
  }
}

// ボイスを完全に停止する
void SimpleVoice::endVoice() {
  clearCurrentNote();
  clear();
}


void SimpleVoice::updateEnvParams() {
  for (auto& l : layers) {
    l.vibratoEnv.setParameters(l.vibratoParams->VibratoAttackTime->get(), 0.1f, 1.0f, 0.1f);
  }
  portaEnv.setParameters(_voicingParamsPtr->StepTime->get(), 0.0f, 1.0f, 0.0f);
}
