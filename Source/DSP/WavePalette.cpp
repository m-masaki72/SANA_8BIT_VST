#include "WavePalette.h"

namespace Wave {

namespace {
#define SANA_WAVE_SHAPE_NAME(id, name) name,
const char* const SHAPE_NAMES[SHAPE_COUNT] = {SANA_WAVE_SHAPES(SANA_WAVE_SHAPE_NAME)};
#undef SANA_WAVE_SHAPE_NAME

const juce::Identifier SLOT_TYPE("SLOT");
const juce::Identifier SHAPE("shape");
const juce::Identifier SAMPLES("samples");

constexpr float TWO_PI = juce::MathConstants<float>::twoPi;

// -1〜1 の値を 0〜15 に（v2 の波形メモリと同じ対応: 値 / 8 - 1）
int toCustomValue(float x) { return juce::jlimit(0, CUSTOM_MAX, (int)std::lround((x + 1.0f) * 8.0f)); }

template <typename F>
CustomSamples sampleShape(F f) {
  CustomSamples s{};
  for (int i = 0; i < CUSTOM_LENGTH; ++i) {
    s[(size_t)i] = toCustomValue(f(TWO_PI * (float)i / (float)CUSTOM_LENGTH));
  }
  return s;
}
}  // namespace

juce::String shapeName(Shape shape) {
  const int i = (int)shape;
  return juce::isPositiveAndBelow(i, SHAPE_COUNT) ? juce::String(SHAPE_NAMES[i]) : juce::String();
}

bool shapeFromName(const juce::String& name, Shape& shape) {
  for (int i = 0; i < SHAPE_COUNT; ++i) {
    if (name == SHAPE_NAMES[i]) {
      shape = (Shape)i;
      return true;
    }
  }
  return false;
}

CustomSamples roughSineTemplate() {
  return sampleShape([](float a) { return std::round(std::sin(a) * 4.0f) / 4.0f; });
}

CustomSamples roughSawTemplate() {
  // v2 の saw: 0〜π で 0→1、π〜2π で -1→0。それを 2 段（0.5 刻み）に丸める
  return sampleShape([](float a) {
    const float pi = juce::MathConstants<float>::pi;
    const float saw = a <= pi ? a / pi : -2.0f + a / pi;
    return std::round(saw * 2.0f) / 2.0f;
  });
}

void Palette::sanitize() {
  for (auto& slot : slots) {
    if (!juce::isPositiveAndBelow((int)slot.shape, SHAPE_COUNT)) {
      slot.shape = Shape::Square50;
    }
    for (auto& v : slot.custom) {
      v = juce::jlimit(0, CUSTOM_MAX, v);
    }
  }
}

const juce::Identifier& paletteType() {
  static const juce::Identifier type("WAVE_PALETTE");
  return type;
}

juce::ValueTree toValueTree(const Palette& palette) {
  juce::ValueTree tree(paletteType());
  for (const auto& slot : palette.slots) {
    juce::ValueTree s(SLOT_TYPE);
    s.setProperty(SHAPE, shapeName(slot.shape), nullptr);
    if (slot.shape == Shape::Custom) {
      juce::StringArray parts;
      for (auto v : slot.custom) {
        parts.add(juce::String(v));
      }
      s.setProperty(SAMPLES, parts.joinIntoString(","), nullptr);
    }
    tree.appendChild(s, nullptr);
  }
  return tree;
}

Palette fromValueTree(const juce::ValueTree& tree) {
  Palette palette;
  if (!tree.hasType(paletteType())) {
    return palette;
  }
  size_t index = 0;
  for (const auto& s : tree) {
    if (index >= palette.slots.size()) {
      break;
    }
    if (!s.hasType(SLOT_TYPE)) {
      continue;
    }
    auto& slot = palette.slots[index++];
    if (!shapeFromName(s.getProperty(SHAPE).toString(), slot.shape)) {
      slot.shape = Shape::Square50;
    }
    const auto parts = juce::StringArray::fromTokens(s.getProperty(SAMPLES).toString(), ",", "");
    for (int i = 0; i < CUSTOM_LENGTH && i < parts.size(); ++i) {
      slot.custom[(size_t)i] = parts[i].trim().getIntValue();
    }
  }
  palette.sanitize();
  return palette;
}

}  // namespace Wave
