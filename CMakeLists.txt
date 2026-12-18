cmake_minimum_required(VERSION 3.22)

project(SANA_8bit_VST VERSION 3.0.0)

# C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 警告をエラー扱いにする（CI は ON。ローカルは既定 OFF で -DSANA_WARNINGS_AS_ERRORS=ON で確認できる）
option(SANA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
function(sana_target_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)  # ソースに日本語コメントがあるため
    endif()
    if(SANA_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/WX,-Werror>)
    endif()
endfunction()

# macOS Universal Binary support
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures for macOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS deployment version")
endif()

# JUCE path - can be overridden via -DJUCE_DIR=<path>
if(NOT DEFINED JUCE_DIR)
    set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()

# Add JUCE
add_subdirectory(${JUCE_DIR} JUCE)

# Plugin sources
set(PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/EditorGUI.cpp
    Source/PresetLibrary.cpp
    Source/PresetLibrary.h
    Source/AiClient.cpp
    Source/AiClient.h
    Source/AiSignature.cpp
    Source/AiSignature.h
    Source/AiPrompt.cpp
    Source/AiPrompt.h
    Source/AiSession.cpp
    Source/AiSession.h
    Source/EditorGUI.h
    Source/BaseAudioProcessor.cpp
    Source/BaseAudioProcessor.h
    Source/DSP/AmpEnvelope.cpp
    Source/DSP/AmpEnvelope.h
    Source/DSP/Chorus.cpp
    Source/DSP/Chorus.h
    Source/DSP/Circuit.cpp
    Source/DSP/Circuit.h
    Source/DSP/ReverbFx.cpp
    Source/DSP/ReverbFx.h
    Source/DSP/LegacyConversion.cpp
    Source/DSP/LegacyConversion.h
    Source/DSP/FactoryPresets.cpp
    Source/DSP/FactoryPresets.h
    Source/DSP/DspUtils.h
    Source/DSP/MIDIEcho.h
    Source/DSP/SimpleSound.cpp
    Source/DSP/SimpleSound.h
    Source/DSP/SimpleVoice.cpp
    Source/DSP/SimpleVoice.h
    Source/DSP/SimpleSteps.cpp
    Source/DSP/SimpleSteps.h
    Source/DSP/StateVariableFilter.h
    Source/DSP/StepEdit.cpp
    Source/DSP/StepEdit.h
    Source/DSP/StepTable.h
    Source/DSP/StepTableState.cpp
    Source/DSP/StepTableState.h
    Source/DSP/Handoff.h
    Source/DSP/PatchState.cpp
    Source/DSP/PatchState.h
    Source/DSP/PlayMonitor.h
    Source/DSP/CharacterVoice.h
    Source/DSP/ClickSound.h
    Source/DSP/ChannelVolume.h
    Source/DSP/PresetFormat.cpp
    Source/DSP/PresetFormat.h
    Source/DSP/SynthParameters.cpp
    Source/DSP/SynthParameters.h
    Source/DSP/Waveforms.cpp
    Source/DSP/VoiceEngine.h
    Source/DSP/WavePalette.cpp
    Source/DSP/WavePalette.h
    Source/DSP/Waveforms.h
    Source/GUI/ComponentUtil.hpp
    Source/GUI/EditorSettings.cpp
    Source/GUI/EditorSettings.h
    Source/GUI/Pages.cpp
    Source/GUI/FlowMap.cpp
    Source/GUI/FlowMap.h
    Source/GUI/Help.cpp
    Source/GUI/Help.h
    Source/GUI/StepBars.cpp
    Source/GUI/StepBars.h
    Source/GUI/TileStrip.cpp
    Source/GUI/TileStrip.h
    Source/GUI/Pages.h
    Source/GUI/PresetBar.cpp
    Source/GUI/PresetBar.h
    Source/GUI/AiBar.cpp
    Source/GUI/AiBar.h
    Source/GUI/Character.cpp
    Source/GUI/Character.h
    Source/GUI/ParametersComponent.cpp
    Source/GUI/ParametersComponent.h
    Source/GUI/ScopeComponent.hpp
    Source/GUI/Console.cpp
    Source/GUI/Console.h
    Source/GUI/Theme.cpp
    Source/GUI/Theme.h
)

# プラグインとテストで共通に使う JUCE モジュール（依存モジュールは JUCE が自動で追加する）
set(SANA_JUCE_MODULES
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# Create the audio plugin target
# !!! 互換性のため変更禁止 !!!
# PLUGIN_MANUFACTURER_CODE / PLUGIN_CODE / PRODUCT_NAME / PLUGIN_NAME / BUNDLE_ID / AU_EXPORT_PREFIX は
# 配布済み v2.00（Projucer 版: JuceLibraryCode/JucePluginDefines.h, PreBuilds の AU Info.plist）と同一。
# 変えると VST3/AU のプラグインIDが変わり、既存のDAWプロジェクトから読み込めなくなる。
juce_add_plugin(SANA_8bit_VST
    COMPANY_NAME "MasakiMori"
    BUNDLE_ID "com.MasakiMori.SANA"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Manu
    PLUGIN_CODE J6lc
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Instrument
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    AU_EXPORT_PREFIX SANA_8bit_VSTAU
    PRODUCT_NAME "SANA_8bit_VST"
    PLUGIN_NAME "SANA_8bit_VST"
    DESCRIPTION "SANA_8bit_VST"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon/sana_icon.png"
)

# Generate JuceHeader.h for legacy compatibility
juce_generate_juce_header(SANA_8bit_VST)

# 埋め込みのデータ（キャラクターのセリフ、見出し・数値のドット絵フォント DotGothic16、筐体と本文の字 M PLUS 1p。どちらも SIL OFL 1.1）。BinaryData.h / namespace BinaryData
juce_add_binary_data(SANA_8bit_BinaryData SOURCES Resources/character/lines.json Resources/fonts/DotGothic16-Regular.ttf
    Resources/fonts/MPLUS1p-Medium.ttf Resources/fonts/MPLUS1p-Bold.ttf)

# Disable Unity Build to avoid include order issues
set_target_properties(SANA_8bit_VST PROPERTIES UNITY_BUILD OFF)

# Add source files to target
target_sources(SANA_8bit_VST PRIVATE ${PLUGIN_SOURCES})

# Include directories
target_include_directories(SANA_8bit_VST PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/DSP
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI
    ${CMAKE_BINARY_DIR}/SANA_8bit_VST_artefacts/JuceLibraryCode
)

# Preprocessor definitions
target_compile_definitions(SANA_8bit_VST PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# AI サーバーへの署名の合言葉（Source/AiSignature.h、docs/RELEASE_V3.md）。
# 公開リポジトリなのでソースには書かず、configure のときに環境変数 SANA_APP_SECRET から入れる（キャッシュには残さない）。
# テストのターゲットには入れない（テストは決まった合言葉で確かめる）
set(SANA_APP_SECRET "$ENV{SANA_APP_SECRET}")
if(SANA_APP_SECRET)
    if(NOT SANA_APP_SECRET MATCHES "^[0-9a-f]+$")
        message(FATAL_ERROR "SANA_APP_SECRET must be lowercase hex")
    endif()
    target_compile_definitions(SANA_8bit_VST PRIVATE SANA_APP_SECRET="${SANA_APP_SECRET}")
    message(STATUS "AI request signing: on")
else()
    message(STATUS "AI request signing: off (SANA_APP_SECRET is not set)")
endif()

sana_target_warnings(SANA_8bit_VST)

# Link JUCE modules
target_link_libraries(SANA_8bit_VST
    PRIVATE
        juce::juce_audio_plugin_client
        SANA_8bit_BinaryData
        ${SANA_JUCE_MODULES}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ------------------------------------------------------------------------------
# Unit tests (juce::UnitTest のコンソールアプリ)
#   cmake --build build --config Release --target SANA_8bit_Tests
#   build/SANA_8bit_Tests_artefacts/Release/SANA_8bit_Tests(.exe)   ※失敗時は終了コード 1
# ------------------------------------------------------------------------------
option(SANA_BUILD_TESTS "Build the SANA_8bit_Tests unit test console app" ON)

if(SANA_BUILD_TESTS)
    juce_add_console_app(SANA_8bit_Tests PRODUCT_NAME "SANA_8bit_Tests")
    juce_generate_juce_header(SANA_8bit_Tests)
    set_target_properties(SANA_8bit_Tests PROPERTIES UNITY_BUILD OFF)

    target_sources(SANA_8bit_Tests PRIVATE
        ${PLUGIN_SOURCES}
        Tests/TestMain.cpp
        Tests/TestHelpers.h
        Tests/WaveformsTests.cpp
        Tests/EnvelopeTests.cpp
        Tests/EchoBufferTests.cpp
        Tests/FilterTests.cpp
        Tests/StepTableTests.cpp
        Tests/StateVariableFilterTests.cpp
        Tests/StepTableStateTests.cpp
        Tests/PatchStateTests.cpp
        Tests/LayerTests.cpp
        Tests/CircuitTests.cpp
        Tests/ChorusTests.cpp
        Tests/ReverbTests.cpp
        Tests/PerformanceTests.cpp
        Tests/LegacyConversionTests.cpp
        Tests/ParameterStateTests.cpp
        Tests/GuiLogicTests.cpp
        Tests/EditorSettingsTests.cpp
        Tests/PagesTests.cpp
        Tests/PresetFormatTests.cpp
        Tests/AiPatchTests.cpp
        Tests/AiSessionTests.cpp
        Tests/AiClientTests.cpp
        Tests/CharacterTests.cpp
        Tests/StepEditTests.cpp
        Tests/TileTests.cpp
        Tests/SimpleTests.cpp
        Tests/ProcessorTests.cpp
        Tests/GoldenRenderTests.cpp
        Tests/DemoVideo.cpp
    )

    target_include_directories(SANA_8bit_Tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Source
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/DSP
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI
        ${CMAKE_CURRENT_SOURCE_DIR}/Tests
    )

    # プラグインのソースをそのままリンクするため、プラグイン側で JUCE が定義するマクロを補う
    target_compile_definitions(SANA_8bit_Tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_Name="SANA_8bit_VST"
        JucePlugin_IsSynth=1
        JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0
        JucePlugin_VersionString="${PROJECT_VERSION}"
        SANA_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Tests"
        JUCE_MODAL_LOOPS_PERMITTED=1  # 紹介動画（Tests/DemoVideo.cpp）で画面のタイマーを回す
    )

    sana_target_warnings(SANA_8bit_Tests)

    target_link_libraries(SANA_8bit_Tests
        PRIVATE
            SANA_8bit_BinaryData
            ${SANA_JUCE_MODULES}
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endif()
