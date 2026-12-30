#!/usr/bin/env python3
"""Bind STK's pinned native engine and existing FENIX renderer to PocketOS."""
from pathlib import Path
import sys
import shutil

game=Path(sys.argv[1])
root=Path(sys.argv[2])

def edit(path, old, new):
    p=game/path
    s=p.read_text()
    if s.count(old)!=1:
        raise RuntimeError(f"Unexpected pinned source: {path}: {old[:80]}")
    p.write_text(s.replace(old,new))

edit("src/main.cpp", "#ifdef ANDROID\n    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();",
     "#if defined(ANDROID) && !defined(POCKETOS_STK_GUEST)\n    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();")
edit("src/main.cpp", "android_tv = SDL_IsAndroidTV();", "android_tv = false;")
edit("src/main.cpp", "#ifdef __EMSCRIPTEN__\n    // The web build has no threads for downloads, so it stays offline.",
     "#if defined(__EMSCRIPTEN__) || defined(POCKETOS_STK_GUEST)\n    // The PocketOS guest stays offline.")
edit("src/io/file_manager.cpp", "#ifdef ANDROID\n    AssetsAndroid android_assets(this);",
     "#if defined(ANDROID) && !defined(POCKETOS_STK_GUEST)\n    AssetsAndroid android_assets(this);")
edit("src/main_loop.cpp", "    while (!m_abort)\n#endif\n\n    {",
     "    while (!m_abort)\n#endif\n\n    {\n        extern int pocketos_stk_guest_step_bridge();\n        if (pocketos_stk_guest_step_bridge()) pocketosResetClock();")
p=game/"src/main_loop.cpp"
p.write_text(p.read_text()+'\nextern "C" int pocketos_stk_guest_step();\nint pocketos_stk_guest_step_bridge(){return pocketos_stk_guest_step();}\n')
edit("lib/irrlicht/source/Irrlicht/CIrrDeviceSDL.cpp", "#ifdef ANDROID\n\t\t\tAndroid_initDisplayCutout",
     "#if defined(ANDROID) && !defined(POCKETOS_STK_GUEST)\n\t\t\tAndroid_initDisplayCutout")
p=game/"lib/irrlicht/source/Irrlicht/CIrrDeviceSDL.cpp"
s=p.read_text()
s=s.replace("#ifdef ANDROID\n\tif (Android_disablePadding()", "#if defined(ANDROID) && !defined(POCKETOS_STK_GUEST)\n\tif (Android_disablePadding()")
s=s.replace("#ifdef ANDROID\n#if SDL_VERSION_ATLEAST(2, 0, 9)\n\tif (Android_disablePadding()", "#if defined(ANDROID) && !defined(POCKETOS_STK_GUEST)\n#if SDL_VERSION_ATLEAST(2, 0, 9)\n\tif (Android_disablePadding()")
s=s.replace("#if SDL_VERSION_ATLEAST(2, 0, 9)\n\t// Don't exit if failed to init sensor", "#if SDL_VERSION_ATLEAST(2, 0, 9) && !defined(POCKETOS_STK_GUEST)\n\t// Don't exit if failed to init sensor")
p.write_text(s)
# The isolated service does not construct an SDL Java activity.
p=game/"lib/sdl2/src/core/android/SDL_android.c"
s=p.read_text()
old='    register_methods(env, "org/libsdl/app/SDLActivity", SDLActivity_tab, SDL_arraysize(SDLActivity_tab));'
if s.count(old)!=1: raise RuntimeError("Unexpected SDL JNI registration")
begin=s.index(old)
end=s.index("    return JNI_VERSION_1_4;",begin)
s=s[:begin]+"    Android_JNI_CreateKey_once();\n    Android_JNI_SetEnv(env);\n    SDL_SetMainReady();\n\n"+s[end:]
p.write_text(s)
edit("pocketos-fenix/generated/graphics/fenix/stk_quality_adapter.inc",
     "void nb_fenix_present(){", 'extern "C" void pocketos_stk_guest_present(const uint16_t*,int,int);\nvoid nb_fenix_present(){')
edit("pocketos-fenix/generated/graphics/fenix/stk_quality_adapter.inc",
     "    triangles=submitted;submitted=0;++frames;",
     "    triangles=submitted;submitted=0;++frames;\n    pocketos_stk_guest_present(pixels.data(),width,height);")
p=game/"android/Android.mk"
s=p.read_text()
s=s.replace('$(wildcard ../lib/sdl2/src/video/android/*.c) \\', '$(wildcard ../lib/sdl2/src/video/android/*.c) \\\n                      $(wildcard ../lib/sdl2/src/video/dummy/*.c) \\')
s=s.replace('-I../lib/sdl2/include/ -DGL_GLEXT_PROTOTYPES','-I../lib/sdl2/include/ -DGL_GLEXT_PROTOTYPES -DSDL_VIDEO_DRIVER_DUMMY=1')
s=s.replace('LOCAL_MODULE       := main','LOCAL_MODULE       := pocketos_stk')
s=s.replace('$(wildcard ../src/*/*/*.cpp)','$(wildcard ../src/*/*/*.cpp) \\\n                      ../pocketos-fenix/guest.cpp')
s=s.replace('LOCAL_CFLAGS       := -I../lib/angelscript/include','LOCAL_CFLAGS       := -DPOCKETOS_STK_GUEST -I../pocketos-fenix/native -I../lib/angelscript/include')
s=s.replace('LOCAL_CFLAGS       := -I../pocketos-fenix/driver','LOCAL_CFLAGS       := -DPOCKETOS_STK_GUEST -I../pocketos-fenix/driver')
s=s.replace(' -DENABLE_SOUND   ','                  ')
p.write_text(s)
shutil.copyfile(root/"android/stk/guest.cpp",game/"pocketos-fenix/guest.cpp")
shutil.copytree(root/"android/native",game/"pocketos-fenix/native",dirs_exist_ok=True)
