cmake_minimum_required(VERSION 3.22)

project(SingToCC VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# JUCE 8, GPL tier (spec constraint: free/GPL-compatible stack only).
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE
)

# ARA SDK 2.2.0 (Apache-2.0, GPL-compatible). JUCE 8 does not bundle the ARA
# SDK: ARA plugin support lives in juce_audio_processors and needs the SDK
# headers through juce_set_ara_sdk_path (JUCE 8.0.9 docs/ARA.md pins 2.2.0).
# The SDK repo has no top-level CMakeLists.txt, so MakeAvailable only populates
# the source directory without configuring it as a project.
FetchContent_Declare(
    ARASDK
    GIT_REPOSITORY https://github.com/Celemony/ARA_SDK.git
    GIT_TAG        releases/2.2.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(ARASDK JUCE)

juce_set_ara_sdk_path(${arasdk_SOURCE_DIR})

# ---------------------------------------------------------------------------
# Plugin (VST3 only for v1; REAPER-only host, spec constraint)
# ---------------------------------------------------------------------------
juce_add_plugin(
    SingToCC
    COMPANY_NAME             "Sinefold"
    PLUGIN_MANUFACTURER_CODE Snf1
    PLUGIN_CODE             SgCc
    FORMATS                 VST3
    IS_ARA_EFFECT           TRUE
    PRODUCT_NAME            "SingToCC"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(SingToCC PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ARA/DocumentController.cpp
    # Pure DSP/Midi pipeline consumed by the document controller (Tasks 3-6);
    # the same sources are globbed into the console test runner.
    Source/DSP/EnvelopeFollower.cpp
    Source/DSP/DynamicsMapper.cpp
    Source/Midi/CurveToCC.cpp
    Source/Midi/MidiFileWriter.cpp
    Source/Midi/MusicalTime.cpp
    Source/Midi/PlaybackScheduler.cpp
    Source/UI/TrackTimeline.cpp
)

target_compile_definitions(SingToCC PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# ARA document archive ID (spec constraint: REAPER does not recognize the VST3
# as ARA without it). JUCE's CMake generates JucePluginARADocumentArchiveID
# from this target property, so the value is fixed here, once.
set_target_properties(SingToCC PROPERTIES
    JUCE_ARA_DOCUMENT_ARCHIVE_ID "\"com.sinefold.singtocc.v1\""
)

target_link_libraries(SingToCC
    PRIVATE
        juce::juce_audio_utils
)

# ---------------------------------------------------------------------------
# Console unit-test runner (JUCE UnitTest framework)
#
# Compiles everything under Tests/ plus the pure DSP/Midi sources, so the
# later analysis pipeline tasks are exercised without a plugin instance.
# Source/ is on the include path so tests can reach Source/ARA headers when
# Task 7 lands its header-only AnalysisCache.
# ---------------------------------------------------------------------------
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS LIST_DIRECTORIES false
    "${CMAKE_CURRENT_SOURCE_DIR}/Tests/*.cpp")

file(GLOB DSP_SOURCES CONFIGURE_DEPENDS LIST_DIRECTORIES false
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/DSP/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Midi/*.cpp")

add_executable(SingToCC_Tests
    ${TEST_SOURCES}
    ${DSP_SOURCES}
)

# Match the plan's test-runner path: build/Tests/<config>/SingToCC_Tests.exe
set_target_properties(SingToCC_Tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Tests"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/Tests/Release"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/Tests/Debug"
)

target_include_directories(SingToCC_Tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_definitions(SingToCC_Tests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(SingToCC_Tests
    PRIVATE
        juce::juce_audio_utils
)
