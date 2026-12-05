add_library(kellogg_project_options INTERFACE)
target_compile_features(kellogg_project_options INTERFACE cxx_std_23)

if(MSVC)
    target_compile_options(kellogg_project_options INTERFACE /W4 /WX /permissive- /utf-8)
    target_compile_definitions(kellogg_project_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(kellogg_project_options INTERFACE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror
    )
endif()

if(KELLOGG_ENABLE_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "KELLOGG_ENABLE_SANITIZERS requires Clang or GCC")
    endif()
    target_compile_options(kellogg_project_options INTERFACE
        -fsanitize=address,undefined -fno-omit-frame-pointer
    )
    target_link_options(kellogg_project_options INTERFACE -fsanitize=address,undefined)
endif()
