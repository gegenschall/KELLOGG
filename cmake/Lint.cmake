find_program(KELLOGG_CLANG_TIDY_EXECUTABLE NAMES clang-tidy clang-tidy-23 clang-tidy-22)

if(NOT KELLOGG_CLANG_TIDY_EXECUTABLE AND APPLE)
    find_program(KELLOGG_BREW_EXECUTABLE NAMES brew)
    if(KELLOGG_BREW_EXECUTABLE)
        execute_process(
            COMMAND "${KELLOGG_BREW_EXECUTABLE}" --prefix llvm
            OUTPUT_VARIABLE llvm_prefix
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            RESULT_VARIABLE llvm_prefix_result
        )
        if(llvm_prefix_result EQUAL 0)
            find_program(KELLOGG_CLANG_TIDY_EXECUTABLE NAMES clang-tidy
                HINTS "${llvm_prefix}/bin"
                NO_DEFAULT_PATH
            )
        endif()
    endif()
endif()

if(NOT KELLOGG_CLANG_TIDY_EXECUTABLE)
    return()
endif()

set(lint_sources)
foreach(target IN ITEMS
    kellogg_engine
    kellogg_assets
    kellogg_audio
    kellogg_presentation
    kellogg_world
    kellogg_game
    kellogg_platform
    kellogg_app
    kellogg_inspector_lib
    kellogg_inspector
    kellogg_engine_tests
    kellogg_assets_tests
    kellogg_audio_tests
    kellogg_presentation_tests
    kellogg_world_tests
    kellogg_game_tests
    kellogg_platform_tests
    kellogg_inspector_tests
)
    if(TARGET "${target}")
        get_target_property(sources "${target}" SOURCES)
        foreach(source IN LISTS sources)
            if(source MATCHES "\\.cc$")
                list(APPEND lint_sources "${PROJECT_SOURCE_DIR}/${source}")
            endif()
        endforeach()
    endif()
endforeach()
list(REMOVE_DUPLICATES lint_sources)

add_custom_target(lint
    COMMAND "${KELLOGG_CLANG_TIDY_EXECUTABLE}" --quiet -p "${CMAKE_BINARY_DIR}" ${lint_sources}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Checking project C++ style with clang-tidy"
    VERBATIM
)
