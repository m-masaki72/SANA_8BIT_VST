# CLAUDE.md

応答は日本語（本文は英語でも）。破ると壊れる約束は末尾の「設計上の約束」。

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

Routine work is scripted (Git Bash; use these instead of retyping the steps; table in `docs/RELEASE_V3.md`): `scripts/build.sh [targets]` (local build, embeds the signing secret from `server/.dev.vars` if present), `scripts/test.sh [category] [--shots dir]` (tests only, prints failures and totals; `--shots` writes GUI PNGs), `scripts/standalone.sh [--no-build]` (close, rebuild and reopen the Standalone; an open exe fails the link with LNK1104), `scripts/check.sh [category]` (C++ tests + clang via WSL + server tests, run before committing), `scripts/ci.sh [ref] [--installer]` (dispatch CI and wait for the result), `server/publish.sh [--no-secrets]` (server tests → sync `ANTHROPIC_API_KEY` / `SANA_APP_SECRET` from `server/.dev.vars` to Cloudflare and GitHub → deploy), `server/eval.sh` (AI eval, costs money), `scripts/demo_video.sh [ja|en]` (~1 min intro video: `scripts/demo/narration.py` makes subtitles + narration per scene (ja voice VOICEVOX:四国めたん, engine started if needed; the credit must stay in the video and on the page) → the `Demo` test category (`Tests/DemoVideo.cpp`) records frames + audio of the real editor and a timeline of scenes / focus / highlight rects, with a real AI answer cached in `build/demo/answer_<lang>.json` → `scripts/demo/compose.py` zooms, highlights, subtitles and mixes → `site/media/demo_<lang>.mp4` + poster; check frames `build/demo/chk_<lang>_*.png`), `scripts/screenshots.sh` (retake README + page screenshots), `scripts/update.sh golden|schema|icon` (regenerate reference data and show the diff), `scripts/pages.sh` (publish the distribution page `site/`, ja/en, to the gh-pages branch with plain commits → https://m-masaki72.github.io/SANA_8BIT_VST/). Secrets live only in `server/.dev.vars` (gitignored); never print them.

- Source files are listed explicitly in `PLUGIN_SOURCES` in `CMakeLists.txt` — add new files there (and to the `.jucer` if keeping Projucer builds working).
- Unity build is disabled due to include-order issues; MSVC needs `/utf-8` because sources contain Japanese comments.
- CI (`.github/workflows/build.yml`) is `workflow_dispatch` only: `gh workflow run build.yml` (inputs `build_windows`, `build_macos`, `validate` = unit tests + pluginval/auval, `build_installer`, `release_tag` = draft GitHub Release). `./release.sh vX.Y.Z [ref] [--check] [--publish] [--prerelease]` wraps the release dispatch (with installers, verifies the 4 assets; `--publish` makes the draft public); the draft body is `docs/release_notes/<tag>.md` if present (plus generated notes). V3 publish checklist (merge → deploy server → `AiClient::ENDPOINT` → release): `docs/RELEASE_V3.md`. V3 plan: `docs/V3_AI_PRESET_PLAN.md`.
- Installers: `installer/windows/` (Inno Setup `.iss` + `test_installer.sh`), `installer/macos/` (unsigned pkg: `build_pkg.sh`, `distribution.xml`, `test_pkg.sh`, bundled `uninstall.sh`). Version comes from `project(... VERSION)` in `CMakeLists.txt`.
- CI builds with `-DSANA_WARNINGS_AS_ERRORS=ON` (`/WX` / `-Werror` on top of `juce_recommended_warning_flags`): keep MSVC and clang warning-free. Use `juce::exactlyEqual` for intentional float `==`, explicit casts for int↔float, `override` on destructors, no `;` after member function bodies. Clang can be checked locally from WSL with `clang++ -fsyntax-only` and the same flags.
- No linters. Tests: `Tests/` holds a juce::UnitTest console app `SANA_8bit_Tests` (CMake option `SANA_BUILD_TESTS`, default ON; test files are CMake-only, not in the `.jucer`).
  - Build & run: `cmake --build build --config Release --target SANA_8bit_Tests && build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests.exe` (optional arg = category: `DSP` / `Parameters` / `GUI` / `Processor` / `Golden` / `Performance`; exit code 1 on any failure).
  - `Golden` (`Tests/GoldenRenderTests.cpp`) renders the 80 factory presets + echo with fixed MIDI and compares 10ms RMS / zero crossings with `Tests/golden/*.txt` (zero crossings only on Windows, where the goldens are made: macOS libm shifts the phase; presets with random noise, NoiseWhite / NoiseRough, compare only 100ms RMS averages within 25%). After an intended sound change, regenerate with `SANA_UPDATE_GOLDEN=1` and review the diff.
  - `Tests/TestHelpers.h` has `ProcessorFixture` (renders the real `PluginProcessor` with MIDI at absolute sample positions) and param helpers by ID.
- Plugin identity in `juce_add_plugin` (PLUGIN_MANUFACTURER_CODE `Manu`, PLUGIN_CODE `J6lc`, PRODUCT_NAME `SANA_8bit_VST`) matches the released v2.00 — never change it, or hosts lose saved projects. State XML carries `version="3"`; keep `SynthParameters.cpp` v1/v2 loading paths working.

### Projucer (legacy)
`SANA_8BIT_VST.jucer` → "Save Project and Open in IDE" → build `Release - x64` / `Release - Win32` (VS) or Release (Xcode). Expects JUCE modules at `C:\Users\memen\Desktop\JUCE\modules` and the Steinberg VST SDK for VST2. `JuceLibraryCode/` is Projucer-generated; CMake generates its own `JuceHeader.h`.

## 設計上の約束（構成の説明はコードが正。ここには破ると壊れることだけを書く）

- ファクトリープリセット（`Source/DSP/FactoryPresets.cpp`）は program 番号が保存されるので末尾に足すだけ。JSON は 15KB 未満の raw string に分ける（MSVC C2026）。ロードで voicing mode・portamento time・pitch standard・bend range は変えない
- ユーザープリセットと AI の差分は `PresetFormat` の同じ形式。`schema/*.json` と `schema/system_prompt.txt` はキー表と `AiPrompt::systemPrompt` から生成する。ずれると `AiPatchTests` が落ちるので `SANA_UPDATE_SCHEMA=1` で作り直してコミットする
- ホストは `get/setStateInformation`・`setCurrentProgram` をどのスレッドからでも呼ぶ。patch tree・Undo・`cleanJson` はメッセージスレッド専用。保存は `Patch::State::published()` を読み、別スレッドのロードは `publishDirect` → `handleAsyncUpdate` で commit する。`presetName` / `presetFile` は `presetLock` の内側
- オーディオスレッドはロックを取らない。パッチは `DSP/Handoff.h` 経由、`PlayMonitor`・`CharacterVoice`・`ClickSound` は atomic を書くだけ
- AI の試聴（`Patch::State::preview`）は Undo 履歴もホスト通知も残さない。apply はスナップショットに戻してから適用し直す（Undo で元の音に戻るように）
- サーバーの URL は `AiClient::ENDPOINT` の1か所だけ。署名の秘密は configure 時の環境変数 `SANA_APP_SECRET` から入れ、ソースに書かない（tests ターゲットには渡さない）。署名の作り方は `server/src/signature.ts` とそろえる
- システムプロンプトを変えたら `bash server/eval.sh` を回す（課金あり）
- UI の文言は `L("ja","en")`。色は `sana_gui::colourOf(component, id)` で引き、直書きしない。新しい色 ID は全テーマに値が要る（`GuiLogicTests`）。色をキャッシュする部品は `lookAndFeelChanged` で取り直す
- ホストのパラメータは、必ずどこか1か所の画面（`Places`）に属する（`PagesTests`）
- 拡大率・テーマ・キーボード・キャラの声・AI All は、ユーザーごとの `EditorSettings`（`editor.xml`）に置く。プラグインの state には入れない
- キャラの声とクリック音は Standalone だけ（テストと DAW では鳴らない）。アプリのアイコンは `CharacterTests` が描く（`SANA_UPDATE_ICON=1` で作り直す）
- CMake は VST3・AU（macOS）・Standalone。VST2 は Projucer だけ

## やりとり

- 応答は日本語（このファイルが英語でも）。ペルソナはホームの CLAUDE.md に従う
- このリポジトリは public。メモ・コミット・Issue には、誰に見られてもよい内容だけを書く
