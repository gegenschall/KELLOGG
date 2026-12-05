option(KELLOGG_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

add_library(kellogg_sanitizers INTERFACE)
if(KELLOGG_ENABLE_SANITIZERS AND KELLOGG_ENABLE_TSAN)
    message(FATAL_ERROR "KELLOGG_ENABLE_SANITIZERS and KELLOGG_ENABLE_TSAN cannot be enabled together")
endif()

if(KELLOGG_ENABLE_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "KELLOGG_ENABLE_SANITIZERS requires Clang or GCC")
    endif()
    target_compile_options(kellogg_sanitizers INTERFACE
        -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
    )
    target_link_options(kellogg_sanitizers INTERFACE -fsanitize=address,undefined)
elseif(KELLOGG_ENABLE_TSAN)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "KELLOGG_ENABLE_TSAN requires Clang or GCC")
    endif()
    target_compile_options(kellogg_sanitizers INTERFACE
        -fsanitize=thread -fno-omit-frame-pointer
    )
    target_link_options(kellogg_sanitizers INTERFACE -fsanitize=thread)
endif()

add_library(kellogg_project_options INTERFACE)
target_compile_features(kellogg_project_options INTERFACE cxx_std_23)
target_link_libraries(kellogg_project_options INTERFACE kellogg_sanitizers)

if(MSVC)
    target_compile_options(kellogg_project_options INTERFACE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    if(KELLOGG_WARNINGS_AS_ERRORS)
        target_compile_options(kellogg_project_options INTERFACE /WX)
    endif()
    target_compile_definitions(kellogg_project_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(kellogg_project_options INTERFACE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
    )
    if(KELLOGG_WARNINGS_AS_ERRORS)
        target_compile_options(kellogg_project_options INTERFACE -Werror)
    endif()
endif()
