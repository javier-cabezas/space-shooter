add_executable(shooter_tests
    test_math.cpp
    test_fixed_step.cpp
    test_atlas.cpp
    test_aim.cpp
    test_player.cpp
    test_background.cpp
    test_combat.cpp
    test_effects.cpp
    test_powerups.cpp
    test_waves.cpp
    test_bosses.cpp
    test_lane.cpp
    test_missions.cpp
    test_model_sheets.cpp
    test_progress.cpp
    test_crossfire.cpp
    test_roll_call.cpp
    test_tow.cpp
    test_relay.cpp
    test_convoy.cpp
    test_quiet.cpp
    test_wings.cpp
    test_beacons.cpp
    test_chase.cpp
    test_squad.cpp
    test_story.cpp
    test_attempts.cpp
    test_enemies.cpp
    test_variants.cpp
    test_hangar.cpp
    test_pilots.cpp
    test_parts.cpp
    test_skills.cpp
    test_saves.cpp
    test_menus.cpp
    test_sound.cpp
    test_mixer.cpp
    test_music.cpp
)
configure_file(test_paths.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/test_paths.hpp" @ONLY)
target_include_directories(shooter_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(shooter_tests PRIVATE shooter_core Catch2::Catch2WithMain)
shooter_set_warnings(shooter_tests)

include(Catch)
catch_discover_tests(shooter_tests)
