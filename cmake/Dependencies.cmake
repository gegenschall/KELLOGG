include(FetchContent)

function(kellogg_fetch_sdl)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(kellogg_sdl
        URL https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-3.4.20
        URL_HASH SHA256=5cb56d4223a41283f3c2baf6f1263fba171692409ae405a50417a7c8e7e28deb
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SYSTEM
    )
    FetchContent_MakeAvailable(kellogg_sdl)
    set(kellogg_sdl_SOURCE_DIR "${kellogg_sdl_SOURCE_DIR}" PARENT_SCOPE)
endfunction()

function(kellogg_fetch_catch)
    FetchContent_Declare(kellogg_catch
        URL https://codeload.github.com/catchorg/Catch2/tar.gz/refs/tags/v3.16.1
        URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SYSTEM
    )
    FetchContent_MakeAvailable(kellogg_catch)
    list(APPEND CMAKE_MODULE_PATH "${kellogg_catch_SOURCE_DIR}/extras")
    set(CMAKE_MODULE_PATH "${CMAKE_MODULE_PATH}" PARENT_SCOPE)
endfunction()

function(kellogg_fetch_tfmx)
    FetchContent_Declare(kellogg_tfmx_src
        URL https://codeload.github.com/mschwendt/libtfmxaudiodecoder/tar.gz/f85eae026dfa3db0efa29a235f3a2582b5f1befe
        URL_HASH SHA256=7f6df93ea8f525241ce1ef4ecfd795054cc13610780410aa7aa34ccb48de596e
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SYSTEM
    )
    FetchContent_MakeAvailable(kellogg_tfmx_src)

    if(NOT TARGET kellogg_tfmx)
        set(tfmx_gen_dir "${CMAKE_BINARY_DIR}/generated/kellogg_tfmx")
        file(MAKE_DIRECTORY "${tfmx_gen_dir}")
        file(WRITE "${tfmx_gen_dir}/Config.h"
            "#define HAVE_STDINT_H 1\n"
            "#define HAVE_INTTYPES_H 1\n"
            "#define HAVE_STRING_H 1\n"
            "#define HAVE_STDLIB_H 1\n"
        )

        file(GLOB tfmx_sources
            "${kellogg_tfmx_src_SOURCE_DIR}/src/*.cpp"
            "${kellogg_tfmx_src_SOURCE_DIR}/src/Chris/*.cpp"
            "${kellogg_tfmx_src_SOURCE_DIR}/src/Chris/DNS/*.cpp"
            "${kellogg_tfmx_src_SOURCE_DIR}/src/Jochen/*.cpp"
        )

        add_library(kellogg_tfmx STATIC ${tfmx_sources})
        target_include_directories(kellogg_tfmx SYSTEM
            PUBLIC
                "${kellogg_tfmx_src_SOURCE_DIR}/src"
            PRIVATE
                "${tfmx_gen_dir}"
                "${kellogg_tfmx_src_SOURCE_DIR}/src/Chris"
                "${kellogg_tfmx_src_SOURCE_DIR}/src/Chris/DNS"
                "${kellogg_tfmx_src_SOURCE_DIR}/src/Jochen"
        )
        set_target_properties(kellogg_tfmx PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        target_link_libraries(kellogg_tfmx PRIVATE kellogg_sanitizers)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(kellogg_tfmx PRIVATE -w)
        elseif(MSVC)
            target_compile_options(kellogg_tfmx PRIVATE /W0 /permissive-)
            target_compile_definitions(kellogg_tfmx PRIVATE _USE_MATH_DEFINES)
        endif()
    endif()
endfunction()

function(kellogg_fetch_imgui)
    FetchContent_Declare(kellogg_imgui_src
        URL https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.93.1
        URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SYSTEM
    )
    FetchContent_MakeAvailable(kellogg_imgui_src)

    if(NOT TARGET kellogg_imgui)
        add_library(kellogg_imgui STATIC
            "${kellogg_imgui_src_SOURCE_DIR}/imgui.cpp"
            "${kellogg_imgui_src_SOURCE_DIR}/imgui_draw.cpp"
            "${kellogg_imgui_src_SOURCE_DIR}/imgui_tables.cpp"
            "${kellogg_imgui_src_SOURCE_DIR}/imgui_widgets.cpp"
            "${kellogg_imgui_src_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
            "${kellogg_imgui_src_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
        )
        target_include_directories(kellogg_imgui SYSTEM PUBLIC
            "${kellogg_imgui_src_SOURCE_DIR}"
            "${kellogg_imgui_src_SOURCE_DIR}/backends"
        )
        target_link_libraries(kellogg_imgui PUBLIC SDL3::SDL3-static)
        set_target_properties(kellogg_imgui PROPERTIES
            CXX_STANDARD 23
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        if(MSVC)
            target_compile_options(kellogg_imgui PRIVATE /W0)
        endif()
    endif()
endfunction()
