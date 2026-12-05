find_program(KELLOGG_CLANG_FORMAT_EXECUTABLE NAMES clang-format clang-format-23)

if(NOT KELLOGG_CLANG_FORMAT_EXECUTABLE)
    return()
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
