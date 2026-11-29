cmake_minimum_required(VERSION 3.24)
project(DistortionOppressor VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8)
endif()
option(OPPRESSOR_BUILD_PLUGIN "Build JUCE VST3 and standalone" ON)
option(OPPRESSOR_BUILD_TESTS "Build offline DSP and plugin integration tests" ON)
if(OPPRESSOR_BUILD_PLUGIN AND MINGW)
  message(FATAL_ERROR "JUCE 8 does not support MinGW. Use scripts/windows.ps1 with Microsoft C++ Build Tools.")
endif()

# The core has no host or GUI dependency, allowing deterministic offline validation.
add_library(oppressor_dsp STATIC Source/DspEngine.cpp Source/Attunement.cpp)
target_include_directories(oppressor_dsp PUBLIC Source)
if(MSVC)
  target_compile_options(oppressor_dsp PRIVATE /W4 /permissive-)
else()
  target_compile_options(oppressor_dsp PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(OPPRESSOR_BUILD_TESTS)
  enable_testing()
  add_executable(oppressor_dsp_tests tests/DspTests.cpp)
  target_link_libraries(oppressor_dsp_tests PRIVATE oppressor_dsp)
  add_test(NAME dsp COMMAND oppressor_dsp_tests)
  add_executable(oppressor_attunement_tests tests/AttunementTests.cpp)
  target_link_libraries(oppressor_attunement_tests PRIVATE oppressor_dsp)
  add_test(NAME audio_attunement COMMAND oppressor_attunement_tests)
  add_executable(oppressor_dsp_benchmark tests/Performance.cpp)
  target_link_libraries(oppressor_dsp_benchmark PRIVATE oppressor_dsp)
endif()

if(OPPRESSOR_BUILD_PLUGIN)
  # Pin JUCE to an immutable release commit; an existing checkout can be supplied offline.
  set(JUCE_SOURCE_DIR "" CACHE PATH "Optional existing JUCE 8.0.6 checkout")
  if(JUCE_SOURCE_DIR)
    add_subdirectory("${JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE
      URL https://codeload.github.com/juce-framework/JUCE/tar.gz/51a8a6d7aeae7326956d747737ccf1575e61e209
      URL_HASH SHA256=20b740351cc030086951d87614bc08b42d072f1e4db68db1ef1d988e66dbbdbe
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(JUCE)
  endif()
  if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Distortion Oppressor requires a 64-bit Windows toolchain")
  endif()
  juce_add_binary_data(OppressorAssets SOURCES assets/UnifrakturCook-Bold.ttf)
  juce_add_plugin(DistortionOppressor
    COMPANY_NAME "pktsnffr" BUNDLE_ID "audio.pktsnffr.distortionoppressor"
    PLUGIN_MANUFACTURER_CODE Pkts PLUGIN_CODE DsOp
    PRODUCT_NAME "Distortion Oppressor"
    DESCRIPTION "Distortion and delay"
    FORMATS VST3 Standalone VST3_CATEGORIES Fx Distortion Delay
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST TRUE)
  target_sources(DistortionOppressor PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/IndustrialLook.cpp Source/AttunementView.cpp)
  target_compile_definitions(DistortionOppressor PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(DistortionOppressor PRIVATE oppressor_dsp OppressorAssets
    juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
  if(OPPRESSOR_BUILD_TESTS)
    juce_add_console_app(oppressor_plugin_tests PRODUCT_NAME "Oppressor integration tests")
    target_compile_definitions(oppressor_plugin_tests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)
    target_sources(oppressor_plugin_tests PRIVATE tests/PluginTests.cpp)
    get_target_property(juce_module_includes juce::juce_core INTERFACE_INCLUDE_DIRECTORIES)
    target_include_directories(oppressor_plugin_tests PRIVATE Source ${juce_module_includes})
    target_link_libraries(oppressor_plugin_tests PRIVATE DistortionOppressor)
    add_test(NAME plugin_state_and_audio COMMAND oppressor_plugin_tests)
  endif()
  # Use cmake --install --config Release --prefix <user-writable folder> for staging.
  install(DIRECTORY "${CMAKE_BINARY_DIR}/DistortionOppressor_artefacts/$<CONFIG>/VST3/Distortion Oppressor.vst3"
    DESTINATION . USE_SOURCE_PERMISSIONS COMPONENT plugin)
endif()
