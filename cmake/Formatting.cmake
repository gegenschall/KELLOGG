find_program(KELLOGG_CLANG_FORMAT_EXECUTABLE NAMES clang-format clang-format-23 clang-format-22)

if(NOT KELLOGG_CLANG_FORMAT_EXECUTABLE)
    return()
endif()

set(_kellogg_min_clang_format_major 22)
execute_process(
    COMMAND "${KELLOGG_CLANG_FORMAT_EXECUTABLE}" --version
    OUTPUT_VARIABLE _kellogg_cf_version_out
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(_kellogg_cf_version_out MATCHES "version ([0-9]+)\\.")
    if(CMAKE_MATCH_1 LESS _kellogg_min_clang_format_major)
        message(WARNING
            "clang-format ${CMAKE_MATCH_1} detected (${KELLOGG_CLANG_FORMAT_EXECUTABLE}); "
            ".clang-format requires clang-format >= ${_kellogg_min_clang_format_major} (LLVM 22 in CI)."
        )
    endif()
endif()

file(GLOB_RECURSE KELLOGG_FORMAT_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/*.cc"
    "${PROJECT_SOURCE_DIR}/src/*.h"
    "${PROJECT_SOURCE_DIR}/tests/*.cc"
    "${PROJECT_SOURCE_DIR}/tests/*.h"
)

add_custom_target(format
    COMMAND "${KELLOGG_CLANG_FORMAT_EXECUTABLE}" --style=file -i ${KELLOGG_FORMAT_SOURCES}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Formatting project C++ sources"
    VERBATIM
)

add_custom_target(format-check
    COMMAND "${KELLOGG_CLANG_FORMAT_EXECUTABLE}" --style=file --dry-run --Werror ${KELLOGG_FORMAT_SOURCES}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Checking project C++ formatting"
    VERBATIM
)
