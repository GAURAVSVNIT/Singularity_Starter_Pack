cmake_minimum_required(VERSION 3.20)
project(starter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Programs land directly in the build folder; the $<1:> stops Visual Studio adding Release/.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>")

include(FetchContent)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
FetchContent_MakeAvailable(json)

foreach(program strategy engine bot)
  add_executable(${program} src/${program}.cpp)
  target_link_libraries(${program} PRIVATE nlohmann_json::nlohmann_json)
  if(WIN32)
    target_link_libraries(${program} PRIVATE ws2_32)
  endif()
  if(MSVC)
    target_compile_options(${program} PRIVATE /W4 /permissive- /utf-8)
  else()
    target_compile_options(${program} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endforeach()
