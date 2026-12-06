/*
  ==============================================================================

    WavePalette.h
    波形パレット: Wave 行の A〜D に当てる 4 枠。各枠は内蔵の波形か「自作」（32 サンプル・値 0〜15）。
    内蔵の波形は形の名前で呼ぶ（機種名は付けない。出力回路の癖はエフェクトの「回路」で付ける）。

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>

namespace Wave {

#define SANA_WAVE_SHAPES(X)          \
  X(Square50, "Square50")            \
  X(Square25, "Square25")            \
  X(Square12, "Square12.5")          \
  X(Triangle, "Triangle")            \
  X(StepTriangle, "StepTriangle")    \
  X(Sine, "Sine")                    \
  X(Saw, "Saw")                      \
  X(NoiseLong, "NoiseLong")          \
  X(NoiseShort, "NoiseShort")        \
  X(NoiseWhite, "NoiseWhite")        \
  X(NoiseRough, "NoiseRough")        \
  X(Custom, "Custom")

#define SANA_WAVE_SHAPE_ENUM(id, name) id,
enum class Shape { SANA_WAVE_SHAPES(SANA_WAVE_SHAPE_ENUM) Count };
#undef SANA_WAVE_SHAPE_ENUM

constexpr int SHAPE_COUNT = (int)Shape::Count;
constexpr int CUSTOM_LENGTH = 32;
constexpr int CUSTOM_MAX = 15;
constexpr int PALETTE_SIZE = 4;

// 形の名前（保存・JSON に使う）。範囲外は空文字
juce::String shapeName(Shape shape);
// 名前から形を探す。見つからなければ false
bool shapeFromName(const juce::String& name, Shape& shape);

using CustomSamples = std::array<int, CUSTOM_LENGTH>;

// 自作の見本（テンプレート）: v2 の Rough_Sine・Rough_Saw と同じ形
CustomSamples roughSineTemplate();
CustomSamples roughSawTemplate();

struct Slot {
  Shape shape = Shape::Square50;
  CustomSamples custom{};  // shape == Custom の時だけ使う

  bool operator==(const Slot& other) const {
    return shape == other.shape && (shape != Shape::Custom || custom == other.custom);
  }
  bool operator!=(const Slot& other) const { return !(*this == other); }

  static Slot builtin(Shape s) {
    Slot slot;
    slot.shape = s;
    return slot;
  }
  static Slot customOf(const CustomSamples& samples) {
    Slot slot;
    slot.shape = Shape::Custom;
    slot.custom = samples;
    return slot;
  }
};

struct Palette {
  std::array<Slot, PALETTE_SIZE> slots{};

  bool operator==(const Palette& other) const { return slots == other.slots; }
  bool operator!=(const Palette& other) const { return !(*this == other); }

  // 範囲外の形・値を直す
  void sanitize();
};

// ValueTree への変換（パッチの保存と Undo に使う）
const juce::Identifier& paletteType();
juce::ValueTree toValueTree(const Palette& palette);
Palette fromValueTree(const juce::ValueTree& tree);

}  // namespace Wave
