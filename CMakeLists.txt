# SYSTEMFEHLER — the plugin (VST3, AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DSYSTEMFEHLER_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: the MSVC runtime built in (no MSVCP140.dll needed)
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the release's own number (VERSION), also the one the DAW shows
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PLUGIN_VERSION LIMIT_COUNT 1)
string(STRIP "${PLUGIN_VERSION}" PLUGIN_VERSION)
project(SYSTEMFEHLER VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SYSTEMFEHLER_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(SYSTEMFEHLER_JUCE_DIR)
    add_subdirectory(${SYSTEMFEHLER_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(SYSTEMFEHLER_FORMATS VST3 Standalone)
if(SYSTEMFEHLER_LOCAL_TEST)
    set(SYSTEMFEHLER_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND SYSTEMFEHLER_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND SYSTEMFEHLER_FORMATS LV2)
endif()

juce_add_plugin(Systemfehler
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "SYSTEMFEHLER"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.systemfehler"
    LV2URI "https://github.com/swtdr34mz-afk/SYSTEMFEHLER"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Syfe
    FORMATS ${SYSTEMFEHLER_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "SYSTEMFEHLER uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(SystemfehlerData SOURCES
    fonts/SairaSemiCondensed-Medium.ttf
    fonts/SairaSemiCondensed-SemiBold.ttf
    fonts/Michroma-Regular.ttf
    fonts/ShareTechMono-Regular.ttf
    res/parts/knob0_0.png
    res/parts/knob0_1.png
    res/parts/knob1_0.png
    res/parts/knob1_1.png
    res/parts/knob2_0.png
    res/parts/knob2_1.png
    res/parts/knob3_0.png
    res/parts/knob3_1.png
    res/parts/enc_0.png
    res/parts/enc_1.png
    res/parts/cap0_0.png
    res/parts/cap0_1.png
    res/parts/cap1_0.png
    res/parts/cap1_1.png
    res/parts/slot.png
    res/parts/led0.png
    res/parts/led1.png
    res/parts/key0.png
    res/parts/key1.png
    res/parts/err0.png
    res/parts/err1.png
    res/swtdr34mz-tag.png)

set(VS_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp src/ui/Look.cpp dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp)
target_sources(Systemfehler PRIVATE ${VS_SOURCES})
target_include_directories(Systemfehler PRIVATE dsp src common)
target_compile_definitions(Systemfehler PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Systemfehler PRIVATE
    SystemfehlerData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# the engine's tests (no JUCE): ctest, or build/systemfehler_engine_tests
enable_testing()
add_executable(systemfehler_engine_tests tests/engine_tests.cpp dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp)
target_include_directories(systemfehler_engine_tests PRIVATE dsp common)
add_test(NAME engine COMMAND systemfehler_engine_tests)

# the editor's picture without a window (tools/snapshot.cpp): -DSYSTEMFEHLER_SNAPSHOT=ON
option(SYSTEMFEHLER_PTEST "build the program tests" OFF)
if(SYSTEMFEHLER_PTEST)
    juce_add_console_app(SystemfehlerProgramTests PRODUCT_NAME "SystemfehlerProgramTests")
    target_sources(SystemfehlerProgramTests PRIVATE tests/program_tests.cpp ${VS_SOURCES})
    target_include_directories(SystemfehlerProgramTests PRIVATE dsp src common)
    target_compile_definitions(SystemfehlerProgramTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(SystemfehlerProgramTests PRIVATE SystemfehlerData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
option(SYSTEMFEHLER_SNAPSHOT "build SystemfehlerShot" OFF)
if(SYSTEMFEHLER_SNAPSHOT)
    juce_add_console_app(SystemfehlerShot PRODUCT_NAME "SystemfehlerShot")
    target_sources(SystemfehlerShot PRIVATE tools/snapshot.cpp ${VS_SOURCES})
    target_include_directories(SystemfehlerShot PRIVATE dsp src common)
    target_compile_definitions(SystemfehlerShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(SystemfehlerShot PRIVATE SystemfehlerData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# the plugin standard, measured (common/tools): -DSWTD_STANDARD=ON
include(${CMAKE_CURRENT_SOURCE_DIR}/common/tools/standard.cmake)
