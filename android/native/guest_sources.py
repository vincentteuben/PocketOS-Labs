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
    source = [doom / n.replace(".o", ".c") for n in objects if n != "doomgeneric_xlib.o"]
    shim = (root / "src/wolf/sdl_shim.cpp").read_text()
    for old, new in [('return "/";', 'return "./";'), ('strdup( "/save/" )', 'strdup( "./save/" )')]:
        if shim.count(old) != 1:
            raise SystemExit("Wolf shim source changed; review native paths")
        shim = shim.replace(old, new)
    # Quoted include "bridge.h" resolves through the original Labs include path.
    (out / "wolf-sdl.cpp").write_text(shim)
    def paths(name, items):
        return "set(" + name + "\n" + "".join('    "' + str(p) + '"\n' for p in items) + ")\n"
    manifest = paths("DOOM_SRC", [doom]) + paths("DOOM_SOURCES", source)
    manifest += paths("WOLF_SRC", [wolf / "src"]) + paths("SDL_INCLUDE", [sdl / "include"])
    manifest += paths("WOLF_SOURCES", engine_sources(wolf))
    (out / "guests.cmake").write_text(manifest)
