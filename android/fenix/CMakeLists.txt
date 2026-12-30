cmake_minimum_required(VERSION 3.22.1)
project(PocketOSFenixGuest LANGUAGES C CXX)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(GEN "${ROOT}/build/android-fenix")
if(NOT EXISTS "${GEN}/sources.cmake")
  message(FATAL_ERROR "Run python3 android/fenix/prepare.py")
endif()
include("${GEN}/sources.cmake")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_DUMMYVIDEO ON CACHE BOOL "" FORCE)
add_subdirectory("${GEN}/sdl" sdl)
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
add_subdirectory("${GEN}/ft" freetype)
set(PNG_SHARED OFF CACHE BOOL "" FORCE)
set(PNG_STATIC ON CACHE BOOL "" FORCE)
set(PNG_TESTS OFF CACHE BOOL "" FORCE)
set(PNG_TOOLS OFF CACHE BOOL "" FORCE)
add_subdirectory("${GEN}/png" png)
include(ExternalProject)
set(JPEG "${CMAKE_CURRENT_BINARY_DIR}/jpeg-install")
file(MAKE_DIRECTORY "${JPEG}/include")
ExternalProject_Add(jpeg_build SOURCE_DIR "${GEN}/jpeg"
  CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
    -DANDROID_ABI=${ANDROID_ABI} -DANDROID_PLATFORM=${ANDROID_PLATFORM}
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_INSTALL_PREFIX=${JPEG} -DCMAKE_INSTALL_LIBDIR=lib
    -DWITH_SIMD=OFF -DENABLE_SHARED=OFF -DENABLE_STATIC=ON
  BUILD_BYPRODUCTS "${JPEG}/lib/libjpeg.a")
add_library(jpeg STATIC IMPORTED)
set_target_properties(jpeg PROPERTIES IMPORTED_LOCATION "${JPEG}/lib/libjpeg.a"
  INTERFACE_INCLUDE_DIRECTORIES "${JPEG}/include")
add_dependencies(jpeg jpeg_build)
add_library(ttf STATIC "${GEN}/ttf/SDL_ttf.c")
target_include_directories(ttf PUBLIC "${GEN}/ttf")
target_link_libraries(ttf PUBLIC SDL2-static freetype)
add_library(pocketos_neverball SHARED ${NB_SOURCES}
  "${GEN}/adapter.cpp" "${FENIX_SRC}/fenix3d.cpp" neverball.cpp)
add_dependencies(pocketos_neverball jpeg_build)
target_compile_features(pocketos_neverball PRIVATE cxx_std_17)
set_target_properties(pocketos_neverball PROPERTIES C_STANDARD 99)
target_compile_definitions(pocketos_neverball PRIVATE SDL_MAIN_HANDLED
  POCKETOS_FENIX ENABLE_FETCH=0 ENABLE_NLS=0 ENABLE_OPENGLES=0
  CONFIG_DATA="./data" CONFIG_USER=".neverball" CONFIG_LOCALE="./locale")
set_source_files_properties("${GEN}/neverball/ball/main.c" PROPERTIES COMPILE_DEFINITIONS "main=neverball_main")
target_include_directories(pocketos_neverball PRIVATE "${GEN}/gl/include" "${GEN}/neverball/share"
  "${FENIX_SRC}" "${ROOT}/tools/neverball/fenix" "${ROOT}/android/native")
target_compile_options(pocketos_neverball PRIVATE
  -O2 -fvisibility=hidden -include "${ROOT}/tools/neverball/fenix/gl_names.h")
target_link_libraries(pocketos_neverball PRIVATE SDL2-static ttf png_static jpeg m log android)
