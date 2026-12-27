#!/bin/sh
set -eu
. "$(dirname "$0")/prepare.sh"
mode=${1:-native}
case "$mode" in
    native) CXX=${CXX:-c++}; suffix=; libs="-lz"; flags="-Wl,--gc-sections";;
    wasm) CXX=em++; suffix=.js; libs=; flags="-sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 -sASSERTIONS=1 -sEXIT_RUNTIME=0";;
    *) exit 2;;
esac
IRR="$STK_CODE/lib/irrlicht"
DRIVER="$ROOT/tools/supertuxkart/driver"
NB="$ROOT/tools/neverball/fenix"
OBJ="$OUT/probe-objects-$mode"
mkdir -p "$OBJ"
# Actual upstream objects, not a local mock of IVideoDriver. The probe passes
# no file system, so no STK asset loading, sound, SDL window, or GPU is needed.
DEFINES="-DSERVER_ONLY -DNO_IRR_COMPILE_WITH_LIBPNG_ -DNO_IRR_COMPILE_WITH_LIBJPEG_ -DNO_IRR_COMPILE_WITH_BMP_LOADER_ -DNO_IRR_COMPILE_WITH_PNG_LOADER_ -DNO_IRR_COMPILE_WITH_JPG_LOADER_ -DNO_IRR_COMPILE_WITH_BMP_WRITER_ -DNO_IRR_COMPILE_WITH_PNG_WRITER_ -DNO_IRR_COMPILE_WITH_JPG_WRITER_ -DNO_IRR_COMPILE_WITH_OPENGL_ -DNO_IRR_COMPILE_WITH_X11_ -DNO_IRR_COMPILE_WITH_WAYLAND_DEVICE_ -DNO_IRR_COMPILE_WITH_SDL_DEVICE_ -DNO_IRR_COMPILE_WITH_DIRECT3D_9_ -DNO_IRR_COMPILE_WITH_VULKAN_"
for name in Irrlicht CNullDriver CAttributes CImage CImageLoaderSVG CMeshManipulator CColorConverter CFPSCounter os; do
    "$CXX" -std=c++17 -O1 -ffunction-sections -fdata-sections $DEFINES \
       -I"$IRR/include" -I"$IRR/source/Irrlicht" -I"$STK_CODE/src" \
       -c "$IRR/source/Irrlicht/$name.cpp" -o "$OBJ/$name.o"
done
"$CXX" -std=c++17 -O2 -Wall -Wextra -Werror -isystem "$IRR/include" \
    -isystem "$IRR/source/Irrlicht" -isystem "$GL_HEADERS/include" \
    -I"$NB" -c "$DRIVER/CFenixDriver.cpp" -o "$OBJ/CFenixDriver.o"
"$CXX" -std=c++17 -O2 -UNDEBUG -I"$IRR/include" -I"$IRR/source/Irrlicht" \
    -I"$GL_HEADERS/include" -I"$DRIVER" -I"$NB" -I"$FENIX" \
    tests/supertuxkart/driver_fast.cpp "$DRIVER/stk_adapter.cpp" "$FENIX/fenix3d.cpp" \
    "$OBJ"/*.o $flags $libs -o "$OUT/driver-fast$suffix"
if [ "$mode" = native ]; then
    "$OUT/driver-fast"
else
    mkdir -p "$OUT/probe-web"
    cp "$OUT/driver-fast.js" "$OUT/driver-fast.wasm" "$OUT/probe-web/"
    cp tools/supertuxkart/probe.html "$OUT/probe-web/index.html"
fi
