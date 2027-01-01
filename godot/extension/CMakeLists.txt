# The game's rules as a Godot extension. It compiles the sources of shooter_core from ../../src unchanged, and adds
# what hands their state to Godot.
#
#   cmake -S godot/extension -B build/godot -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-14
#   cmake --build build/godot
cmake_minimum_required(VERSION 3.30)
project(shooter_godot LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

include(FetchContent)
set(GODOTCPP_TARGET template_release CACHE STRING "" FORCE)
set(GODOTCPP_API_VERSION "4.8" CACHE STRING "" FORCE)
set(GODOTCPP_BUILD_PROFILE "${CMAKE_CURRENT_SOURCE_DIR}/profile.json" CACHE PATH "" FORCE)  # only the classes used here
FetchContent_Declare(godot_cpp
    GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
    GIT_TAG        7d69bf2
    SYSTEM
    EXCLUDE_FROM_ALL)
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        21866938dc8288aec83f31bb02e655a0d3847cd7
    SYSTEM)
FetchContent_MakeAvailable(godot_cpp stb)

set(GAME "${CMAKE_CURRENT_SOURCE_DIR}/../..")
file(GLOB CORE CONFIGURE_DEPENDS "${GAME}/src/game/*.cpp" "${GAME}/src/audio/*.cpp" "${GAME}/src/assets/*.cpp")
add_library(shooter SHARED ${CORE} "${GAME}/cmake/stb_impl.c" flight.cpp hud.cpp sound.cpp register.cpp)
target_include_directories(shooter PRIVATE "${GAME}/src")
target_include_directories(shooter SYSTEM PRIVATE "${stb_SOURCE_DIR}")
target_link_libraries(shooter PRIVATE godot::cpp)
if(NOT MSVC)
    target_compile_options(shooter PRIVATE -Wall -Wextra)
endif()
if(MINGW)
    target_link_options(shooter PRIVATE -static)  # nothing to install beside the game
    # godot-cpp has the linker drop what nothing refers to. That would drop what registers its classes too, which then are
    # not found when the game runs. As a library, this comes after that option and wins.
    target_link_libraries(shooter PRIVATE -Wl,--no-gc-sections)
endif()
set_target_properties(shooter PROPERTIES PREFIX "" OUTPUT_NAME "shooter"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin")
