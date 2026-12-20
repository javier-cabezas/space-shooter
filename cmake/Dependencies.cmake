include(FetchContent)

# ---------------------------------------------------------------- SDL3
if(SPACE_SHOOTER_SYSTEM_SDL)
    find_package(SDL3 3.4 REQUIRED CONFIG)
else()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.4.22
        GIT_SHALLOW    TRUE
        SYSTEM
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(SDL3)
endif()

# ---------------------------------------------------------------- stb (image loading, rect packing, png writing)
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        21866938dc8288aec83f31bb02e655a0d3847cd7
    SYSTEM)
FetchContent_MakeAvailable(stb)
add_library(stb_impl STATIC "${CMAKE_CURRENT_LIST_DIR}/stb_impl.c")
target_include_directories(stb_impl SYSTEM PUBLIC "${stb_SOURCE_DIR}")
add_library(stb::stb ALIAS stb_impl)

# ---------------------------------------------------------------- Catch2
if(SPACE_SHOOTER_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.1
        GIT_SHALLOW    TRUE
        SYSTEM
        EXCLUDE_FROM_ALL)  # keep Catch2's install rules out of the package
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")  # for include(Catch)
endif()
