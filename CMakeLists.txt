cmake_minimum_required(VERSION 3.22)
project(BlackSky VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz)
FetchContent_MakeAvailable(JUCE)

# ---------- BlackSky Piano: VST3 + Standalone (+ AU en Mac) ----------
set(BLACKSKY_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND BLACKSKY_FORMATS AU)
endif()

juce_add_plugin(BlackSkyPiano
  COMPANY_NAME "BlackSky"
  BUNDLE_ID com.blacksky.piano
  PLUGIN_MANUFACTURER_CODE BlSk
  PLUGIN_CODE BkPi
  FORMATS ${BLACKSKY_FORMATS}
  PRODUCT_NAME "BlackSky Piano"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(BlackSkyPiano)
target_sources(BlackSkyPiano PRIVATE
  Source/PluginProcessor.cpp)

target_compile_definitions(BlackSkyPiano PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BlackSkyPiano PRIVATE
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags)

# ---------- BlackSky Sample: herramienta standalone ----------
juce_add_gui_app(BlackSkySample
  PRODUCT_NAME "BlackSky Sample"
  BUNDLE_ID com.blacksky.sample
  COMPANY_NAME "BlackSky")

juce_generate_juce_header(BlackSkySample)
target_sources(BlackSkySample PRIVATE Source/SampleToolMain.cpp)
target_compile_definitions(BlackSkySample PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(BlackSkySample PRIVATE
  juce::juce_audio_utils
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags)

# ---------- Pruebas / generador de ejemplo ----------
juce_add_console_app(BlackSkyTests PRODUCT_NAME "BlackSkyTests")
juce_generate_juce_header(BlackSkyTests)
target_sources(BlackSkyTests PRIVATE Tests/TestMain.cpp)
target_compile_definitions(BlackSkyTests PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_include_directories(BlackSkyTests PRIVATE Source)
target_link_libraries(BlackSkyTests PRIVATE
  juce::juce_audio_formats
  juce::juce_recommended_config_flags)

enable_testing()
add_test(NAME blacksky_roundtrip COMMAND BlackSkyTests)
