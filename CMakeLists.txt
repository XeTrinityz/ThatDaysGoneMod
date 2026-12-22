cmake_minimum_required(VERSION 3.28)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ThatDaysGoneMod VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(XTKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/xtkit" CACHE PATH "The xtkit checkout the mod builds on.")
if(NOT EXISTS "${XTKIT_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "xtkit isn't at ${XTKIT_DIR}. Set XTKIT_DIR.")
endif()
add_subdirectory("${XTKIT_DIR}" xtkit)

file(GLOB_RECURSE MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)

add_library(ThatDaysGoneMod MODULE ${MOD_SOURCES})
set_target_properties(ThatDaysGoneMod PROPERTIES SUFFIX ".asi")
target_include_directories(ThatDaysGoneMod PRIVATE src)
target_compile_definitions(ThatDaysGoneMod PRIVATE MOD_VERSION="${PROJECT_VERSION}")
target_compile_options(ThatDaysGoneMod PRIVATE /W4 /WX /permissive- /utf-8 /MP)
target_link_libraries(ThatDaysGoneMod PRIVATE xtkit::xtkit)

# The dev preset turns this on. A release build never has the loader.
option(MOD_HOTLOAD "Build ThatDaysGoneModDev.asi, which reloads the mod in a running game" OFF)
if(MOD_HOTLOAD)
    xtkit_hotload(ThatDaysGoneMod)
endif()
