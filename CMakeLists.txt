cmake_minimum_required(VERSION 3.14)
project(milmusic CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- ncursesw (wide-char: нужен для Unicode блоков █ ▀ ▄) ------------------
# На macOS берём из Homebrew; на Linux — из системы.
find_path(NCURSESW_INCLUDE_DIR
    NAMES ncursesw/ncurses.h ncursesw/curses.h ncurses.h curses.h
    HINTS /usr/local/opt/ncurses/include
          /opt/homebrew/opt/ncurses/include
)
find_library(NCURSESW_LIBRARY
    NAMES ncursesw ncurses
    HINTS /usr/local/opt/ncurses/lib
          /opt/homebrew/opt/ncurses/lib
)
if(NOT NCURSESW_INCLUDE_DIR OR NOT NCURSESW_LIBRARY)
    message(FATAL_ERROR "ncursesw not found. Install via: brew install ncurses")
endif()

# Определяем макрос для активации wide-char API ncurses.
add_compile_definitions(NCURSES_WIDECHAR=1)

# --- miniaudio (single-header) тянем из GitHub во время конфигурации -------
include(FetchContent)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        0.11.21
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(miniaudio)

add_executable(milmusic
    src/main.cpp
    src/fft.cpp
    src/waveform.cpp
    src/audio.cpp
    src/importer.cpp
    src/miniaudio_impl.cpp
)

# Каталог с miniaudio.h.
target_include_directories(milmusic PRIVATE ${miniaudio_SOURCE_DIR})

# ncursesw: include + link.
target_include_directories(milmusic PRIVATE ${NCURSESW_INCLUDE_DIR})
target_link_libraries(milmusic PRIVATE ${NCURSESW_LIBRARY})
# На macOS Homebrew ncurses — keg-only, нужен rpath для runtime.
if(APPLE)
    set_target_properties(milmusic PROPERTIES
        BUILD_RPATH "${NCURSESW_LIBRARY}"
        INSTALL_RPATH "${NCURSESW_LIBRARY}"
    )
endif()

# Системные аудио-бэкенды.
if(APPLE)
    find_library(COREAUDIO CoreAudio)
    find_library(COREFOUNDATION CoreFoundation)
    find_library(AUDIOTOOLBOX AudioToolbox)
    find_library(AUDIOUNIT AudioUnit)
    target_link_libraries(milmusic PRIVATE
        ${COREAUDIO} ${COREFOUNDATION} ${AUDIOTOOLBOX} ${AUDIOUNIT})
elseif(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(milmusic PRIVATE Threads::Threads dl m)
endif()
