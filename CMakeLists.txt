cmake_minimum_required(VERSION 3.20)

set(TARGET_NAME drawing_app)
project(${TARGET_NAME} VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(MSVC)
    # uuid_v4 adds /MT and /MTd through its INTERFACE compile options. Keep every
    # target (SDL3, imgui, the app, ...) on the same runtime so MSVC does not
    # reject the link with LNK2038 runtime-library mismatches.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(OpenGL_GL_PREFERENCE GLVND)

find_package(OpenGL REQUIRED)

set(SDL_SHARED OFF CACHE BOOL "Build a shared version of the library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build a static version of the library" FORCE)

# SDL3's check_symbol_exists() reports a false positive for
# posix_spawn_file_actions_addchdir on current glibc: the header only declares
# the _np variant, and the non-_np symbol is not exported. The main app does not
# spawn processes with a custom working directory, so disabling the feature is
# safe and keeps the static SDL build reproducible.
if(UNIX AND NOT APPLE)
    set(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR 0 CACHE INTERNAL
        "Disable SDL's false-positive addchdir check on glibc")
endif()

add_subdirectory(external/sdl3 EXCLUDE_FROM_ALL)

add_subdirectory(external/glad)
add_subdirectory(external/glm)
add_subdirectory(external/stb)
add_subdirectory(external/uuid_v4 EXCLUDE_FROM_ALL)
add_subdirectory(external/nativefiledialog-extended)
add_subdirectory(external/miniz)
add_subdirectory(external/glaze)
include(cmake/imgui.cmake)
add_subdirectory(src)

