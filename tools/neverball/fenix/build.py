#!/usr/bin/env python3
"""Build a second, CPU-only Neverball target with pinned FENIX and Silk."""
import concurrent.futures
import sys
import shutil
import zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build as base
from extend import generate
from wasm_glue import patch_glue

ROOT=base.ROOT
HERE=Path(__file__).resolve().parent
PIN="fac3bce1d87224370fe5f2c042545f73f8de8db7"
CORE_URL="https://github.com/vincentteuben/PocketOS.git"

def patch(source):
    base.patch(source)
    p=source/"share/video.c"
    code=p.read_text()
    if "nb_fenix_present();" not in code:
        code=code.replace("#include <gl4esinit.h>", '#include "adapter.h"')
        code=code.replace("static SDL_GLContext  context;", "")
        code=code.replace("SDL_GL_GetDrawableSize(window, &video.device_w, &video.device_h);", "SDL_GetWindowSize(window, &video.device_w, &video.device_h);")
        start=code.index("    if (context)\n")
        end=code.index("    if (window)",start)
        code=code[:start]+code[end:]
        start=code.index("    int stereo  =",code.index("int video_mode"))
        end=code.index("        set_window_title(TITLE);",start)
        code=code[:start]+"""    int hmd=0;
    hmd_free();
    video_quit();
    config_set_d(CONFIG_REFLECTION, 0);
    config_set_d(CONFIG_SHADOW, 0);
    config_set_d(CONFIG_STEREO, 0);
    config_set_d(CONFIG_MULTISAMPLE, 0);
    config_set_d(CONFIG_HIGHDPI, 0);
    w=640; h=480;
    window=SDL_CreateWindow("", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w,h,0);
    if(window)
    {
        nb_fenix_reset();
"""+code[end:]
        code=code.replace("        SDL_GL_SetSwapInterval(vsync);","")
        start=code.index("        /* If GL supports multisample")
        end=code.index("        /* Set up HMD",start)
        code=code[:start]+code[end:]
        start=code.index("    /* If the mode failed, try it without stereo. */")
        end=code.index("    /* If THAT mode failed, punt. */",start)
        code=code[:start]+code[end:]
        code=code.replace("SDL_GL_SwapWindow(window);","nb_fenix_present();")
        p.write_text(code)
    p=source/"ball/main.c"
    code=p.read_text()
    if "nb_resume_clock" not in code:
        code=base.replace(code,"static void step(void *data)", """static int reset_game_clock;
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE void nb_resume_clock(void) { reset_game_clock=1; SDL_FlushEvent(SDL_WINDOWEVENT); }
#endif

static void step(void *data)""")
        code=base.replace(code,"Uint32 dt = (now - mainloop->now);","Uint32 dt = reset_game_clock ? 0 : (now - mainloop->now);\n        reset_game_clock=0;")
        # Keep the actual CPU framebuffer fixed; let CSS scale its presentation.
        start=code.index("    /* Since we are in the browser,")
        end=code.index("#endif", start)
        code=code[:start]+"    /* PocketOS FENIX: CSS scales the fixed 640x480 framebuffer. */\n"+code[end:]
        # Prefer shorter frame steps on slow CPU devices.
        code=code.replace("st_timer(0.001f * dt);","st_timer(0.001f * (dt > 100 ? 100 : dt));")
        p.write_text(code)
    p=source/"js/index.html"
    page=p.read_text()
    if "fenix-home" not in page:
        page=page.replace("75 levels · swipe to tilt · offline assets · silent build","75 levels · FENIX CPU · swipe to tilt · silent build")
        page=page.replace('<a class="labs-home" href="../">LABS</a>', '<button type="button" class="labs-home" id="fenix-home">HOME</button><span id="fenix-status"></span>')
        page=base.replace(page, '<canvas id="canvas" oncontextmenu="event.preventDefault()" tabindex="-1"></canvas>', '<canvas id="canvas" oncontextmenu="event.preventDefault()" tabindex="-1"></canvas><canvas id="fenix-shell" width="640" height="480" hidden></canvas>')
        page=base.replace(page,"</head>",'''<style>
          #fenix-shell { position:absolute; inset:0; margin:auto; width:100%; height:100%; object-fit:fill; touch-action:none; }
          #fenix-shell[hidden] {display:none!important}
          #fenix-home {border:1px solid #ffffff70;cursor:pointer}
          #fenix-status {color:white}
        </style></head>''')
        page=base.replace(page,"</body>",'<script src="silk.js"></script><script src="shell.js"></script></body>')
        page=base.replace(page, '<script async src="neverball.js"', '<script defer src="neverball.js"')
        p.write_text(page)
    # The upstream desktop shader calls are excluded from this Emscripten target.
    # All used fixed-function symbols have a unique prefix to prevent WebGL fallback.
    p=source/"emscripten/ball.mk"
    mk=p.read_text()
    if "NB_FENIX_OBJS" not in mk:
        mk=mk.replace("LDFLAGS := $(GL4ES_DIR)/lib/libGL.a","LDFLAGS := $(NB_FENIX_OBJS)")
        mk="".join(line for line in mk.splitlines(keepends=True) if "FULL_ES2=1" not in line)
        mk=mk.replace("$(CC) -o $@ $(BALL_OBJS) $(CFLAGS) $(EM_CFLAGS) $(LDFLAGS) $(EM_LDFLAGS)",'em++ -o $@ $(BALL_OBJS) -O2 $(EM_CFLAGS) $(LDFLAGS) $(EM_LDFLAGS)')
        mk=mk.replace("BALL_OBJS := $(BALL_SRCS:.c=.emscripten.o)", "CFLAGS += -include $(NB_FENIX_DIR)/gl_names.h -I$(NB_FENIX_DIR)\nBALL_OBJS := $(BALL_SRCS:.c=.emscripten.o)")
        mk=mk.replace("_main,_push_user_event,_config_set", "_main,_push_user_event,_config_set,_nb_resume_clock")
        p.write_text(mk)

def shell(core,work,out):
    src=core/"src"
    dirs=("core","drivers","services","resources","graphics","runtime","vm","silk")
    sources=sorted(p for d in dirs for p in (src/d).rglob("*.cpp"))
    sources += [src/"apps"/name/(name+".cpp") for name in ("launcher","hello_world","fountain","theme")]
    sources += [HERE/"launcher.cpp"]
    objects=work/"shell-objects"
    objects.mkdir(exist_ok=True)
    def compile(item):
        i,p=item
        o=objects/f"{i:03d}-{p.stem}.o"
        base.run(["em++","-std=c++17","-O2","-I",str(HERE),"-I",str(src),"-c",str(p),"-o",str(o)])
        return str(o)
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        objs=list(pool.map(compile,enumerate(sources)))
    base.run(["em++","-O2",*objs,"--no-entry","-sMODULARIZE=1","-sEXPORT_NAME=createNeverballSilk","-sSINGLE_FILE=1",
        "-sALLOW_MEMORY_GROWTH=1","-sINITIAL_MEMORY=33554432","-o",str(out/"silk.js")])
    shutil.copyfile(HERE/"shell.js",out/"shell.js")

def main():
    work=ROOT/"build/neverball-fenix"
    work.mkdir(parents=True,exist_ok=True)
    source=work/"upstream"
    gl=work/"gl4es-headers"
    core=work/"pocketos"
    base.checkout(source,base.UPSTREAM,base.PIN,base.SPARSE)
    base.checkout(gl,base.GL4ES,base.GL_PIN,"/include/\n/LICENSE\n/COPYING\n")
    base.checkout(core,CORE_URL,PIN,"/src/\n/LICENSE\n")
    generated=generate(core,work/"generated")
    patch(source)
    base.asset_zip(source)
    for name,p in (("adapter",HERE/"adapter.cpp"),("fenix",generated/"fenix3d.cpp")):
        base.run(["em++","-O3","-std=c++17","-I",str(gl/"include"),"-I",str(generated),"-c",str(p),"-o",str(work/(name+".o"))])
    base.run(["make","-j"+base.JOBS,"-f","emscripten/ball.mk","BUILD=release",
        "GL4ES_DIR="+str(gl),"NB_FENIX_DIR="+str(HERE),"NB_FENIX_OBJS="+str(work/"adapter.o")+" "+str(work/"fenix.o"),
        "PACKAGE_BASE_URL=packages/","js/neverball.js"],source)
    out=ROOT/"build/web/neverball-fenix"
    out.mkdir(parents=True,exist_ok=True)
    for name in ("index.html","neverball.js","neverball.wasm","neverball.data","neverball.webmanifest","favicon.svg","anim.jpg"):
        shutil.copyfile(source/"js"/name,out/name)
    shutil.copytree(source/"js/icons",out/"icons",dirs_exist_ok=True)
    shutil.copytree(source/"doc/legal",out/"licenses",dirs_exist_ok=True)
    shutil.copyfile(source/"LICENSE.md",out/"LICENSE.md")
    (out/"packages").mkdir(exist_ok=True)
    (out/"packages/available-packages.txt").write_text("")
    shell(core,work,out)
    patch_glue(out)
    (out/"NOTICE.txt").write_text(f"Neverball {base.PIN}\nPocketOS RC1 / FENIX / Silk {PIN}\n"
        "CPU-only software rendering; Canvas2D presentation. GL4ES headers only.\n"
        "Labs material extension; no reflection, shadow, HMD, environment mapping or point sprites. Silent build.\n"
        "Source and licenses: neverball-source.zip.\n")
    archive=out/"neverball-source.zip"
    base.source_zip(source,gl,archive)
    with zipfile.ZipFile(archive,"a",zipfile.ZIP_DEFLATED) as z:
        for folder,prefix in ((HERE,"labs/tools/neverball/fenix"),(core/"src","pocketos/src"),(work/"generated","generated")):
            for p in folder.rglob("*"):
                if p.is_file() and "__pycache__" not in p.parts:
                    z.write(p,prefix+"/"+str(p.relative_to(folder)))
        z.write(core/"LICENSE","pocketos/LICENSE")
    assert archive.stat().st_size<100*1024*1024
    print("FENIX target:",out)
if __name__=="__main__":
    main()
