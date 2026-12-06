#include "RowPresets.h"

namespace RowPresets {

using StepEdit::Shape;
using StepTable::RowKind;

std::vector<Preset> presetsFor(RowKind kind) {
  switch (kind) {
    case RowKind::Volume:
      return {{"Lead", "Rises fast and holds while the key is down", Shape::Adsr, 16, 1.0f},
              {"Pluck", "Starts loud and fades out", Shape::Decay, 8, 1.0f},
              {"Pad", "Fades in slowly", Shape::Swell, 16, 1.0f},
              {"Tremolo", "Volume wobbles while the key is down", Shape::Tremolo, 16, 0.6f}};
    case RowKind::Arpeggio:
      return {{"Major", "Major chord arpeggio (0, 4, 7)", Shape::ArpMajor, 3, 0.0f},
              {"Minor", "Minor chord arpeggio (0, 3, 7)", Shape::ArpMinor, 3, 0.0f},
              {"Octave", "Jumps between the note and one octave up", Shape::ArpOctave, 2, 0.0f}};
    case RowKind::Pitch:
      return {{"Drop", "Pitch falls at the start (laser, kick)", Shape::PitchDown, 8, 0.25f},
              {"Rise", "Pitch rises at the start", Shape::PitchUp, 8, 0.25f}};
    case RowKind::Cutoff:
      return {{"Wah", "Cutoff opens and closes in a loop", Shape::Wah, 16, 0.6f},
              {"Close", "Starts bright and gets darker", Shape::Decay, 16, 1.0f},
              {"Open", "Starts dark and gets brighter", Shape::Swell, 16, 1.0f}};
    case RowKind::Wave:
      break;
  }
  return {};
}

StepTable::Row make(RowKind kind, const Preset& preset, const StepTable::Row& current) {
  auto row = current;
  StepEdit::applyShape(row, kind, preset.shape, preset.length, preset.strength);
  return row;
}

int match(RowKind kind, const StepTable::Row& row) {
  const auto presets = presetsFor(kind);
  for (size_t i = 0; i < presets.size(); ++i) {
    const auto made = make(kind, presets[i], row);
    if (made.steps == row.steps && made.loopStart == row.loopStart && made.loopEnd == row.loopEnd &&
        made.releasePoint == row.releasePoint && made.mode == row.mode) {
      return (int)i;
    }
  }
  return -1;
}

}  // namespace RowPresets
