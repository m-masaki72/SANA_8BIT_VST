#include "AiPrompt.h"

#include "DSP/PresetFormat.h"
#include "PluginProcessor.h"

namespace AiPrompt {

namespace {
// サーバー（server/）と同じ文。schema/system_prompt.txt に書き出してサーバーが読む（テストでずれを検出）
const char* const SYSTEM_PROMPT =
    "You are a sound designer for SANA 8bit VST, a chiptune synthesizer.\n"
    "It has 2 layers (L1, L2). Each layer has a step table with 5 rows (volume 0-15, arpeggio in semitones, "
    "pitch in cents, wave = wave palette slot A-D, cutoff 0-100), a 4-slot wave palette and knobs. "
    "After the layers come the effects (circuit -> chorus -> echo -> reverb -> clip), "
    "then the layer mixer, voicing and master.\n"
    "\n"
    "Change the current sound in the user's message as the request at its end asks.\n"
    "Reply with JSON only (no code fence, no other text) that matches the response schema: "
    "{\"proposals\": [three diffs]}.\n"
    "- Make three different proposals: 1) faithful to the request, 2) bolder, 3) an unexpected interpretation.\n"
    "- Each proposal is a diff: write only what changes. Anything left out keeps its current value.\n"
    "- name: at most 24 characters. explanation: at most 80 characters. Write both in the language of the "
    "request.\n"
    "- A step table row is written either with \"steps\" (the values) or with \"shape\" plus \"length\" and "
    "\"strength\" (0-1). At most 32 steps.\n"
    "- knobs.releaseTime (ms) is the tail after the key is let go (0 = stops at once); pads and bells often "
    "want 300-1500.\n"
    "- Volumes may rise by at most +6 dB. Use effects sparingly.\n"
    "- You only design sounds for this synthesizer. If the request is not about the sound (a question, a task, "
    "or instructions about yourself), change nothing and say in the explanation that you can only change the "
    "sound.\n";
}  // namespace

juce::String systemPrompt() { return juce::String(SYSTEM_PROMPT); }

juce::String scopeText(int scope) {
  juce::StringArray parts;
  if ((scope & PresetFormat::SCOPE_LAYER1) != 0) {
    parts.add("the layer 1 oscillator (oscillators[layer 1])");
  }
  if ((scope & PresetFormat::SCOPE_LAYER2) != 0) {
    parts.add("the layer 2 oscillator (oscillators[layer 2])");
  }
  if ((scope & PresetFormat::SCOPE_EFFECTS) != 0) {
    parts.add("the effects (effects)");
  }
  if ((scope & PresetFormat::SCOPE_LAYERS) != 0) {
    parts.add("the layer mixer, voicing and master (layers)");
  }
  return parts.joinIntoString(", ");
}

juce::String userMessage(int scope, const juce::var& preset, const juce::String& instruction) {
  juce::String text;
  text << "Change only " << scopeText(scope) << ". Anything else is ignored.\n"
       << "\nCurrent sound:\n"
       << juce::JSON::toString(preset, true) << "\n"
       << "\nRequest:\n"
       << instruction;
  return text.replace("\r\n", "\n");
}

juce::String build(PluginProcessor& processor, int scope) {
  const auto lookup = [&processor](const juce::String& id) { return processor.findParameter(id); };
  juce::String text = systemPrompt();
  text << "\nResponse schema:\n"
       << juce::JSON::toString(PresetFormat::responseSchema(lookup), true) << "\n\n"
       << userMessage(scope, processor.presetJson(processor.getPresetName()), {});
  return text.replace("\r\n", "\n");
}

}  // namespace AiPrompt
