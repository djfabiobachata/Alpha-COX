cmake_minimum_required(VERSION 3.22)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" ALPHA_COX_VERSION LIMIT_COUNT 1)
string(STRIP "${ALPHA_COX_VERSION}" ALPHA_COX_VERSION)

# macOS: compatible with macOS 10.13+ (CI builds universal arm64 + x86_64)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# Windows: static runtime -> no Visual C++ Redistributable needed
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(AlphaCOX VERSION ${ALPHA_COX_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.12
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(ALPHA_FORMATS VST3 AU Standalone)
else()
    set(ALPHA_FORMATS VST3 Standalone)
endif()

juce_add_plugin(AlphaCOX
    COMPANY_NAME                "Alpha Plugins"
    COMPANY_WEBSITE             "https://github.com/djfabiobachata/Alpha-COX"
    BUNDLE_ID                   "com.alphaplugins.alphacox"
    PRODUCT_NAME                "Alpha COX"
    VERSION                     ${ALPHA_COX_VERSION}
    PLUGIN_MANUFACTURER_CODE    Alph
    PLUGIN_CODE                 AlCx
    FORMATS                     ${ALPHA_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Dynamics
    AU_MAIN_TYPE                kAudioUnitType_Effect
    AU_SANDBOX_SAFE             TRUE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "Alpha COX Standalone uses the audio input to process it in real time."
)

target_sources(AlphaCOX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/gui/AlphaLookAndFeel.cpp
    Source/gui/Widgets.cpp
)

target_compile_definitions(AlphaCOX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0
)

target_link_libraries(AlphaCOX
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# DSP engine tests (no JUCE dependency)
option(ALPHA_COX_BUILD_TESTS "Build DSP unit tests" ON)
if(ALPHA_COX_BUILD_TESTS)
    enable_testing()
    add_executable(AlphaCOXTests tests/DspTests.cpp)
    target_include_directories(AlphaCOXTests PRIVATE Source)
    add_test(NAME AlphaCOXDspTests COMMAND AlphaCOXTests)

    # Full plug-in: must recover from NaN / Inf instead of staying silent
    juce_add_console_app(AlphaCOXProcessorTests PRODUCT_NAME "AlphaCOXProcessorTests")
    target_sources(AlphaCOXProcessorTests PRIVATE
        tests/ProcessorSafetyTest.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/gui/AlphaLookAndFeel.cpp
        Source/gui/Widgets.cpp)
    target_include_directories(AlphaCOXProcessorTests PRIVATE Source tests)
    target_compile_definitions(AlphaCOXProcessorTests PRIVATE
        JucePlugin_Name="Alpha COX" JucePlugin_VersionString="test" ALPHA_TEST_BUILD=1
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_REPORT_APP_USAGE=0)
    target_link_libraries(AlphaCOXProcessorTests PRIVATE
        juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    add_test(NAME AlphaCOXProcessorSafety COMMAND AlphaCOXProcessorTests)
endif()
