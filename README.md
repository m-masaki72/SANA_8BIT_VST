SANA 8BIT VST
====

Overview  
This is Simple VSTi Synthesizer for chiptune.

![screenshot](./ScreenShot/SANA_V3.png)

## Description
"SANA 8BIT VST" is a chiptune synthesizer plugin built with the [JUCE](https://juce.com/) framework.
Each of its two layers plays short step patterns (volume, pitch, wave shape, arpeggio, brightness) over a small palette of chip waveforms, then the sound goes through chip-style effects with knobs. An AI assistant, SANA, can make or change sounds from a sentence.

Plugin formats: VST3 (Windows / macOS), AU (macOS), Standalone application.

> Note: VST2 (`.dll` / `.vst`) and 32-bit builds were provided up to v2.00 and are no longer built.

## What's new in V3
- **One window, four tabs**: **Wave** (draw the step patterns of a layer), **Layers** (balance of the two layers, vibrato, brightness), **Effects** and **Settings** (voicing, portamento, tuning, pitch bend). The map on the left shows the signal flow, L1 · L2 → MIX → CIRCUIT → CHORUS → ECHO → REVERB → OUT, with a short summary in each box; click a box to open it.
- **Step patterns**: Volume, Pitch, Shape and Arpeggio rows, each with its own 4 / 8 / 16 / 32 steps and speed, repeat or play once. Drag the bars, or click a pattern tile (drawn as its shape: plucks, swells, gates, scoops, lasers, chords, waveforms …). Shape can be painted step by step. Click a step number under the Volume row to set the release point, and set Release to let notes fade after the key is let go. One stroke or tile = one Undo step.
- **Two layers** with level, pan and detune, plus poly / mono / portamento voicing and a master volume.
- **Effects** after the mix, each starting from a type: circuit colour (Clean / NES / GameBoy / PSG / C64-*style* / Lo-Fi; an approximation, not an emulation), chorus, echo (ping-pong) and reverb, then hi / low cut.
- **Presets**: 80 factory presets in folders by use (Lead, Bass, Backing, Synth & Pad, Keys & Bells, Drums, SFX; the 12 from v2 plus 68 new ones that show layers, step rows and effects) and user presets saved as JSON in `Documents/SANA_8bit_VST/Presets` (Save / Open in the top bar).
- **SANA, the AI assistant** (always on the right, with a little pixel character below): describe a sound ("a wobbly bass", "make it more retro"), get up to 3 proposals, audition them against the original and apply one. Apply is a single Undo step. SANA works on the screen you have open; **Everything** lets it change the whole sound. Each proposal shows the rows it changes as small lines over the original. Ask a question ("where is portamento?") and SANA answers and can show you the place.
  - **Copy prompt** in the ≡ menu copies a prompt (your current sound + the answer format) to paste into any AI chat; **Paste JSON** reads its answer. This works offline and sends nothing anywhere.
  - **Send** passes the request to the SANA AI server (see Privacy). If the server cannot be reached or the daily limit is used up, Copy prompt / Paste JSON still work.
- **Look**: a little handheld game console. The pages sit on green LCD screens (DotGothic16 font, 7-segment numbers), the buttons are keys (M PLUS 1p font), the preset sits on a small LCD with a d-pad (14 / 80) and the effects have type keys with LEDs and knobs in a tray. The ≡ menu picks the console colour (Handheld purple, Charcoal, Ivory, Skeleton, Forest with an amber screen) and the size (the whole window scales), shows the on-screen keyboard and, in the Standalone app, turns SANA's voice and the key clicks on or off. The interface follows the system language (Japanese or English).

![Japanese screen](./ScreenShot/SANA_V3_ja.png)

Projects saved with v1 / v2 still open. The old envelope, sweep and wave-pattern settings are converted to step tables, so some sounds may differ slightly; automation recorded on the old envelope knobs may no longer behave the same.

## Privacy (AI Generate)
Only asking SANA for a sound (**Send** in the chat) contacts a server; questions are answered inside the plugin. A request sends:
- your request text (up to 200 characters) and the selected scope,
- the current sound as preset JSON (no audio, no project, no file names),
- an anonymous random install ID (stored in `ai.settings` next to the editor settings; used only for the daily limit).

The server forwards the request and the sound to Anthropic's Claude API to make the proposals and returns them. It does not store the request text or the sound; it logs only the outcome and token counts. Limits: 30 requests per install and day, plus an overall daily limit. Prompt / Paste JSON and everything else in the plugin work without any network access.

## Demo
[![IMAGE ALT TEXT HERE](http://img.youtube.com/vi/sYuJSuVvris/0.jpg)](http://www.youtube.com/watch?v=sYuJSuVvris)

## How to Use
The Japanese manual previously hosted on niconico channel blomaga is no longer available.
See the [project page](https://morilab-garage.com/projects/sana-8bit-vst/) and the [blog article](https://mementomori7272.hatenablog.com/entry/sana_8bit_vst) instead.

## Install
Download the installer (recommended) or the zip for your OS from [Releases](https://github.com/m-masaki72/SANA_8BIT_VST/releases).

### Installer
- **Windows** (`SANA_8bit_VST-x.y.z-Windows-x64-Setup.exe`): choose VST3 / Standalone. Not code-signed yet, so SmartScreen may warn ("More info" → "Run anyway"). Uninstall from "Apps & features".
- **macOS** (`SANA_8bit_VST-x.y.z-macOS-Universal.pkg`): installs VST3 → `/Library/Audio/Plug-Ins/VST3`, AU → `/Library/Audio/Plug-Ins/Components`, Standalone → `/Applications` (selectable via "Customize"). The pkg is not signed or notarized: right-click → "Open", or allow it in System Settings → Privacy & Security → "Open Anyway". Uninstall with `sudo sh "/Library/Application Support/SANA_8bit_VST/uninstall.sh"`.

### Zip (manual)
- **Windows**: copy `SANA_8bit_VST.vst3` to `C:\Program Files\Common Files\VST3\`.
- **macOS**:
  - copy `SANA_8bit_VST.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `SANA_8bit_VST.component` to `~/Library/Audio/Plug-Ins/Components/`.
  - The binaries are not notarized. If macOS blocks them, run once:
    `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/SANA_8bit_VST.vst3 ~/Library/Audio/Plug-Ins/Components/SANA_8bit_VST.component`

`WAVE_FORM_SAMPLES/` contains sample waveform memory presets.
To uninstall a manual install, delete the copied files.

## Environment
Windows 10/11 64bit, macOS 11+ (Apple Silicon / Intel universal binary).

Tested DAWs (older versions):
* Studio One 2, 3, 4
* REAPER 5.94
* Cubase8.5, 9.5
* SONAR X2
* FL Studio 12, 20
* Live 10 Suite
* Ableton Live 9
* Waveform 8

## Build Instructions
Requirements: CMake 3.22+, Visual Studio 2022 (Windows) or Xcode (macOS), Git.

```bash
git clone --depth 1 --branch 8.0.17-security https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -A x64                                  # Windows (latest Visual Studio); macOS: cmake -B build -G Xcode
cmake --build build --config Release
```

Outputs are placed in `build/SANA_8bit_VST_artefacts/Release/{VST3,AU,Standalone}/`.
To use a JUCE checkout in another location, pass `-DJUCE_DIR=<path>`.

### Tests
Unit tests are built as the `SANA_8bit_Tests` console app (JUCE `UnitTest`):

```bash
cmake --build build --config Release --target SANA_8bit_Tests
```

Then run the produced executable (an optional argument picks a category, e.g. `DSP` or `Golden`).
`bash scripts/check.sh` (Git Bash) runs these tests, a clang warning check through WSL and the AI server tests in one go.

### CI / Release
GitHub Actions (`.github/workflows/build.yml`) is manual-dispatch only. It builds on Windows and macOS, runs the unit tests and [pluginval](https://github.com/Tracktion/pluginval) / `auval`, and uploads packaged zips.
`./release.sh v3.0.0` dispatches the workflow with a tag and creates a draft GitHub Release.

The Windows job also builds an Inno Setup installer (`installer/windows/SANA_8bit_VST.iss`; VST3 → `Common Files\VST3`, Standalone → `Program Files\SANA_8bit_VST`) and, with `validate`, runs `installer/windows/test_installer.sh` (silent install → upgrade → uninstall → VST3-only install). The installer is not code-signed yet, so Windows SmartScreen may warn on first run ("More info" → "Run anyway").

The macOS job builds an unsigned `.pkg` (`installer/macos/build_pkg.sh`, pkgbuild + productbuild) and, with `validate`, runs `installer/macos/test_pkg.sh` (the same install → upgrade → uninstall → VST3-only sequence).

CI builds with warnings as errors (`-DSANA_WARNINGS_AS_ERRORS=ON`: `/WX` on MSVC, `-Werror` on clang; both on top of `juce_recommended_warning_flags`), so keep the sources warning-free.

The legacy Projucer project (`SANA_8BIT_VST.jucer`) is kept for reference.

## Licence
[GPL3.0](./LICENSE)

The headings and the character's lines use the embedded font [DotGothic16](https://github.com/fontworks-fonts/DotGothic16) (Copyright 2020 The DotGothic16 Project Authors) and the keys and labels use [M PLUS 1p](https://github.com/coz-m/MPLUS_FONTS) (Copyright 2016 The M+ Project Authors), both licensed under the [SIL Open Font License 1.1](./Resources/fonts/OFL.txt); see `THIRD_PARTY_NOTICES.txt`, which is installed with the plug-in.

This plugin is built with [JUCE](https://juce.com) 8, whose open-source edition is licensed under AGPLv3. Combining GPLv3 code with AGPLv3 code is permitted by section 13 of both licences; the JUCE portions remain under AGPLv3.

## Author
[Masaki Mori](https://github.com/m-masaki72)

## Contributor
[COx2](https://github.com/COx2)  
[Original Repogitory:https://github.com/COx2/JUCE_JAPAN_DEMO](https://github.com/COx2/JUCE_JAPAN_DEMO)

## Technologies Used
* C++ for the language
* JUCE for the framework/library
* CMake for the build system

## 紹介ページ

- [制作物ページ（Mori Lab）](https://morilab-garage.com/projects/sana-8bit-vst/)
- [開発ブログ記事（はてなブログ）](https://mementomori7272.hatenablog.com/entry/sana_8bit_vst)
