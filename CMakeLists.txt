# Hurbex — fichier de compilation principal.
# Chaque dossier de src/ est un module (une bibliothèque CMake). Ce fichier
# trouve les dépendances (installées par vcpkg) puis inclut les modules.
cmake_minimum_required(VERSION 3.25)
project(Hurbex VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(HURBEX_BUILD_TESTS "Compiler les tests (Catch2)" ON)
option(HURBEX_WITH_SOCIAL "Compiler le module social (v1.1 : compte, amis, chat)" OFF)
option(HURBEX_ASAN "Activer AddressSanitizer" OFF)
option(HURBEX_LTO "Optimisation globale (LTO)" OFF)
option(HURBEX_BUILD_TOOLS "Compile the developer tools in tools/ (gamepad_probe)" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(HurbexWarnings)
include(HurbexModule)

# No incremental linking in Debug and small symbol files (FASTLINK: the .pdb points to the
# object files instead of copying them): the usual .ilk and .pdb files weigh about 300 MB,
# too much on a small disk. Incremental linking would save a few seconds per link.
if(MSVC)
    add_link_options($<$<CONFIG:Debug>:/INCREMENTAL:NO> $<$<CONFIG:Debug>:/DEBUG:FASTLINK>)
endif()

if(HURBEX_LTO)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

# --- Dépendances (voir vcpkg.json) -------------------------------------------
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(yyjson CONFIG REQUIRED)

if(WIN32)
    find_package(RmlUi CONFIG REQUIRED)
    find_package(Stb REQUIRED)
    find_path(MINIAUDIO_INCLUDE_DIR miniaudio.h PATH_SUFFIXES miniaudio REQUIRED)
    add_subdirectory(third_party/rmlui_backends)
endif()

# --- Modules -----------------------------------------------------------------
add_subdirectory(src)

if(HURBEX_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if(HURBEX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
