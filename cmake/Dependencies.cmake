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
