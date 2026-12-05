SANA 8BIT VST
====

Overview  
This is Simple VSTi Synthesizer for chiptune.

![screenshot](./ScreenShot/SANA_Screen_Shot.jpg)

## Description
"SANA 8BIT VST" is a chiptune synthesizer plugin built with the [JUCE](https://juce.com/) framework.
It has an oscillator (NES-style square/triangle/noise, pure and quantized waveforms), ADSR envelope, pitch sweep, vibrato, echo, a 16-step wave pattern sequencer and a wave scope.
You can also draw your own waveform on the WAVEFORM MEMORY component (32 samples).

Plugin formats: VST3 (Windows / macOS), AU (macOS), Standalone application.

> Note: VST2 (`.dll` / `.vst`) and 32-bit builds were provided up to v2.00 and are no longer built.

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

Then run the produced executable.

### CI / Release
GitHub Actions (`.github/workflows/build.yml`) is manual-dispatch only. It builds on Windows and macOS, runs the unit tests and [pluginval](https://github.com/Tracktion/pluginval) / `auval`, and uploads packaged zips.
`./release.sh v2.1.0` dispatches the workflow with a tag and creates a draft GitHub Release.

The Windows job also builds an Inno Setup installer (`installer/windows/SANA_8bit_VST.iss`; VST3 → `Common Files\VST3`, Standalone → `Program Files\SANA_8bit_VST`) and, with `validate`, runs `installer/windows/test_installer.sh` (silent install → upgrade → uninstall → VST3-only install). The installer is not code-signed yet, so Windows SmartScreen may warn on first run ("More info" → "Run anyway").

The macOS job builds an unsigned `.pkg` (`installer/macos/build_pkg.sh`, pkgbuild + productbuild) and, with `validate`, runs `installer/macos/test_pkg.sh` (the same install → upgrade → uninstall → VST3-only sequence).

CI builds with warnings as errors (`-DSANA_WARNINGS_AS_ERRORS=ON`: `/WX` on MSVC, `-Werror` on clang; both on top of `juce_recommended_warning_flags`), so keep the sources warning-free.

The legacy Projucer project (`SANA_8BIT_VST.jucer`) is kept for reference.

## Licence
[GPL3.0](./LICENSE)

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
