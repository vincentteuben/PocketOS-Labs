cmake_minimum_required(VERSION 3.22.1)
project(PocketOSLabsNative LANGUAGES C CXX)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(GENERATED "${ROOT}/build/android-native")
if(NOT EXISTS "${GENERATED}/sources.cmake")
    message(FATAL_ERROR "Run python3 android/prepare.py first")
endif()
include("${GENERATED}/sources.cmake")
add_library(pocketos_labs SHARED ${LABS_SOURCES} native/device.cpp)
target_compile_features(pocketos_labs PRIVATE cxx_std_17)
target_compile_definitions(pocketos_labs PRIVATE POCKETOS_LABS_ALLINONE)
target_include_directories(pocketos_labs PRIVATE "${ROOT}/src/allinone" "${GENERATED}")
target_include_directories(pocketos_labs SYSTEM PRIVATE "${CORE_SRC}")
target_compile_options(pocketos_labs PRIVATE -O2)
target_link_libraries(pocketos_labs PRIVATE android log jnigraphics m)

# Separate native guest libraries, each loaded only in its own Android process.
include("${GENERATED}/guests.cmake")
add_library(pocketos_doom SHARED ${DOOM_SOURCES} native/doom.cpp)
target_compile_features(pocketos_doom PRIVATE cxx_std_17)
set_target_properties(pocketos_doom PROPERTIES C_STANDARD 99)
target_include_directories(pocketos_doom PRIVATE "${DOOM_SRC}")
target_compile_definitions(pocketos_doom PRIVATE NORMALUNIX LINUX _DEFAULT_SOURCE
    DOOMGENERIC_RESX=320 DOOMGENERIC_RESY=200)
target_compile_options(pocketos_doom PRIVATE -O2 -w -fvisibility=hidden)
target_link_libraries(pocketos_doom PRIVATE m log)

add_library(pocketos_wolf SHARED ${WOLF_SOURCES} "${ROOT}/src/wolf/engine_glue.cpp"
    "${GENERATED}/wolf-sdl.cpp" "${ROOT}/src/wolf/blast/blast.c" native/wolf.cpp)
target_compile_features(pocketos_wolf PRIVATE cxx_std_17)
target_include_directories(pocketos_wolf PRIVATE "${WOLF_SRC}" "${WOLF_SRC}/opl3"
    "${SDL_INCLUDE}" "${ROOT}/src/wolf" "${ROOT}/src/wolf/blast")
set_source_files_properties("${WOLF_SRC}/wl_main.cpp" PROPERTIES COMPILE_DEFINITIONS "main=wolf_engine_main")
# The exit mapping belongs to upstream code only, not Android glue or the shim.
set_source_files_properties(${WOLF_SOURCES} "${ROOT}/src/wolf/engine_glue.cpp" PROPERTIES
    COMPILE_DEFINITIONS "exit=wolf_exit")
set_property(SOURCE "${WOLF_SRC}/wl_main.cpp" APPEND PROPERTY COMPILE_DEFINITIONS "main=wolf_engine_main")
target_compile_definitions(pocketos_wolf PRIVATE SDL_MAIN_HANDLED
    PROJECT_NAME="Intenseflow" PROJECT_VERSION="2026.12.14"
    PROJECT_STRING="Intenseflow 2026.12.14" PROJECT_LOWERNAME="intenseflow"
    ARTSEXTERN DEBUGKEYS DEMOSEXTERN PLAYDEMOLIKEORIGINAL)
target_compile_options(pocketos_wolf PRIVATE -O2 -w -fvisibility=hidden)
target_link_libraries(pocketos_wolf PRIVATE m log)

add_subdirectory(fenix)
