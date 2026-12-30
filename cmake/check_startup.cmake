if(NOT KELLOGG_EXECUTABLE)
    message(FATAL_ERROR "KELLOGG_EXECUTABLE must be set")
endif()

# 1. --help succeeds without requiring a display
execute_process(
    COMMAND "${KELLOGG_EXECUTABLE}" --help
    RESULT_VARIABLE help_rc
    OUTPUT_VARIABLE help_out
    ERROR_VARIABLE help_err
)
if(NOT help_rc EQUAL 0)
    message(FATAL_ERROR "--help failed (rc=${help_rc}): ${help_err}")
endif()
if(NOT help_out MATCHES "Usage:")
    message(FATAL_ERROR "--help output missing Usage banner: ${help_out}")
endif()

# 2. Unknown flag fails fast with non-zero exit and diagnostic on stderr
execute_process(
    COMMAND "${KELLOGG_EXECUTABLE}" --definitely-invalid-flag
    RESULT_VARIABLE bad_rc
    OUTPUT_VARIABLE bad_out
    ERROR_VARIABLE bad_err
)
if(bad_rc EQUAL 0)
    message(FATAL_ERROR "Unknown flag unexpectedly succeeded")
endif()
if(NOT bad_err MATCHES "Unknown option")
    message(FATAL_ERROR "Unknown flag stderr missing diagnostic: ${bad_err}")
endif()

# 3. Nonexistent --data path fails fast with non-zero exit
execute_process(
    COMMAND "${KELLOGG_EXECUTABLE}" --data /definitely/nonexistent/kellogg/path
    RESULT_VARIABLE missing_rc
    OUTPUT_VARIABLE missing_out
    ERROR_VARIABLE missing_err
)
if(missing_rc EQUAL 0)
    message(FATAL_ERROR "Missing --data directory unexpectedly succeeded")
endif()
if(NOT missing_err MATCHES "Failed to open floppy archive")
    message(FATAL_ERROR "Missing --data stderr did not report missing floppy archive: ${missing_err}")
endif()

# 4. macOS LaunchServices -psn_* process serial argument is ignored
if(CMAKE_HOST_APPLE)
    execute_process(
        COMMAND "${KELLOGG_EXECUTABLE}" -psn_0_12345 --help
        RESULT_VARIABLE psn_rc
        OUTPUT_VARIABLE psn_out
        ERROR_VARIABLE psn_err
    )
    if(NOT psn_rc EQUAL 0)
        message(FATAL_ERROR "-psn_* --help failed (rc=${psn_rc}): ${psn_err}")
    endif()
    if(NOT psn_out MATCHES "Usage:")
        message(FATAL_ERROR "-psn_* --help output missing Usage banner: ${psn_out}")
    endif()
endif()
