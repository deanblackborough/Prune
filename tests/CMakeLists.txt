find_package(Catch2 3 REQUIRED CONFIG)

add_executable(PruneTests
    editor_command_history_tests.cpp
    authored_store_tests.cpp
    authoring_contract_tests.cpp
    game_object_bounds_tests.cpp
    transform_gizmo_tests.cpp
    platformer_rotation_tests.cpp
    collision_tests.cpp
    background_layout_tests.cpp
    sprite_sheet_layout_tests.cpp
    one_shot_animation_tests.cpp
    sprite_animation_tests.cpp
    sprite_sheet_edit_tests.cpp
    platformer_state_tests.cpp
    scene_player_state_tests.cpp
    event_bindings_tests.cpp
    scene_effects_tests.cpp
    sound_tests.cpp
    idle_throttle_tests.cpp
    state_hook_tests.cpp
    text_layout_tests.cpp
    screen_space_tests.cpp
    screen_flash_render_tests.cpp
)

target_link_libraries(PruneTests PRIVATE
    prune_runtime
    Catch2::Catch2WithMain
)

prune_set_warnings(PruneTests)
prune_enable_sanitizers(PruneTests)

include(Catch)
catch_discover_tests(PruneTests)
