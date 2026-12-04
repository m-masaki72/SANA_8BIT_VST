#include "ColorEnvelope.h"

#include "SynthParameters.h"

namespace {
// OSC_COLOR_TYPES の並びと一致させること
enum ColorIndex {
  COLOR_NONE = 0,
  COLOR_ARP_OCTAVE,
  COLOR_ARP_4TH,
  COLOR_ARP_5TH,
  COLOR_ARP_MAJOR,
  COLOR_ARP_MAJOR7TH,
  COLOR_ORC_HIT,
  COLOR_ORC_HIT2,
  COLOR_ORC_HIT3,
};
}  // namespace

ColorEnvelope::ColorEnvelope(ChipOscillatorParameters* chipOscParam) {
  _chipOscParam = chipOscParam;
}

float ColorEnvelope::getManipulateAngle() {
  switch (_chipOscParam->ColorType->getIndex()) {
    case COLOR_ARP_OCTAVE:
      return (_index % 2 == 0) ? 1.0f : 0.0f;
    case COLOR_ARP_4TH:
      return (_index % 2 == 0) ? degreeFactor(5) : 0.0f;
    case COLOR_ARP_5TH:
      return (_index % 2 == 0) ? degreeFactor(7) : 0.0f;
    case COLOR_ARP_MAJOR:
      if (_index % 3 == 0) return degreeFactor(4);
      if (_index % 3 == 1) return degreeFactor(7);
      return 0.0f;
    case COLOR_ARP_MAJOR7TH:
      if (_index % 4 == 0) return degreeFactor(4);
      if (_index % 4 == 1) return degreeFactor(7);
      if (_index % 4 == 2) return degreeFactor(11);
      return 0.0f;
    case COLOR_ORC_HIT:
      return (_index == 0) ? degreeFactor(12) : 0.0f;
    case COLOR_ORC_HIT2:
      if (_index == 0) return degreeFactor(24);
      if (_index == 1) return degreeFactor(12);
      return 0.0f;
    case COLOR_ORC_HIT3:
      if (_index == 0) return degreeFactor(-2);
      if (_index == 1) return degreeFactor(-1);
      return 0.0f;
    case COLOR_NONE:
    default:
      return 0.0f;
  }
}

void ColorEnvelope::clear() {
  _timer = 0;
  _index = 0;
  _isLoop = true;
}

void ColorEnvelope::cycle(float sampleRate) {
  _envDuration = _chipOscParam->ColorDuration->get();
  // ORC_HIT系はループさせない
  _isLoop = _chipOscParam->ColorType->getIndex() < COLOR_ORC_HIT;
  _timer += 1 / sampleRate;
  if (_timer >= _envDuration) {
    _index = (_index + 1);
    _timer = 0.0f;

    // indexをループさせるかどうか
    if (_isLoop) {
      _index = _index % 12;
    } else {
      _index = std::min(_index, 12);
    }
  }
}

float ColorEnvelope::degreeFactor(int degree) {
  return (std::pow(2.0f, (float)degree / 12.f) - 1.0f);
}
