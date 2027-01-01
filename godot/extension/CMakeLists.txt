# The game's rules as a Godot extension. It compiles the sources of shooter_core from ../../src unchanged, and adds
# what hands their state to Godot.
#
#   cmake -S godot/extension -B build/godot -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-14
#   cmake --build build/godot
cmake_minimum_required(VERSION 3.30)
project(shooter_godot LANGUAGES C CXX)
option(SPACE_SHOOTER_WERROR "Treat warnings as errors" OFF)
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>)  # as in the game's own CMakeLists.txt
else()
    set(CMAKE_CXX_STANDARD 26)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)  # stb is in Godot too
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

include(FetchContent)
set(GODOTCPP_DISABLE_EXCEPTIONS OFF CACHE BOOL "" FORCE)  # the game's sources expect them
set(GODOTCPP_TARGET template_release CACHE STRING "" FORCE)
set(GODOTCPP_API_VERSION "4.8" CACHE STRING "" FORCE)
set(GODOTCPP_BUILD_PROFILE "${CMAKE_CURRENT_SOURCE_DIR}/profile.json" CACHE PATH "" FORCE)  # only the classes used here
FetchContent_Declare(godot_cpp
    GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
    GIT_TAG        7d69bf214ce5f4bd2a75ce9047f606bdd536e679
    SYSTEM
    EXCLUDE_FROM_ALL)
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        21866938dc8288aec83f31bb02e655a0d3847cd7
    SYSTEM)
FetchContent_MakeAvailable(godot_cpp stb)

set(GAME "${CMAKE_CURRENT_SOURCE_DIR}/../..")
file(GLOB CORE CONFIGURE_DEPENDS "${GAME}/src/game/*.cpp" "${GAME}/src/audio/*.cpp" "${GAME}/src/assets/*.cpp")
add_library(stb_impl OBJECT "${GAME}/cmake/stb_impl.c")  # not ours, so not with our warnings
target_include_directories(stb_impl SYSTEM PRIVATE "${stb_SOURCE_DIR}")
# The HUD and the screens are the SDL version's own too, drawn on Godot's canvas by canvas/, which stands in for SDL.
set(SCREENS background beacons crossfire effects enemies lane menus renderer roll_call squad texture wings)
list(TRANSFORM SCREENS PREPEND "${GAME}/src/platform/")
list(TRANSFORM SCREENS APPEND ".cpp")
add_library(shooter SHARED ${CORE} ${SCREENS} canvas/canvas.cpp flight.cpp missions.cpp screens.cpp keeper.cpp sound.cpp register.cpp)
target_include_directories(shooter PRIVATE "${GAME}/src" "${CMAKE_CURRENT_SOURCE_DIR}/canvas" "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(shooter SYSTEM PRIVATE "${stb_SOURCE_DIR}")
target_link_libraries(shooter PRIVATE godot::cpp stb_impl)
include("${GAME}/cmake/Warnings.cmake")
shooter_set_warnings(shooter)
set_target_properties(shooter PROPERTIES PREFIX "" OUTPUT_NAME "shooter"
    LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_SOURCE_DIR}/../bin>"  # $<1:> so that Visual Studio adds no folder of its own
    RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_SOURCE_DIR}/../bin>")
