#!/bin/sh
# Pinned STK native build, with optional isolated FENIX guest. No game data.
set -eu
. "$(dirname "$0")/../../tools/supertuxkart/prepare.sh"
game="$OUT/android-game-src"
mkdir -p "$game"
rsync -a --delete --exclude=.git "$STK_CODE/" "$game/"
mkdir -p "$game/data" "$OUT/android-dependencies"
archive="$OUT/android-dependencies/dependencies-android-src.tar.xz"
# Upstream's exact Android code dependency release (project version 1.5).
curl --fail --location --silent --show-error --retry 2 \
  https://github.com/supertuxkart/dependencies/releases/download/1.5/dependencies-android-src.tar.xz -o "$archive"
printf '%s  %s\n' 961793e4190951c7503c7f5a37efa88ea5346918c48bf8c31c57276d629dde79 "$archive" | sha256sum -c -
mkdir -p "$OUT/android-dependencies/extracted"
tar -xJf "$archive" -C "$OUT/android-dependencies/extracted" \
  --exclude='*.ogg' --exclude='*.mp3' --exclude='*.wav' --exclude='*.flac' --exclude='*.mid' \
  --exclude='*.opus' --exclude='*.m4a' --exclude='*.aac' --exclude='*.mp4' --exclude='*.webm'
dep=$(find "$OUT/android-dependencies/extracted" -type d -name freetype -print -quit)
test -n "$dep"
dep=$(dirname "$dep")
test -d "$dep/openal"
rsync -a "$dep/" "$game/lib/"
checkout "$OUT/android-sdl2" https://github.com/libsdl-org/SDL.git fa24d868ac2f8fd558e4e914c9863411245db8fd "/*
!*.ogg
!*.mp3
!*.wav
!*.flac
!*.opus
!*.mid"
rsync -a --delete --exclude=.git "$OUT/android-sdl2/" "$game/lib/sdl2/"
# Install the existing Labs FENIX driver only in the disposable native checkout.
python3 tools/supertuxkart/overlay.py "$game" "$ROOT" "$FENIX" "$GL_HEADERS"
mkdir -p "$game/pocketos-fenix"
cp -a "$OUT/generated" "$game/pocketos-fenix/generated"
cp -a "$ROOT/tools/supertuxkart/driver" "$game/pocketos-fenix/driver"
cp -a "$ROOT/tools/neverball/fenix" "$game/pocketos-fenix/nb"
python3 - "$game" <<'PY'
from pathlib import Path
import sys
game=Path(sys.argv[1])
p=game/"android/make_deps.sh"
s=p.read_text()
# CPU FENIX has no use for a Mesa Vulkan driver build. Keep the upstream
# native link dependencies for this first code-only compile.
start=s.index('    # libadrenotools (for custom vulkan driver(s))')
end=s.index('\n}',start)
s=s[:start]+s[end:]
s=s.replace('echo "Error ocurred."\n        exit','echo "Error ocurred."\n        exit 1')
s=s.replace('$(($(nproc) + 1))','4')
p.write_text(s)
# The SDK dependency tarball uses an STK-specific SDL Android Vulkan hook.
# Use the same stock, pinned SDL2 as the native Neverball guest.
# The old SDL fork exported this optional Vulkan driver query. FENIX uses
# only the CPU path, so there is no custom Vulkan driver in this build.
p=game/"lib/graphics_engine/src/ge_vulkan_features.cpp"
s=p.read_text()
assert s.count("if (Android_Custom_Vulkan_Driver_In_Use() != NULL)")==1
s=s.replace('extern "C" const char* Android_Custom_Vulkan_Driver_In_Use();',"")
s=s.replace("if (Android_Custom_Vulkan_Driver_In_Use() != NULL)","if (false)")
p.write_text(s)
p=game/"android/Android.mk"
s=p.read_text()
start=s.index('# libadrenotools')
end=s.index('# ifaddrs',start) if '# ifaddrs' in s[start:] else s.index('LOCAL_MODULE    := ifaddrs',start)
s=s[:start]+s[end:]
s=s.replace('  \\\n                      -I../lib/libadrenotools/include','')
s=s.replace('ifeq ($(TARGET_ARCH_ABI), arm64-v8a)\nLOCAL_STATIC_LIBRARIES += libadrenotools liblinkernsbypass\nendif','')
anchor='LOCAL_SRC_FILES    := $(wildcard ../lib/irrlicht/source/Irrlicht/*.cpp)'
assert s.count(anchor)==1
s=s.replace(anchor,anchor+' \\\n                      ../pocketos-fenix/driver/stk_adapter.cpp \\\n                      ../pocketos-fenix/generated/graphics/fenix/fenix3d.cpp')
anchor='LOCAL_CFLAGS       := -I../lib/irrlicht/source/Irrlicht/ '
assert s.count(anchor)==1
s=s.replace(anchor,'LOCAL_CFLAGS       := -I../pocketos-fenix/driver \\\n                      -I../pocketos-fenix/nb \\\n                      -I../pocketos-fenix/generated/graphics/fenix \\\n                      -I../fenix-headers \\\n                      -I../lib/irrlicht/source/Irrlicht/ ')
s=s.replace('-std=gnu++0x','-std=c++17')
p.write_text(s)
PY
# Upstream Android recipe is itself native, and is pinned to STK's source.
ABI=${STK_ABI:-arm64-v8a}
case "$ABI" in arm64-v8a) ARCH=aarch64;; x86_64) ARCH=x86_64;; *) exit 2;; esac
export NDK_PATH="$ANDROID_HOME/ndk" STK_NDK_VERSION="28.1.13356709" COMPILE_ARCH="$ARCH"
MODULE=main
STL=c++_shared
if [ "${STK_GUEST:-0}" = "1" ]; then
  python3 "$ROOT/android/stk/guest-overlay.py" "$game" "$ROOT"
  MODULE=pocketos_stk
  # The guest's C++ objects never cross the SDL C ABI or the host process.
  STL=c++_static
fi
bash "$game/android/make_deps.sh"
for lib in zlib/libz.a libpng/libpng.a freetype/build/libfreetype.a harfbuzz/build/libharfbuzz.a openal/libopenal.a; do
  test -s "$game/android/deps-$ABI/$lib"
done
"$NDK_PATH/$STK_NDK_VERSION/ndk-build" -C "$game/android" -j4 \
  NDK_PROJECT_PATH="$game/android" APP_BUILD_SCRIPT="$game/android/Android.mk" \
  APP_ABI="$ABI" APP_PLATFORM=android-24 APP_STL="$STL" \
  PACKAGE_NAME=org.pocketos.labs.nativeapp PACKAGE_CALLBACK_NAME=org_pocketos_labs_nativeapp \
  PACKAGE_CLASS_NAME=org/pocketos/labs/nativeapp APP_DIR_NAME=PocketOSLabs \
  PROJECT_VERSION=1.5
test -s "$game/android/libs/$ABI/lib$MODULE.so"
file "$game/android/libs/$ABI/lib$MODULE.so"
if [ "$MODULE" = pocketos_stk ]; then
  out="$ROOT/build/android-stk/jniLibs/$ABI"
  mkdir -p "$out"
  cp "$game/android/libs/$ABI/lib$MODULE.so" "$game/android/libs/$ABI/libSDL2.so" "$out/"
  nm="$NDK_PATH/$STK_NDK_VERSION/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm"
  "$nm" -D "$out/lib$MODULE.so" | grep -F Java_org_pocketos_labs_nativeapp_StkService_runEngine
  notices="$ROOT/build/android-stk/notices/$ABI"
  mkdir -p "$notices"
  cp "$game/COPYING" "$notices/STK-COPYING.txt"
  cp "$game/lib/sdl2/LICENSE.txt" "$notices/SDL-LICENSE.txt"
  printf '%s\n' "STK code: https://github.com/wasmga-me/stk-code-wasm/tree/$STK_PIN" \
    "SDL2: https://github.com/libsdl-org/SDL/tree/fa24d868ac2f8fd558e4e914c9863411245db8fd" \
    "FENIX Core: https://github.com/vincentteuben/PocketOS/tree/$CORE_PIN" \
    "Dependency source archive: STK 1.5, SHA-256 961793e4190951c7503c7f5a37efa88ea5346918c48bf8c31c57276d629dde79" > "$notices/SOURCE.txt"
fi
