"""Generate native-only engine manifests from the existing Labs code pins."""
import re
from pathlib import Path
from build_web import checkout
from build_engine import PIN as DOOM_PIN, URL as DOOM_URL
from build_wolf import ENGINE_PIN, SDL_PIN, engine_sources

def prepare_guests(root, out):
    doom = checkout(out / "doomgeneric", DOOM_URL, DOOM_PIN) / "doomgeneric"
    wolf = checkout(out / "intenseflow", "https://github.com/fabiangreffrath/wolf4sdl.git", ENGINE_PIN)
    sdl = checkout(out / "sdl3", "https://github.com/libsdl-org/SDL.git", SDL_PIN)
    make = (doom / "Makefile").read_text()
    objects = re.search(r"^SRC_DOOM\s*=\s*(.+)$", make, re.M).group(1).split()
    source = [doom / n.replace(".o", ".c") for n in objects if n not in ("doomgeneric_xlib.o", "i_sound.o")]
    sound = (root / "src/web/web_sound.c").read_text()
    a, b = sound.index("EM_JS( int, audio_start"), sound.index("void I_InitSound")
    sound = sound[:a] + """int audio_start(int,int,const void*,int,int,int);
void audio_stop(int);
int audio_playing(int);
void audio_params(int,int,int);
static void music_register(const void* p,int n){(void)p;(void)n;}
static void music_start(int looping){(void)looping;}
static void music_stop(void){}
static int music_playing(void){return 0;}
static void music_volume(int v){(void)v;}
static void music_pause(void){}
static void music_resume(void){}

""" + sound[b:]
    sound = sound.replace("#include <emscripten.h>\n", "")
    (out / "doom-sound.c").write_text(sound)
    source.append(out / "doom-sound.c")
    shim = (root / "src/wolf/sdl_shim.cpp").read_text()
    for old, new in [('return "/";', 'return "./";'), ('strdup( "/save/" )', 'strdup( "./save/" )')]:
        if shim.count(old) != 1:
            raise SystemExit("Wolf shim source changed; review native paths")
        sound = (root / "src/web/web_sound.c").read_text()
    a, b = sound.index("EM_JS( int, audio_start"), sound.index("void I_InitSound")
    sound = sound[:a] + """int audio_start(int,int,const void*,int,int,int);
void audio_stop(int);
int audio_playing(int);
void audio_params(int,int,int);
static void music_register(const void* p,int n){(void)p;(void)n;}
static void music_start(int looping){(void)looping;}
static void music_stop(void){}
static int music_playing(void){return 0;}
static void music_volume(int v){(void)v;}
static void music_pause(void){}
static void music_resume(void){}

""" + sound[b:]
    sound = sound.replace("#include <emscripten.h>\n", "")
    (out / "doom-sound.c").write_text(sound)
    source.append(out / "doom-sound.c")
    shim = shim.replace(old, new)
    # Quoted include "bridge.h" resolves through the original Labs include path.
    (out / "wolf-sdl.cpp").write_text(shim)
    def paths(name, items):
        return "set(" + name + "\n" + "".join('    "' + str(p) + '"\n' for p in items) + ")\n"
    manifest = paths("DOOM_SRC", [doom]) + paths("DOOM_SOURCES", source)
    manifest += paths("WOLF_SRC", [wolf / "src"]) + paths("SDL_INCLUDE", [sdl / "include"])
    manifest += paths("WOLF_SOURCES", engine_sources(wolf))
    (out / "guests.cmake").write_text(manifest)
