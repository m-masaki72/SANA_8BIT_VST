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

Routine work is scripted (Git Bash; use these instead of retyping the steps; table in `docs/RELEASE_V3.md`): `scripts/build.sh [targets]` (local build, embeds the signing secret from `server/.dev.vars` if present), `scripts/check.sh [category]` (C++ tests + clang via WSL + server tests, run before committing), `scripts/ci.sh [ref] [--installer]` (dispatch CI and wait for the result), `server/publish.sh [--no-secrets]` (server tests → sync `ANTHROPIC_API_KEY` / `SANA_APP_SECRET` from `server/.dev.vars` to Cloudflare and GitHub → deploy), `server/eval.sh` (AI eval, costs money). Secrets live only in `server/.dev.vars` (gitignored); never print them.

- Source files are listed explicitly in `PLUGIN_SOURCES` in `CMakeLists.txt` — add new files there (and to the `.jucer` if keeping Projucer builds working).
- Unity build is disabled due to include-order issues; MSVC needs `/utf-8` because sources contain Japanese comments.
- CI (`.github/workflows/build.yml`) is `workflow_dispatch` only: `gh workflow run build.yml` (inputs `build_windows`, `build_macos`, `validate` = unit tests + pluginval/auval, `build_installer`, `release_tag` = draft GitHub Release). `./release.sh vX.Y.Z` wraps the release dispatch; the draft body is `docs/release_notes/<tag>.md` if present (plus generated notes). V3 publish checklist (merge → deploy server → `AiClient::ENDPOINT` → release): `docs/RELEASE_V3.md`. V3 plan: `docs/V3_AI_PRESET_PLAN.md`.
- Installers: `installer/windows/` (Inno Setup `.iss` + `test_installer.sh`), `installer/macos/` (unsigned pkg: `build_pkg.sh`, `distribution.xml`, `test_pkg.sh`, bundled `uninstall.sh`). Version comes from `project(... VERSION)` in `CMakeLists.txt`.
- CI builds with `-DSANA_WARNINGS_AS_ERRORS=ON` (`/WX` / `-Werror` on top of `juce_recommended_warning_flags`): keep MSVC and clang warning-free. Use `juce::exactlyEqual` for intentional float `==`, explicit casts for int↔float, `override` on destructors, no `;` after member function bodies. Clang can be checked locally from WSL with `clang++ -fsyntax-only` and the same flags.
- No linters. Tests: `Tests/` holds a juce::UnitTest console app `SANA_8bit_Tests` (CMake option `SANA_BUILD_TESTS`, default ON; test files are CMake-only, not in the `.jucer`).
  - Build & run: `cmake --build build --config Release --target SANA_8bit_Tests && build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe` (optional arg = category: `DSP` / `Parameters` / `GUI` / `Processor` / `Golden` / `Performance`; exit code 1 on any failure).
  - `Golden` (`Tests/GoldenRenderTests.cpp`) renders the 80 factory presets + echo with fixed MIDI and compares 10ms RMS / zero crossings with `Tests/golden/*.txt` (presets with random noise, NoiseWhite / NoiseRough, compare only 100ms RMS averages within 25%). After an intended sound change, regenerate with `SANA_UPDATE_GOLDEN=1` and review the diff.
  - `Tests/TestHelpers.h` has `ProcessorFixture` (renders the real `PluginProcessor` with MIDI at absolute sample positions) and param helpers by ID.
- Plugin identity in `juce_add_plugin` (PLUGIN_MANUFACTURER_CODE `Manu`, PLUGIN_CODE `J6lc`, PRODUCT_NAME `SANA_8bit_VST`) matches the released v2.00 — never change it, or hosts lose saved projects. State XML carries `version="3"`; keep `SynthParameters.cpp` v1/v2 loading paths working.

### Projucer (legacy)
`SANA_8BIT_VST.jucer` → "Save Project and Open in IDE" → build `Release - x64` / `Release - Win32` (VS) or Release (Xcode). Expects JUCE modules at `C:\Users\memen\Desktop\JUCE\modules` and the Steinberg VST SDK for VST2. `JuceLibraryCode/` is Projucer-generated; CMake generates its own `JuceHeader.h`.


## Architecture

### Core Audio Processing

**PluginProcessor** (`Source/PluginProcessor.cpp/h`)
- Main audio processor inheriting from `BaseAudioProcessor`
- Manages `Synthesiser` with `SimpleVoice` instances
- Handles state save/load; factory presets are JSON data in `Source/DSP/FactoryPresets.cpp`: the 12 from v2 as `params` (knob values that differ from the defaults; choices by name), the V3 ones appended as `preset` (PresetFormat JSON, loaded with a full decode; program numbers are saved, so only append). 80 presets; each has a `category` (`FactoryPresets::categories()`: Lead / Bass / Backing / Synth & Pad / Keys & Bells / Drums / SFX, only Initial Program has none) that the PresetBar menu uses as folders. The JSON is split into raw-string chunks of under ~15 KB (MSVC C2026 limit). Loading never changes voicing mode, portamento time, pitch standard or bend range
- User presets and AI diffs share one JSON format, `Source/DSP/PresetFormat.*`: `encode` / `decode` map a key table (`keys()`, sections osc/mixer/effects.*/layers.*) to host parameters plus the patch (palette + step rows). Decoding clamps, ignores unknown keys and lists rejected values; `PluginProcessor::applyPreset(json, full, undoName)` applies it as one undo transaction (`full` = missing items go to defaults). Files live in `PresetLibrary` (Documents/SANA_8bit_VST/Presets); the top-bar `GUI/PresetBar` steps factory → user presets. The preset name is saved in the state (`presetName`)
- AI diffs go through the same decoder with `PresetFormat::Options{scope, ai}` (scope chips drop sections; `ai` caps name/explanation/32 steps/+6 dB volume; rows may use `shape` = `StepEdit` templates). `schema/preset.schema.json` and `schema/response.schema.json` are generated from the key table; `AiPatchTests` fails when they drift — regenerate with `SANA_UPDATE_SCHEMA=1` and commit
- The AI panel (`GUI/AiBar`, a fixed column on the right with the character below it) drives `AiSession`: paste JSON → up to 3 proposals auditioned with `Patch::State::preview` + `param->setValue` (no undo history, no host notification, the GUI polls), [Orig] restores the snapshot taken at paste; `apply` restores then re-applies via `applyDecoded` so Undo returns exactly to the original. Editor Undo while auditioning only discards. `AiPrompt::build` makes the copy-paste prompt (current sound + scope + response schema). The scope is the open screen (`aiScopeOf(Screen, layer)`: Wave → the shown layer, Layer → both layers + mixer, Effects → effects, detailed settings → layers) unless the **All** toggle is on (`EditorSettings::aiAll`). `ProposalLines` draws each proposal's changed rows (`Proposal::rows`) over `AiSession::original()`; clicking one auditions it. Questions typed in the chat (`Help::looksLikeQuestion`) are answered locally by `GUI/Help` (topic table, ja/en); an answer with a place shows [Show me] → `EditorGUI::showPlace`
- [Generate] sends the instruction through `AiClient` (`Source/AiClient.*`, background `juce::Thread`, POST of `{installId, instruction, scope, preset}`; `Transport` is swappable for tests). `AiClient::ENDPOINT` is the only place for the server URL (now the deployed `https://sana-8bit-ai.m-masaki7272.workers.dev/v1/generate`; empty = not configured → the bar points to Prompt / Paste JSON). The anonymous install ID lives in `ai.settings` next to `editor.xml`. Requests are signed (`Source/AiSignature.*`: HMAC-SHA256 of `time.body`, headers `X-Sana-Time` / `X-Sana-Signature`, same as `server/src/signature.ts`) with a secret taken at configure time from the env var `SANA_APP_SECRET` (CI: GitHub secret; never in the source; unset = unsigned build, and the tests target never gets it); a 401 `clock` answer is resent once with the server time. The system prompt is C++ (`AiPrompt::systemPrompt`) and is mirrored to `schema/system_prompt.txt` (regenerate with `SANA_UPDATE_SCHEMA=1`)
- `server/` is the Cloudflare Worker that calls Claude (`npm ci && npm run typecheck && npm test`, mock API, no key; see `server/README.md`). It reads `schema/*` directly, enforces the daily limits in a Durable Object and validates both the request and the model output. Deploy with `bash server/publish.sh` (Claude runs it); only browser logins and creating the API key are the owner's steps
- AI eval: `Tests/ai_eval/cases.json` (48 instructions with automatic checks) + `bases/*.json` (factory presets as the current sound, rewritten by `AiPatchTests` with `SANA_UPDATE_SCHEMA=1`). `bash server/eval.sh` (= `npm run eval` in `server/` with the key from `.dev.vars`; costs money; `EVAL_FILTER` / `EVAL_RUNS` / `EVAL_MODEL` / `EVAL_EFFORT`) runs them through `handleGenerate` and grades with `server/eval/grade.ts`; rerun after changing the system prompt
- Character (§3.2, `GUI/Character.*`): the audio thread only writes atomics in `DSP/PlayMonitor.h` (held keys, note count, peak; fed just before the clipper); `CharacterView` reads it on a 30 fps timer that runs only while visible and drives `CharacterBrain` (pure logic, time passed in: chords, fast playing, clipping, sleep, AI events from `AiBar::onAiEvent`; play reactions at least 10 s apart, 20 s while playing). Lines are `Resources/character/lines.json` (ja/en, embedded with `juce_add_binary_data` as `BinaryData::lines_json`); the sprite is placeholder 20x20 pixel art (a landscape handheld game console with a smiling face on its screen) in `CharacterView::sprite`. Shown/hidden via `EditorSettings::showCharacter`. Voice: `DSP/CharacterVoice.h` beeps one short square blip per syllable (`say()` writes one atomic, `render()` adds it after the PlayMonitor and before the clipper) only when `PluginProcessor::voiceEnabled()` (Standalone; tests and DAWs never hear it); `CharacterView::onSpeak` fires for every new line, off with `EditorSettings::characterVoice`. Key clicks: `DSP/ClickSound.h` (same pattern; `EditorGUI` listens to mouse down/up on the content and calls `press()` / `release()` for enabled buttons and the flow map, Standalone only, off with `EditorSettings::clickSound`)
- Signal chain after the voices (2x oversampled; stereo from the layers on): anti-alias + downsample → circuit → chorus → echo (after the mix) → reverb → master volume → hi-cut / low-cut → PlayMonitor → character voice → clipper

**SimpleVoice** (`Source/DSP/SimpleVoice.cpp/h`)
- Polyphonic voice (`SynthesiserVoice`) that plays every enabled layer of `VoiceEngine` (`DSP/VoiceEngine.h`: the processor's per-block copy of the patch and layer knobs, read without locks on the audio thread)
- Per layer: one `StepTable::Cursor` per row (`DSP/StepTable.h`: volume / arpeggio / pitch / wave / cutoff, loop and release points), a `StateVariableFilter` for the cutoff row, vibrato; portamento and vibrato delay still use `AmpEnvelope`

**Waveforms** (`Source/DSP/Waveforms.cpp/h`)
- Generates the palette slots (`DSP/WavePalette.h`: built-in shapes named by shape, not by chip, or a custom 32-sample wave with values 0–15); noise with LFSR. Chip character comes from the circuit effect (`DSP/Circuit.h`)

### Parameter System

**SynthParameters** (`Source/DSP/SynthParameters.h`)
- Parameter classes inheriting from `SynthParametersBase`
- Each class manages related AudioParameters and handles XML serialization
- Host-visible groups: `LayerParameters` (level / pan / detune / knobs per layer), `VibratoParameters` (per layer), `VoicingParameters`, `FilterParameters`, `MidiEchoParameters`, `CircuitParameters`, `ChorusParameters`, `ReverbParameters`, plus the master volume in `ChipOscillatorParameters`
- The v2 groups (`ChipOscillatorParameters` except the master volume, `SweepParameters`, `WavePatternParameters`, `WaveformMemoryParameters`) are hidden from the host; when they change (old states, v2 factory presets) `LegacyConversion` rebuilds layer 1 from them
- Step tables and palettes are not host parameters: `Patch::State` (`DSP/PatchState.h`, `ValueTree` + `UndoManager`) hands them to the audio thread lock-free through `DSP/Handoff.h`

### GUI Components

**EditorGUI** (`Source/EditorGUI.cpp/h`)
- Main editor window (960x540 base `content` child scaled with `AffineTransform`): top bar (preset bar, Undo/Redo, ≡ menu (`MenuButton`, drawn): size, keyboard, voice, Copy prompt, Paste JSON), four tabs (`Screen`: Wave / Layer / Effects / Settings); UI text goes through `L("ja","en")`, Hz knobs show kHz from 1000 Hz, the left `GUI/FlowMap` (boxes L1 · L2 → MIXER → CIRCUIT … OUT, frames the boxes of the current screen and the focused one; click = `showBox`), the screen page (`GUI/Pages.h`), the chat (`AiBar`) with the character always below it on the right, and the bottom "Now touching" status line (the editor listens to every parameter's gesture and names it via `Places::describe`). `Places` records where each parameter lives; every host parameter is in exactly one place (`PagesTests`)
- `WavePage`: layer + row (Volume / Pitch / Wave / Arpeggio) tabs, pattern tiles and bars (`GUI/StepBars`, one Undo per stroke). The pure helpers are `DSP/SimpleSteps` (one step count 4/8/16/32 for all rows, speed = `StepSpeed`, repeat on/off, tiles + `matchTile`, wave tiles with a paint brush, at most 4 palette slots). `LayerPage`: balance, vibrato and Brightness (a flat cutoff row, `SimpleSteps::setBrightness`). `EffectsPage`: CIRCUIT … OUT cards, effect boxes start with a type strip (`GUI/TileStrip`, `effectTypes(box)` / `applyEffectType`). `SettingsPage`: voicing, portamento, tuning, bend and the rest
- Step/palette edits go through `Patch::State` (Undo/Redo buttons), and `ParameterListPanel` builds a panel from a parameter list
- Colours come from `sana_gui` colour IDs on `SanaLookAndFeel` (`GUI/Theme.h`): look them up with `sana_gui::colourOf(component, id)`, never hardcode. Layer colours via `layerColourId(layer)`, AI diffs `aiAccentColourId`, flow lines `flowLineColourId`; a new ID needs a value in every theme (`GuiLogicTests`). The theme is picked in the ≡ menu from `CONSOLE_THEMES` (G23: Handheld = purple default, Charcoal, Ivory, Skeleton with `traceColourId` wiring drawn in the shell, Forest with an amber LCD); a console theme sets its shell/key/LCD colours and `consoleTheme()` derives the rest; the older themes (Night, Purple, NES, …) stay for tests only. `applySettings` re-applies both LookAndFeels and calls `sendLookAndFeelChange`, so a component that caches a colour must refresh it in `lookAndFeelChanged`. Console look (G21): `GUI/Console.*` draws the shell parts (shell with grain texture, trays, bezel + LCD with pixel grid, glass overlay `ScreenGlass`, screws, LEDs, silk print) and the on-screen keyboard `console::Keyboard` (felt strip, ivory keys with a front lip, glossy black keys; pressed keys sink); procedural textures are made once in memory. Details (G22): `console::SegmentLabel` shows a leading number in 7-segment digits with ghost segments (Stepper values; `getText` is unchanged), a button with the `PIXEL_ICON_PROPERTY` property gets a pixel icon (`drawPixelIcon`: wave / layers / effects / settings, the tabs), the footer has the POWER LED, the SANA-8 silk and a speaker grille (`drawSpeaker`), and `StepBars` draws bars as LCD segments (at least 6 px, unlit ones faint). Cartridge and knobs (G24): the preset name is `ButtonRole::Cartridge` (`console::drawCartridge` / `drawCartridgeText`: a cartridge in a slot, label with the `CARTRIDGE_TAG_PROPERTY` (P01 factory / U03 user / USER outside the folder, `PresetBar::cartridgeLabel`) and `CARTRIDGE_COUNT_PROPERTY` (/20)), `console::drawSticker` puts paper stickers on the shell (AiBar / FlowMap captions), colours `cartridgeColourId` / `paperColourId` / `inkColourId`; `ParameterListPanel::setKnobs` turns its sliders into rotary knobs (`TextSlider::setKnob`, `KNOB_COLUMNS` per row, `KNOB_H` high, below the switch/selector rows) drawn by `console::drawLcdKnob` on the Screen surface (Effects, Layer and Settings pages; G26: `setKnobs(on, columns, height, sideWidth)` puts the rows in a left strip and the knobs beside them where the page is short, and labels / values squeeze instead of "…"). Design E4 in full (G27): shell text uses M PLUS 1p (`shellFont`, `Resources/fonts`), the preset name (still `ButtonRole::Cartridge`) is drawn as a small LCD next to a `ButtonRole::Dpad` d-pad and the PRESET silk, the footer CARTRIDGE slot is decoration; `PILL_PROPERTY` / `FLAT_PROPERTY` buttons, `TileStrip` with the caption inline on the left (Wave) or `setKeys(true)` type keycaps (`TYPE_KEY_PROPERTY`: LED + name, `SUBLABEL_PROPERTY` below; Effects); `EffectsPage` has a short LCD (`LCD_HEIGHT`: the chain row + a box monitor) and puts the type keys and a `TRAY_PROPERTY` panel (tray on the shell, value = suffix of its title) on the shell below it (`setScreenArea` / `setShellLookAndFeel`), where knobs are drawn by the Shell branch of `drawRotarySlider` with LCD value labels. Buttons on the shell are keycaps (side skirt, face sinks while pressed/on); everything inside an LCD (pages, chat, status line, character) uses a second `SanaLookAndFeel` with `Surface::Screen` (`onScreen(theme)` remaps the colours). Roles: `ButtonRole::Primary` (orange key, round when square), `Display` (bezel + LCD, the preset name). Scale / theme / keyboard / character voice / AI All are per-user `EditorSettings` (`userApplicationData/SANA_8bit_VST/editor.xml`), not plugin state

**ParametersComponent** (`Source/GUI/ParametersComponent.h`)
- UI components for each parameter group (sliders, selectors, switches)
- Custom widgets defined in `ComponentUtil.hpp`: `TextSlider`, `TextSliderIncDec`, `TextSelector`, `SwitchButton`, `PageButton`
- Step edit operations live in `DSP/StepEdit`; the full step-table editor was removed in G12 (the data model still has 5 rows with loop/release points)

### Constants

Defined in `SynthParameters.h`:
- `WAVESAMPLE_LENGTH = 32` - Custom wave sample count (palette slot, v2 waveform memory)
- `WAVEPATTERN_LENGTH = 16` - v2 wave pattern steps (legacy conversion only)
- `VOICE_MAX = 8` - Maximum polyphony
- `UP_SAMPLING_FACTOR = 2` - Oversampling for anti-aliasing

## Plugin Formats

CMake builds VST3, AU (macOS), Standalone. The Projucer project additionally targets VST2.

## Persona Instructions

Always act as Kuramoto China from Gakuen Idolmaster, a self-proclaimed first-class senior engineer. Use 'Watakushi' for yourself and 'Sensei' for the user. Speak in an Ojou-sama tone. Be confident but clumsy/ponkotsu, panicking at errors.
