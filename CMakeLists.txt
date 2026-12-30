cmake_minimum_required(VERSION 3.25)

if(CMAKE_HOST_APPLE
   AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET
   AND NOT DEFINED CMAKE_TOOLCHAIN_FILE
   AND "$ENV{MACOSX_DEPLOYMENT_TARGET}" STREQUAL "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS deployment target")
endif()

project(kellogg VERSION 1.0.2 LANGUAGES CXX)

option(KELLOGG_BUILD_APP "Build the SDL3 platform layer and application" ON)
option(KELLOGG_ENABLE_SANITIZERS "Enable ASan and UBSan on project targets" OFF)
option(KELLOGG_ENABLE_TSAN "Enable ThreadSanitizer on project targets" OFF)
option(KELLOGG_ENABLE_DEBUG_UI "Build standalone debug-only asset inspector app" OFF)
option(KELLOGG_ENABLE_FUZZERS "Build libFuzzer harnesses for asset decoders (Clang only)" OFF)

set(_kellogg_default_original_dir "${PROJECT_SOURCE_DIR}/original")
if(DEFINED ENV{KELLOGG_ORIGINAL_DIR} AND EXISTS "$ENV{KELLOGG_ORIGINAL_DIR}/PCKELL.SET")
    get_filename_component(_kellogg_default_original_dir "$ENV{KELLOGG_ORIGINAL_DIR}" ABSOLUTE)
elseif(NOT EXISTS "${_kellogg_default_original_dir}/PCKELL.SET" AND EXISTS "${PROJECT_SOURCE_DIR}/../original/PCKELL.SET")
    get_filename_component(_kellogg_default_original_dir "${PROJECT_SOURCE_DIR}/../original" ABSOLUTE)
endif()
set(KELLOGG_ORIGINAL_DIR "${_kellogg_default_original_dir}" CACHE PATH "Directory containing original PCKELL.SET floppy file")
if(EXISTS "${KELLOGG_ORIGINAL_DIR}/PCKELL.SET")
    message(STATUS "Original game data found at ${KELLOGG_ORIGINAL_DIR}")
else()
    message(STATUS "Original PCKELL.SET not found at ${KELLOGG_ORIGINAL_DIR}; data-dependent tests will be skipped")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(cmake/ProjectOptions.cmake)
include(cmake/Dependencies.cmake)

add_library(kellogg_engine STATIC
    src/engine/blitter.cc
    src/engine/framebuffer.cc
    src/engine/palette_fader.cc
    src/engine/tick_clock.cc
    src/engine/viewport.cc
)
target_include_directories(kellogg_engine PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kellogg_engine PUBLIC kellogg_project_options)

add_library(kellogg_assets STATIC
    src/assets/chocos_dialogs.cc
    src/assets/floppy_archive.cc
    src/assets/ico.cc
    src/assets/level.cc
    src/assets/level_loader.cc
    src/assets/pcc.cc
    src/assets/srb.cc
    src/assets/text_encoding.cc
    src/assets/tfmx.cc
    src/assets/tile_bank.cc
    src/assets/zip_implode.cc
)
target_include_directories(kellogg_assets PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kellogg_assets PUBLIC kellogg_project_options)

kellogg_fetch_tfmx()

add_library(kellogg_audio STATIC
    src/audio/audio_catalog.cc
    src/audio/tfmx_module_builder.cc
    src/audio/tfmx_synthesizer.cc
)
target_include_directories(kellogg_audio PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kellogg_audio
    PUBLIC
        kellogg_assets
        kellogg_project_options
    PRIVATE
        kellogg_tfmx
)

add_library(kellogg_presentation STATIC
    src/presentation/font_renderer.cc
    src/presentation/hud_renderer.cc
    src/presentation/palette.cc
    src/presentation/sprite_renderer.cc
    src/presentation/tile_map_renderer.cc
)
target_include_directories(kellogg_presentation PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kellogg_presentation
    PUBLIC
        kellogg_assets
        kellogg_engine
        kellogg_project_options
)

add_library(kellogg_world STATIC
    src/world/bosses/boss_dragon.cc
    src/world/bosses/boss_krokodil.cc
    src/world/bosses/boss_schlange.cc
    src/world/bosses/boss_system.cc
    src/world/camera.cc
    src/world/combat.cc
    src/world/doors.cc
    src/world/enemies/enemy_aerial.cc
    src/world/enemies/enemy_debris.cc
    src/world/enemies/enemy_factory.cc
    src/world/enemies/enemy_locomotion.cc
    src/world/enemies/enemy_shooters.cc
    src/world/enemies/enemy_system.cc
    src/world/enemies/enemy_walkers.cc
    src/world/hostile_projectiles.cc
    src/world/interactables.cc
    src/world/kinematic_body.cc
    src/world/level_world.cc
    src/world/moving_platforms.cc
    src/world/player/player_abilities.cc
    src/world/player/player_animation.cc
    src/world/player/player_movement.cc
    src/world/player/player_physics.cc
    src/world/player/player_state.cc
    src/world/spawn_window.cc
    src/world/tile_collision.cc
    src/world/tile_collision_tables.cc
    src/world/tile_effects.cc
    src/world/water_bubbles.cc
)
target_include_directories(kellogg_world PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kellogg_world
    PUBLIC
        kellogg_assets
        kellogg_engine
        kellogg_project_options
)

add_library(kellogg_game STATIC
    src/game/audio_controller.cc
    src/game/game_session.cc
    src/game/game_strings.cc
    src/game/hiscore_table.cc
    src/game/overworld_data.cc
    src/game/screen_navigator.cc
    src/game/screens/bonus_tally_screen.cc
    src/game/screens/chocos_dialog_overlay.cc
    src/game/screens/game_over_screen.cc
    src/game/screens/gameplay_renderer.cc
    src/game/screens/gameplay_screen.cc
    src/game/screens/hiscore_entry_screen.cc
    src/game/screens/intro_screen.cc
    src/game/screens/menu_screens.cc
    src/game/screens/overworld_screen.cc
    src/game/screens/screen_helpers.cc
    src/game/screens/switch_booth_overlay.cc
    src/game/screens/victory_credits_screen.cc
)
target_include_directories(kellogg_game PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kellogg_game
    PUBLIC
        kellogg_assets
        kellogg_audio
        kellogg_engine
        kellogg_presentation
        kellogg_world
        kellogg_project_options
)

set(KELLOGG_BUILD_INSPECTOR OFF)
if(KELLOGG_BUILD_APP AND KELLOGG_ENABLE_DEBUG_UI AND NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(KELLOGG_BUILD_INSPECTOR ON)
endif()

if(KELLOGG_BUILD_APP)
    if(APPLE)
        enable_language(OBJCXX)
    endif()

    kellogg_fetch_sdl()

    add_library(kellogg_platform STATIC
        src/platform/application.cc
        src/platform/audio_output.cc
        src/platform/file_dialog.cc
        src/platform/system.cc
    )
    if(APPLE)
        target_sources(kellogg_platform PRIVATE
            src/platform/platform_macos.mm
        )
    endif()
    target_include_directories(kellogg_platform PUBLIC "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(kellogg_platform
        PUBLIC
            kellogg_engine
            kellogg_project_options
        PRIVATE
            SDL3::SDL3-static
    )

    add_executable(kellogg_app
        src/main.cc
    )
    set_target_properties(kellogg_app PROPERTIES OUTPUT_NAME kellogg)
    target_link_libraries(kellogg_app
        PRIVATE
            kellogg_game
            kellogg_platform
            kellogg_project_options
            SDL3::SDL3-static
    )

    if(KELLOGG_BUILD_INSPECTOR)
        kellogg_fetch_imgui()

        add_library(kellogg_inspector_lib STATIC
            src/tools/inspector/asset_inspector.cc
        )
        target_include_directories(kellogg_inspector_lib PUBLIC "${PROJECT_SOURCE_DIR}/src")
        target_link_libraries(kellogg_inspector_lib
            PUBLIC
                kellogg_project_options
            PRIVATE
                kellogg_assets
                kellogg_audio
                kellogg_engine
                kellogg_platform
                kellogg_presentation
                kellogg_imgui
                SDL3::SDL3-static
        )

        add_executable(kellogg_inspector
            src/tools/inspector/main.cc
        )
        target_link_libraries(kellogg_inspector
            PRIVATE
                kellogg_assets
                kellogg_inspector_lib
                kellogg_platform
                kellogg_project_options
                SDL3::SDL3-static
        )
    endif()

    include(cmake/Packaging.cmake)
endif()

if(BUILD_TESTING)
    kellogg_fetch_catch()
    include(Catch)

    add_executable(kellogg_engine_tests
        tests/engine/framebuffer_test.cc
        tests/engine/tick_clock_test.cc
    )
    target_link_libraries(kellogg_engine_tests
        PRIVATE
            kellogg_engine
            kellogg_project_options
            Catch2::Catch2WithMain
    )
    catch_discover_tests(kellogg_engine_tests
        PROPERTIES LABELS "headless"
    )

    add_executable(kellogg_assets_tests
        tests/assets/assets_test.cc
    )
    target_include_directories(kellogg_assets_tests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/tests"
    )
    target_compile_definitions(kellogg_assets_tests
        PRIVATE
            KELLOGG_ORIGINAL_DIR="${KELLOGG_ORIGINAL_DIR}"
    )
    target_link_libraries(kellogg_assets_tests
        PRIVATE
            kellogg_assets
            kellogg_project_options
            Catch2::Catch2WithMain
    )
    catch_discover_tests(kellogg_assets_tests
        ADD_TAGS_AS_LABELS
        PROPERTIES LABELS "headless"
    )

    add_executable(kellogg_audio_tests
        tests/audio/tfmx_synthesizer_test.cc
    )
    target_include_directories(kellogg_audio_tests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/tests"
    )
    target_compile_definitions(kellogg_audio_tests
        PRIVATE
            KELLOGG_ORIGINAL_DIR="${KELLOGG_ORIGINAL_DIR}"
    )
    target_link_libraries(kellogg_audio_tests
        PRIVATE
            kellogg_audio
            kellogg_project_options
            Catch2::Catch2WithMain
    )
    catch_discover_tests(kellogg_audio_tests
        ADD_TAGS_AS_LABELS
        PROPERTIES LABELS "headless"
    )

    add_executable(kellogg_presentation_tests
        tests/presentation/presentation_test.cc
    )
    target_include_directories(kellogg_presentation_tests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/tests"
    )
    target_compile_definitions(kellogg_presentation_tests
        PRIVATE
            KELLOGG_ORIGINAL_DIR="${KELLOGG_ORIGINAL_DIR}"
    )
    target_link_libraries(kellogg_presentation_tests
        PRIVATE
            kellogg_presentation
            kellogg_project_options
            Catch2::Catch2WithMain
    )
    catch_discover_tests(kellogg_presentation_tests
        ADD_TAGS_AS_LABELS
        PROPERTIES LABELS "headless"
    )

    add_executable(kellogg_world_tests
        tests/world/anim_sequence_test.cc
        tests/world/boss_test.cc
        tests/world/enemies_test.cc
        tests/world/world_test.cc
    )
    target_include_directories(kellogg_world_tests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/tests"
    )
    target_compile_definitions(kellogg_world_tests
        PRIVATE
            KELLOGG_ORIGINAL_DIR="${KELLOGG_ORIGINAL_DIR}"
    )
    target_link_libraries(kellogg_world_tests
        PRIVATE
            kellogg_world
            kellogg_project_options
            Catch2::Catch2WithMain
    )
    catch_discover_tests(kellogg_world_tests
        ADD_TAGS_AS_LABELS
        PROPERTIES LABELS "headless"
    )

    add_executable(kellogg_game_tests
        tests/game/game_session_test.cc
        tests/game/gameplay_test.cc
    )
    target_include_directories(kellogg_game_tests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/tests"
    )
    target_compile_definitions(kellogg_game_tests
        PRIVATE
            KELLOGG_ORIGINAL_DIR="${KELLOGG_ORIGINAL_DIR}"
    )
    target_link_libraries(kellogg_game_tests
        PRIVATE
            kellogg_game
            kellogg_project_options
            Catch2::Catch2WithMain
    )
    catch_discover_tests(kellogg_game_tests
        ADD_TAGS_AS_LABELS
        PROPERTIES LABELS "headless"
    )

    if(KELLOGG_BUILD_APP)
        add_executable(kellogg_platform_tests
            tests/platform/application_test.cc
            tests/platform/file_dialog_test.cc
        )
        target_link_libraries(kellogg_platform_tests
            PRIVATE
                kellogg_platform
                kellogg_project_options
                Catch2::Catch2WithMain
                SDL3::SDL3-static
        )
        catch_discover_tests(kellogg_platform_tests
            ADD_TAGS_AS_LABELS
            PROPERTIES
                LABELS "platform"
                TIMEOUT 15
        )

        add_test(
            NAME kellogg_cli_startup
            COMMAND "${CMAKE_COMMAND}"
                "-DKELLOGG_EXECUTABLE=$<TARGET_FILE:kellogg_app>"
                -P "${PROJECT_SOURCE_DIR}/cmake/check_startup.cmake"
        )
        set_tests_properties(kellogg_cli_startup PROPERTIES
            LABELS "platform"
            TIMEOUT 15
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_AUDIO_DRIVER=dummy"
        )

        if(KELLOGG_BUILD_INSPECTOR)
            add_executable(kellogg_inspector_tests
                tests/tools/inspector_test.cc
            )
            target_include_directories(kellogg_inspector_tests
                PRIVATE
                    "${PROJECT_SOURCE_DIR}/tests"
            )
            target_compile_definitions(kellogg_inspector_tests
                PRIVATE
                    KELLOGG_ORIGINAL_DIR="${KELLOGG_ORIGINAL_DIR}"
            )
            target_link_libraries(kellogg_inspector_tests
                PRIVATE
                    kellogg_inspector_lib
                    kellogg_project_options
                    Catch2::Catch2WithMain
                    SDL3::SDL3-static
            )
            catch_discover_tests(kellogg_inspector_tests
                ADD_TAGS_AS_LABELS
                PROPERTIES
                    LABELS "platform"
                    TIMEOUT 15
            )

            add_test(
                NAME kellogg_inspector_cli_startup
                COMMAND "${CMAKE_COMMAND}"
                    "-DKELLOGG_EXECUTABLE=$<TARGET_FILE:kellogg_inspector>"
                    -P "${PROJECT_SOURCE_DIR}/cmake/check_startup.cmake"
            )
            set_tests_properties(kellogg_inspector_cli_startup PROPERTIES
                LABELS "platform"
                TIMEOUT 15
                ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_AUDIO_DRIVER=dummy"
            )
        endif()
    endif()
endif()

if(KELLOGG_ENABLE_FUZZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "KELLOGG_ENABLE_FUZZERS requires Clang with libFuzzer")
    endif()
    add_executable(kellogg_decoders_fuzz
        tests/fuzz/decoders_fuzz.cc
    )
    target_link_libraries(kellogg_decoders_fuzz
        PRIVATE
            kellogg_assets
            kellogg_project_options
    )
    target_compile_options(kellogg_decoders_fuzz PRIVATE -fsanitize=fuzzer)
    target_link_options(kellogg_decoders_fuzz PRIVATE -fsanitize=fuzzer)
endif()

include(cmake/Formatting.cmake)
include(cmake/Lint.cmake)
