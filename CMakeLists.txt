cmake_minimum_required(VERSION 3.20)
project(PCMozi VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat libavcodec libswscale libswresample libavutil)
find_package(Threads REQUIRED)

# The player itself is Orbis Mozi's, shared by the two programs: the folder
# player/ of the OrbisMozi repository, which is a git submodule here.
set(MOZI_PLAYER "${CMAKE_SOURCE_DIR}/orbismozi/player" CACHE PATH "The shared player (OrbisMozi's player/ folder)")
if(NOT EXISTS "${MOZI_PLAYER}/player.c")
    message(FATAL_ERROR "The shared player is missing. Run:  git submodule update --init")
endif()

# Everything but the platform back end and main().
add_library(core STATIC
    ${MOZI_PLAYER}/player.c ${MOZI_PLAYER}/menu.c ${MOZI_PLAYER}/osd.c ${MOZI_PLAYER}/ui.c
    ${MOZI_PLAYER}/font.c ${MOZI_PLAYER}/subfont.c ${MOZI_PLAYER}/extsub.c ${MOZI_PLAYER}/shot.c src/start.c)
target_include_directories(core PUBLIC ${MOZI_PLAYER} src)
target_include_directories(core SYSTEM PRIVATE ${MOZI_PLAYER}/third_party third_party)
target_compile_options(core PRIVATE -Wall -Wextra)
target_link_libraries(core PUBLIC PkgConfig::FFMPEG Threads::Threads m)

# The font files are linked into the program as they are (see the player's font.c).
set(FONT_UI  "${MOZI_PLAYER}/fonts/NotoSans-Regular.ttf")
set(FONT_SUB "${MOZI_PLAYER}/fonts/DejaVuSans-Bold.ttf")
set_source_files_properties(${MOZI_PLAYER}/font.c PROPERTIES
    COMPILE_DEFINITIONS "FONT_UI_FILE=\"${FONT_UI}\";FONT_SUB_FILE=\"${FONT_SUB}\""
    OBJECT_DEPENDS "${FONT_UI};${FONT_SUB}")

# The start picture likewise (see src/start.c).
set(START_PNG "${CMAKE_SOURCE_DIR}/assets/start.png")
set_source_files_properties(src/start.c PROPERTIES
    COMPILE_DEFINITIONS "START_FILE=\"${START_PNG}\""
    OBJECT_DEPENDS "${START_PNG}"
    COMPILE_OPTIONS "-Wno-unused-function")

# SDL 3: the one that is installed, or else a fixed version, downloaded and
# built into the program.
find_package(SDL3 3.2 QUIET CONFIG)
if(NOT SDL3_FOUND)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
        URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(SDL3)
endif()

# The program.
add_executable(pcmozi src/main.c src/plat_sdl.c)
target_compile_definitions(pcmozi PRIVATE APP_VERSION="${PROJECT_VERSION}" USE_SDL_MAIN)
target_compile_options(pcmozi PRIVATE -Wall -Wextra)
target_link_libraries(pcmozi PRIVATE core SDL3::SDL3)
if(WIN32)
    set_target_properties(pcmozi PROPERTIES WIN32_EXECUTABLE ON)     # no console window
endif()

# The test program: no window, no sound card (see the player's test/plat_null.c).
add_executable(pcmozi_test src/main.c ${MOZI_PLAYER}/test/plat_null.c)
target_compile_definitions(pcmozi_test PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_compile_options(pcmozi_test PRIVATE -Wall -Wextra)
target_link_libraries(pcmozi_test PRIVATE core)
