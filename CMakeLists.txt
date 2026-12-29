cmake_minimum_required(VERSION 3.21)
project(SounDraw VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(nlohmann_json)

if(MSVC)
  add_compile_options(/W4 /utf-8 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(soundraw_core STATIC
  core/src/Wav.cpp
  core/src/RegionFile.cpp
  core/src/Renderer.cpp)
target_include_directories(soundraw_core PUBLIC core/include)
target_link_libraries(soundraw_core PRIVATE nlohmann_json::nlohmann_json)

add_executable(soundraw-cli cli/main.cpp)
target_link_libraries(soundraw-cli PRIVATE soundraw_core)
if(MINGW)
  target_link_options(soundraw-cli PRIVATE -municode)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(soundraw-tests tests/tests.cpp)
  target_link_libraries(soundraw-tests PRIVATE soundraw_core)
  add_test(NAME core COMMAND soundraw-tests)
endif()
