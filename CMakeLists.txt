cmake_minimum_required(VERSION 3.22)
project(SounDraw VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Runtime statico: il plugin non richiede il Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 9.0.7
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(SOURCES
  src/Engine.cpp
  src/PluginProcessor.cpp
  src/PluginEditor.cpp
  src/Voice.cpp
  src/Waveform.cpp)
set(MODULES juce::juce_audio_processors juce::juce_audio_formats)

juce_add_plugin(SounDraw
  PRODUCT_NAME "SounDraw"
  COMPANY_NAME "FireProj"
  PLUGIN_MANUFACTURER_CODE Fprj
  PLUGIN_CODE Sdrw
  FORMATS VST3
  VST3_CATEGORIES Fx)

target_sources(SounDraw PRIVATE
  ${SOURCES})

target_compile_definitions(SounDraw PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SounDraw
  PRIVATE ${MODULES}
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Render offline da riga di comando, stesso motore del plugin.
juce_add_console_app(soundraw-cli)
target_sources(soundraw-cli PRIVATE cli/main.cpp src/Engine.cpp src/Voice.cpp)
target_include_directories(soundraw-cli PRIVATE src)
target_compile_definitions(soundraw-cli PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(soundraw-cli PRIVATE
  juce::juce_audio_formats
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags)

# Il test compila gli stessi sorgenti del plugin, senza bisogno di un host.
enable_testing()
juce_add_console_app(soundraw-tests)
target_sources(soundraw-tests PRIVATE
  tests/plugin_test.cpp
  ${SOURCES})
target_include_directories(soundraw-tests PRIVATE src)
target_compile_definitions(soundraw-tests PRIVATE
  JucePlugin_Name="SounDraw"
  JucePlugin_VersionString="${PROJECT_VERSION}"
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0)
target_link_libraries(soundraw-tests PRIVATE
  ${MODULES}
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags)
add_test(NAME plugin COMMAND soundraw-tests)
