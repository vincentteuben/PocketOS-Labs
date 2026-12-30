#!/usr/bin/env python3
"""Code-only pinned prerequisites for the native Neverball/FENIX guest."""
from pathlib import Path
import runpy
import subprocess as sp
import re
import sys

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/"build/android-fenix"
OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/"tools/neverball"))
from build import checkout, UPSTREAM, PIN, GL4ES, GL_PIN, AUDIO

# The upstream code is pinned; no external game levels, artwork, or audio.
source=OUT/"neverball"
checkout(source,UPSTREAM,PIN,"/*\n!/data/\n"+''.join(f"!*{ext}\n" for ext in sorted(AUDIO)))
checkout(OUT/"gl",GL4ES,GL_PIN,"/include/\n/LICENSE\n/COPYING\n")
checkout(OUT/"core","https://github.com/vincentteuben/PocketOS.git","fac3bce1d87224370fe5f2c042545f73f8de8db7","/src/graphics/\n/LICENSE\n")
pins={
 "sdl":("https://github.com/libsdl-org/SDL.git","fa24d868ac2f8fd558e4e914c9863411245db8fd"),
 "ttf":("https://github.com/libsdl-org/SDL_ttf.git","4a318f8dfaa1bb6f10e0c5e54052e25d3c7f3440"),
 "ft":("https://github.com/freetype/freetype.git","42608f77f20749dd6ddc9e0536788eaad70ea4b5"),
 "jpeg":("https://github.com/libjpeg-turbo/libjpeg-turbo.git","f29eda648547b36aa594c4116c7764a6c8a079b9"),
 "png":("https://github.com/pnggroup/libpng.git","f5e92d76973a7a53f517579bc95d61483bf108c0"),
}
for name,(url,pin) in pins.items():
    checkout(OUT/name,url,pin,"/*\n"+''.join(f"!*{ext}\n" for ext in sorted(AUDIO)))
# SDL runs only the dummy backend inside a bound service. Do not initialize
# org.libsdl.app Java Activity callbacks that this host deliberately lacks.
p=OUT/"sdl/src/core/android/SDL_android.c"
s=p.read_text()
old='    register_methods(env, "org/libsdl/app/SDLActivity", SDLActivity_tab, SDL_arraysize(SDLActivity_tab));'
if old in s:
    begin=s.index(old)
    end=s.index("    return JNI_VERSION_1_4;",begin)
    s=s[:begin]+"    Android_JNI_CreateKey_once();\n    Android_JNI_SetEnv(env);\n    SDL_SetMainReady();\n\n"+s[end:]
    p.write_text(s)
# Reuse the already accepted Labs FENIX patch (changes only a disposable tree).
(source/"data").mkdir(exist_ok=True)
sys.path.insert(0,str(ROOT/"tools/neverball/fenix"))
fenix=runpy.run_path(str(ROOT/"tools/neverball/fenix/build.py"))
fenix["patch"](source)
generated=fenix["generate"](OUT/"core",OUT/"generated")
# Bionic exposes PASS_MAX from limits.h; rename the private draw-pass enum.
for folder in ("ball","putt","share"):
    for file in (source/folder).rglob("*"):
        if file.suffix in (".c",".h"):
            original=file.read_bytes()
            patched=re.sub(rb"\bPASS_MAX\b",b"NB_DRAW_PASS_MAX",original)
            if patched!=original:file.write_bytes(patched)
# The CPU GL alias path is a FENIX feature, not a fake Emscripten target.
for name in ("share/glext.h","share/glext.c"):
    p=source/name
    p.write_text(p.read_text().replace("__EMSCRIPTEN__","POCKETOS_FENIX"))
p=source/"share/video.c"
s=p.read_text()
s=s.replace('#ifdef __EMSCRIPTEN__\n#include "adapter.h"\n#endif','#include "adapter.h"')
p.write_text(s)
if '#include "adapter.h"' not in s:raise RuntimeError("Missing native adapter include")
# The offline native stub lacks the event symbol referenced by ball/main.c.
p=source/"share/fetch_null.c"
s=p.read_text()
if "unsigned long FETCH_EVENT" not in s:
    p.write_text(s+"\nunsigned long FETCH_EVENT = (unsigned long) -1;\n")
p=source/"ball/main.c"
s=p.read_text()
if "nb_android_step()" not in s:
    s=s.replace("static void step(void *data)","extern int nb_android_step(void);\nstatic void step(void *data)")
    s=s.replace("    int running = loop();","    if (nb_android_step()) reset_game_clock=1;\n    int running = loop();")
    # Android controller input already comes from PocketOS's native contract.
    s=s.replace("    joy_init();","    /* PocketOS gamepad supplies keyboard and pointer events. */")
    s=s.replace("    joy_quit();","    /* No SDL Android joystick subsystem was created. */")
    # Keep the existing desktop main loop, audio backend and network disabled.
    p.write_text(s)
adapter=(ROOT/"tools/neverball/fenix/adapter.cpp").read_text()
adapter=adapter.replace('void nb_fenix_present(){','void nb_android_present(const uint16_t*,int,int);\nvoid nb_fenix_present(){')
adapter=adapter.replace("    triangles=submitted;submitted=0;++frames;","    triangles=submitted;submitted=0;++frames;\n    nb_android_present(pixels.data(),width,height);")
(OUT/"adapter.cpp").write_text(adapter)
sp.run(["sh","scripts/version.sh"],cwd=source,check=True)
mk=(source/"emscripten/ball.mk").read_text()
names=re.search(r"BALL_SRCS := \\\n(.*?)\n\n",mk,re.S).group(1).replace("\\","").split()
names=[n.replace("share/fetch_emscripten.c","share/fetch_null.c") for n in names]
paths=[source/n for n in names]
assert all(p.is_file() for p in paths),[str(p) for p in paths if not p.is_file()]
(OUT/"sources.cmake").write_text("set(NB_SOURCES\n"+''.join(f'  "{p}"\n' for p in paths)+")\n"+f'set(FENIX_SRC "{generated}")\n')
print("Prepared",len(paths),"native Neverball source files; no game data")
