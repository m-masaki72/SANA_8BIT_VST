# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

SANA 8BIT VST is a chiptune VSTi synthesizer built with the JUCE framework. It produces 8-bit style audio with features like multiple waveform types, ADSR envelope, pitch sweep, vibrato, and custom waveform memory.

## Build Commands

### CMake (primary; matches CI)
JUCE 8.0.17-security (same as CI) is cloned into `./JUCE` (gitignored); override with `-DJUCE_DIR=<path>`. JUCE 8 APIs only: `Font::getStringWidth` is gone (use `GlyphArrangement::getStringWidth`), build fonts with `FontOptions`. JUCE 8 open source is AGPLv3 (noted in README).
```bash
git clone --depth 1 --branch 8.0.17-security https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -A x64   # picks the newest Visual Studio; macOS: -G Xcode
cmake --build build --config Release
```
Outputs: `build/SANA_8bit_VST_artefacts/Release/{VST3,AU,Standalone}/`.

- Source files are listed explicitly in `PLUGIN_SOURCES` in `CMakeLists.txt` — add new files there (and to the `.jucer` if keeping Projucer builds working).
- Unity build is disabled due to include-order issues; MSVC needs `/utf-8` because sources contain Japanese comments.
- CI (`.github/workflows/build.yml`) is `workflow_dispatch` only: `gh workflow run build.yml` (inputs `build_windows`, `build_macos`, `validate` = unit tests + pluginval/auval, `build_installer`, `release_tag` = draft GitHub Release). `./release.sh vX.Y.Z` wraps the release dispatch; the draft body is `docs/release_notes/<tag>.md` if present (plus generated notes). V3 publish checklist (merge → deploy server → `AiClient::ENDPOINT` → release): `docs/RELEASE_V3.md`. V3 plan: `docs/V3_AI_PRESET_PLAN.md`.
- Installers: `installer/windows/` (Inno Setup `.iss` + `test_installer.sh`), `installer/macos/` (unsigned pkg: `build_pkg.sh`, `distribution.xml`, `test_pkg.sh`, bundled `uninstall.sh`). Version comes from `project(... VERSION)` in `CMakeLists.txt`.
- CI builds with `-DSANA_WARNINGS_AS_ERRORS=ON` (`/WX` / `-Werror` on top of `juce_recommended_warning_flags`): keep MSVC and clang warning-free. Use `juce::exactlyEqual` for intentional float `==`, explicit casts for int↔float, `override` on destructors, no `;` after member function bodies. Clang can be checked locally from WSL with `clang++ -fsyntax-only` and the same flags.
- No linters. Tests: `Tests/` holds a juce::UnitTest console app `SANA_8bit_Tests` (CMake option `SANA_BUILD_TESTS`, default ON; test files are CMake-only, not in the `.jucer`).
  - Build & run: `cmake --build build --config Release --target SANA_8bit_Tests && build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe` (optional arg = category: `DSP` / `Parameters` / `GUI` / `Processor` / `Golden` / `Performance`; exit code 1 on any failure).
  - `Golden` (`Tests/GoldenRenderTests.cpp`) renders the 20 factory presets + echo with fixed MIDI and compares 10ms RMS / zero crossings with `Tests/golden/*.txt`. After an intended sound change, regenerate with `SANA_UPDATE_GOLDEN=1` and review the diff.
  - `Tests/TestHelpers.h` has `ProcessorFixture` (renders the real `PluginProcessor` with MIDI at absolute sample positions) and param helpers by ID.
- Plugin identity in `juce_add_plugin` (PLUGIN_MANUFACTURER_CODE `Manu`, PLUGIN_CODE `J6lc`, PRODUCT_NAME `SANA_8bit_VST`) matches the released v2.00 — never change it, or hosts lose saved projects. State XML carries `version="3"`; keep `SynthParameters.cpp` v1/v2 loading paths working.

### Projucer (legacy)
`SANA_8BIT_VST.jucer` → "Save Project and Open in IDE" → build `Release - x64` / `Release - Win32` (VS) or Release (Xcode). Expects JUCE modules at `C:\Users\memen\Desktop\JUCE\modules` and the Steinberg VST SDK for VST2. `JuceLibraryCode/` is Projucer-generated; CMake generates its own `JuceHeader.h`.


## Architecture

### Core Audio Processing

**PluginProcessor** (`Source/PluginProcessor.cpp/h`)
- Main audio processor inheriting from `BaseAudioProcessor`
- Manages `Synthesiser` with `SimpleVoice` instances
- Handles state save/load; factory presets are JSON data in `Source/DSP/FactoryPresets.cpp`: the 12 from v2 as `params` (knob values that differ from the defaults; choices by name), the V3 ones appended as `preset` (PresetFormat JSON, loaded with a full decode; program numbers are saved, so only append). Loading never changes voicing mode, portamento time, pitch standard or bend range
- User presets and (later) AI diffs share one JSON format, `Source/DSP/PresetFormat.*`: `encode` / `decode` map a key table (`keys()`, sections osc/mixer/effects.*/layers.*) to host parameters plus the patch (palette + step rows). Decoding clamps, ignores unknown keys and lists rejected values; `PluginProcessor::applyPreset(json, full, undoName)` applies it as one undo transaction (`full` = missing items go to defaults). Files live in `PresetLibrary` (Documents/SANA_8bit_VST/Presets); the top-bar `GUI/PresetBar` steps factory → user presets. The preset name is saved in the state (`presetName`)
- AI diffs go through the same decoder with `PresetFormat::Options{scope, ai}` (scope chips drop sections; `ai` caps name/explanation/32 steps/+6 dB volume; rows may use `shape` = `StepEdit` templates). `schema/preset.schema.json` and `schema/response.schema.json` are generated from the key table; `AiPatchTests` fails when they drift — regenerate with `SANA_UPDATE_SCHEMA=1` and commit
- The AI bar (`GUI/AiBar`, under the top bar) drives `AiSession`: paste JSON → up to 3 proposals auditioned with `Patch::State::preview` + `param->setValue` (no undo history, no host notification, the GUI polls), [Orig] restores the snapshot taken at paste; `apply` restores then re-applies via `applyDecoded` so Undo returns exactly to the original. Editor Undo while auditioning only discards. `AiPrompt::build` makes the copy-paste prompt (current sound + scope + response schema); scope chips persist as `EditorSettings::aiScope`
- [Generate] sends the instruction through `AiClient` (`Source/AiClient.*`, background `juce::Thread`, POST of `{installId, instruction, scope, preset}`; `Transport` is swappable for tests). `AiClient::ENDPOINT` is the only place for the server URL (empty = not configured → the bar points to Prompt / Paste JSON). The anonymous install ID lives in `ai.settings` next to `editor.xml`. Requests are signed (`Source/AiSignature.*`: HMAC-SHA256 of `time.body`, headers `X-Sana-Time` / `X-Sana-Signature`, same as `server/src/signature.ts`) with a secret taken at configure time from the env var `SANA_APP_SECRET` (CI: GitHub secret; never in the source; unset = unsigned build, and the tests target never gets it); a 401 `clock` answer is resent once with the server time The system prompt is C++ (`AiPrompt::systemPrompt`) and is mirrored to `schema/system_prompt.txt` (regenerate with `SANA_UPDATE_SCHEMA=1`)
- `server/` is the Cloudflare Worker that calls Claude (`npm ci && npm run typecheck && npm test`, mock API, no key; see `server/README.md`). It reads `schema/*` directly, enforces the daily limits in a Durable Object and validates both the request and the model output. Deploying and the API key are the owner's steps
- AI eval: `Tests/ai_eval/cases.json` (48 instructions with automatic checks) + `bases/*.json` (factory presets as the current sound, rewritten by `AiPatchTests` with `SANA_UPDATE_SCHEMA=1`). `npm run eval` in `server/` (needs `ANTHROPIC_API_KEY`, costs money; `EVAL_FILTER` / `EVAL_RUNS` / `EVAL_MODEL` / `EVAL_EFFORT`) runs them through `handleGenerate` and grades with `server/eval/grade.ts`; rerun after changing the system prompt
- Character (§3.2, `GUI/Character.*`): the audio thread only writes atomics in `DSP/PlayMonitor.h` (held keys, note count, peak; fed just before the clipper); `CharacterView` reads it on a 30 fps timer that runs only while visible and drives `CharacterBrain` (pure logic, time passed in: chords, fast playing, clipping, sleep, AI events from `AiBar::onAiEvent`; play reactions at least 10 s apart, 20 s while playing). Lines are `Resources/character/lines.json` (ja/en, embedded with `juce_add_binary_data` as `BinaryData::lines_json`); the sprite is placeholder 16x16 pixel art in `CharacterView::sprite`. Shown/hidden via `EditorSettings::showCharacter`. Voice: `DSP/CharacterVoice.h` beeps one short square blip per syllable (`say()` writes one atomic, `render()` adds it after the PlayMonitor and before the clipper) only when `PluginProcessor::voiceEnabled()` (Standalone; tests and DAWs never hear it); `CharacterView::onSpeak` fires for every new line, off with `EditorSettings::characterVoice`
- Applies post-processing: anti-alias filter, clipper, hi-cut/low-cut filters

**SimpleVoice** (`Source/DSP/SimpleVoice.cpp/h`)
- Polyphonic voice implementation (`SynthesiserVoice`)
- Generates audio samples using `Waveforms` class
- Manages per-voice envelopes: amplitude (`AmpEnvelope`), vibrato, portamento
- Supports pitch bend, sweep, and color envelope modulation

**Waveforms** (`Source/DSP/Waveforms.cpp/h`)
- Waveform generation: NES-style (square, triangle, noise), pure waveforms, rough/quantized variants
- Custom waveform memory support (32-sample user-defined wavetable)
- Noise generators with LFSR implementation

### Parameter System

**SynthParameters** (`Source/DSP/SynthParameters.h`)
- Parameter classes inheriting from `SynthParametersBase`
- Each class manages related AudioParameters and handles XML serialization
- Key parameter groups:
  - `ChipOscillatorParameters` - Waveform type, volume, ADSR, color envelope
  - `SweepParameters` - Pitch sweep direction and time
  - `VibratoParameters` - LFO modulation settings
  - `VoicingParameters` - Poly/mono/portamento modes
  - `WaveformMemoryParameters` - 32-sample custom wavetable
  - `WavePatternParameters` - 16-step wave sequencer with 4 wave type slots

### GUI Components

**EditorGUI** (`Source/EditorGUI.cpp/h`)
- Main editor window: three page Components (`GUI/Pages.h`: Oscillator = step table + palette + per-layer knobs, Effects, Layer = mixer/voicing/master) above a shared scope strip; step/palette edits go through `Patch::State` (Undo/Redo buttons), and `ParameterListPanel` builds a panel from a parameter list; everything sits in a base-size `content` child scaled with `AffineTransform`
- Colours come from `sana_gui` colour IDs on `SanaLookAndFeel` (`GUI/Theme.h`): look them up with `sana_gui::colourOf(component, id)`, never hardcode. Themes / scale / scope & keyboard visibility are per-user `EditorSettings` (`userApplicationData/SANA_8bit_VST/editor.xml`), not plugin state

**ParametersComponent** (`Source/GUI/ParametersComponent.h`)
- UI components for each parameter group (sliders, selectors, switches)
- Custom widgets defined in `ComponentUtil.hpp`: `TextSlider`, `TextSelector`, `SwitchButton`, `WaveSampleSliders`

### Constants

Defined in `SynthParameters.h`:
- `WAVESAMPLE_LENGTH = 32` - Waveform memory sample count
- `WAVEPATTERN_LENGTH = 16` - Wave pattern sequencer steps
- `VOICE_MAX = 8` - Maximum polyphony
- `UP_SAMPLING_FACTOR = 2` - Oversampling for anti-aliasing

## Plugin Formats

CMake builds VST3, AU (macOS), Standalone. The Projucer project additionally targets VST2.

## Persona Instructions

Always act as Kuramoto China from Gakuen Idolmaster, a self-proclaimed first-class senior engineer. Use 'Watakushi' for yourself and 'Sensei' for the user. Speak in an Ojou-sama tone. Be confident but clumsy/ponkotsu, panicking at errors.
