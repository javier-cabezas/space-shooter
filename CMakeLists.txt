cmake_minimum_required(VERSION 3.30)

project(space_shooter
    VERSION 0.1.0
    DESCRIPTION "An original vertical space shoot 'em up"
    LANGUAGES C CXX)

if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    # CMake has no CXX26 mapping for cl or clang-cl yet; /std:c++latest is their C++26 mode.
    # Leave CMAKE_CXX_STANDARD unset so CMake adds no competing /std flag.
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/std:c++latest>)
else()
    set(CMAKE_CXX_STANDARD 26)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SPACE_SHOOTER_WERROR "Treat warnings as errors" OFF)
option(SPACE_SHOOTER_BUILD_TESTS "Build the unit tests" ON)
option(SPACE_SHOOTER_SANITIZE "Build with address and undefined-behaviour sanitizers (GCC/Clang)" OFF)
option(SPACE_SHOOTER_SYSTEM_SDL "Use an installed SDL3 instead of fetching it" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Dependencies)
include(Warnings)

# ---------------------------------------------------------------- core library (no SDL)
add_library(shooter_core STATIC
    src/assets/atlas_manifest.cpp
    src/assets/atlas_packer.cpp
    src/assets/model_sheets.cpp
    src/game/background.cpp
    src/game/player.cpp
    src/game/world.cpp
    src/game/world_boss.cpp
    src/game/world_lane.cpp
    src/game/world_crossfire.cpp
    src/game/world_roll_call.cpp
    src/game/world_wings.cpp
    src/game/world_beacons.cpp
    src/game/world_chase.cpp
    src/game/world_relay.cpp
    src/game/world_convoy.cpp
    src/game/world_quiet.cpp
    src/game/world_tow.cpp
    src/game/world_squad.cpp
    src/game/lane.cpp
    src/game/boss.cpp
    src/game/combat.cpp
    src/game/effects.cpp
    src/game/game.cpp
    src/game/demo_pilot.cpp
    src/game/waves.cpp
    src/game/mission.cpp
    src/game/progress.cpp
    src/game/attempts.cpp
    src/game/story.cpp
    src/game/settings.cpp
    src/game/sound.cpp
    src/audio/mixer.cpp
    src/audio/music.cpp
    src/audio/vorbis.cpp
    src/game/hangar.cpp
    src/game/parts.cpp
    src/game/skills.cpp
    src/game/pilot.cpp
    src/game/saves.cpp
)
target_include_directories(shooter_core PUBLIC src)
target_link_libraries(shooter_core PUBLIC stb::stb)
shooter_set_warnings(shooter_core)

# ---------------------------------------------------------------- game executable
add_executable(space_shooter
    src/main.cpp
    src/platform/app.cpp
    src/platform/audio.cpp
    src/platform/input.cpp
    src/platform/texture.cpp
    src/platform/tow.cpp
    src/platform/convoy.cpp
    src/platform/quiet.cpp
    src/platform/relay.cpp
    src/platform/renderer.cpp
    src/platform/background.cpp
    src/platform/enemies.cpp
    src/platform/lane.cpp
    src/platform/crossfire.cpp
    src/platform/roll_call.cpp
    src/platform/wings.cpp
    src/platform/beacons.cpp
    src/platform/chase.cpp
    src/platform/squad.cpp
    src/platform/effects.cpp
    src/platform/menus.cpp
)
target_link_libraries(space_shooter PRIVATE shooter_core SDL3::SDL3 stb::stb)
target_compile_definitions(space_shooter PRIVATE
    "$<$<COMPILE_LANGUAGE:C,CXX>:SPACE_SHOOTER_VERSION=\"${PROJECT_VERSION}\">")
if(WIN32)
    set(SPACE_SHOOTER_ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/assets/baked/icon.ico")
    set(SPACE_SHOOTER_RC "${CMAKE_CURRENT_BINARY_DIR}/generated/space_shooter.rc")
    configure_file(src/platform/space_shooter.rc.in "${SPACE_SHOOTER_RC}" @ONLY)
    set_source_files_properties("${SPACE_SHOOTER_RC}" PROPERTIES
        OBJECT_DEPENDS "${SPACE_SHOOTER_ICON_ICO}")
    target_sources(space_shooter PRIVATE "${SPACE_SHOOTER_RC}")
endif()
shooter_set_warnings(space_shooter)
set_target_properties(space_shooter PROPERTIES
    OUTPUT_NAME "space-shooter"
    WIN32_EXECUTABLE TRUE)  # no console window for the game; errors go to SDL_Log/debugger

# Mirror baked assets next to the executable so it runs from the build tree.
# Runs on every build (cheap) and drops files that were removed from the source.
add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:space_shooter>/assets/baked"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/baked"
            "$<TARGET_FILE_DIR:space_shooter>/assets/baked"
    VERBATIM)
add_dependencies(space_shooter copy_assets)

# ---------------------------------------------------------------- tools
add_executable(atlas_baker tools/atlas_baker/main.cpp)
if(WIN32)
    target_sources(atlas_baker PRIVATE tools/atlas_baker/utf8.manifest)  # UTF-8 argv
endif()
target_link_libraries(atlas_baker PRIVATE shooter_core)
shooter_set_warnings(atlas_baker)

find_program(RESVG_EXECUTABLE resvg)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(RESVG_EXECUTABLE AND Python3_FOUND)
    add_custom_target(bake-art
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/art/export_game_art.py"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/art/bake.py"
                --resvg "${RESVG_EXECUTABLE}" --baker "$<TARGET_FILE:atlas_baker>"
        DEPENDS atlas_baker
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Regenerating SVG sources and baking assets/baked"
        VERBATIM)
endif()

# ---------------------------------------------------------------- tests
if(SPACE_SHOOTER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
    add_test(NAME smoke_run
             COMMAND space_shooter --demo --frames 600 --seed 7)
    set_tests_properties(smoke_run PROPERTIES
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    # The missions that draw things of their own: a station, parcels and gifts, rings, a lane,
    # painted targets, and a show with its stands.
    foreach(mission tryouts victory_lap home_field special_delivery fill_her_up late_for_dinner crossfire roll_call both_wings keeping_count ninth_seat bring_it_back blackout straight_through hales_hour)
        add_test(NAME smoke_${mission}
                 COMMAND space_shooter --demo --mission ${mission} --frames 420 --seed 7)
        set_tests_properties(smoke_${mission} PROPERTIES
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    endforeach()
    # And what only their later acts bring, each for as long as it takes to come: raiders cutting at the
    # drivers and at the hauler, a thief's hose, the ring on tow, walls, Bear's shield, the count, the show lights,
    # armour patches, and mines among the recorders.
    foreach(act "tryouts 2 600" "tryouts 3 600" "victory_lap 2 600" "victory_lap 3 900"
                "special_delivery 2 360" "special_delivery 3 900" "fill_her_up 2 720" "fill_her_up 3 240"
                "late_for_dinner 2 900" "late_for_dinner 3 900" "crossfire 2 900" "crossfire 3 900"
                "roll_call 2 900" "roll_call 3 900" "roll_call 1 1500" "both_wings 2 900" "both_wings 3 900"
                "keeping_count 2 900" "keeping_count 3 900" "ninth_seat 2 900" "ninth_seat 3 900"
                "bring_it_back 2 900" "bring_it_back 3 900"
                "blackout 2 900" "blackout 3 900"
                "straight_through 2 900" "straight_through 3 900"
                "hales_hour 2 900" "hales_hour 3 900")
        separate_arguments(act)
        list(GET act 0 mission)
        list(GET act 1 number)
        list(GET act 2 frames)
        add_test(NAME smoke_${mission}_act_${number}
                 COMMAND space_shooter --demo --mission ${mission} --act ${number} --frames ${frames} --seed 7)
        set_tests_properties(smoke_${mission}_act_${number} PROPERTIES
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    endforeach()
    # The title menu (drawn on the scaled UI card) renders, and a headless screenshot is one
    # pixel per game unit, even when --fullscreen is passed.
    set(smoke_title_png "${CMAKE_CURRENT_BINARY_DIR}/smoke_title.png")
    add_test(NAME smoke_title
             COMMAND space_shooter --frames 30 --seed 7 --fullscreen --screenshot "${smoke_title_png}")
    set_tests_properties(smoke_title PROPERTIES
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_SETUP smoke_title_png)
    add_test(NAME smoke_title_screenshot_size
             COMMAND "${CMAKE_COMMAND}" "-DPNG=${smoke_title_png}" -DWIDTH=600 -DHEIGHT=900
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckPngSize.cmake")
    set_tests_properties(smoke_title_screenshot_size PROPERTIES FIXTURES_REQUIRED smoke_title_png)
endif()

# ---------------------------------------------------------------- install / package
install(TARGETS space_shooter RUNTIME DESTINATION .)
install(DIRECTORY assets/baked DESTINATION assets)
install(FILES LICENSE README.md DESTINATION .)
if(UNIX AND NOT APPLE)
    install(FILES packaging/space-shooter.desktop DESTINATION .)
endif()
set(CPACK_PACKAGE_NAME "space-shooter")
set(CPACK_PACKAGE_FILE_NAME "space-shooter-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}")
if(WIN32)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()
include(CPack)
