"""One authoritative map of Labs application inputs, outputs and preview links."""
from dataclasses import dataclass
from fnmatch import fnmatchcase
from pathlib import PurePosixPath
import re

@dataclass(frozen=True)
class App:
    inputs: tuple[str, ...]
    outputs: tuple[str, ...]
    required: tuple[str, ...]
    links: tuple[tuple[str, str], ...]
    emsdk: str = "3.1.74"
    specialist: bool = False

PIN = ("tools/build_koper.py",)
HELPER = PIN + ("tools/build_riddim.py",)
PCM = ("web/riddim-native/pcm-direct.js", "web/arcade-controls.js")
ARCADE = PCM + ("tests/arcade_web_test.cjs",)
FENIX = ("tools/neverball/fenix/*",)
ROOT_FILES = ("index.html", "style.css", "audio.js", "iwad.js", "app.js",
              "manifest.webmanifest", "engine.js", "default-iwad.json", "source.zip", "demo")
APPS = {
    "doom": App(
        ("src/web/*", "src/apps/doomlab/*", "src/worker/*", "src/runtime/boot_identity.h",
         "src/runtime/euid.h", "tools/build_web.py", "tools/build_engine.py", "tools/shareware.py",
         "assets/doom-shareware/*", "web/index.html", "web/style.css", "web/audio.js",
         "web/iwad.js", "web/app.js", "web/manifest.webmanifest", "tests/bridge_test.cpp",
         "tests/web_*", "tests/wad_cache_test.cjs", "licenses/GPL-2.0.txt"),
        ROOT_FILES, ("index.html", "engine.js", "source.zip", "default-iwad.json", "demo/DOOM1.WAD"), ()),
    "riddim": App(
        HELPER + ("src/apps/riddim_live/*", "src/riddim_host/*", "web/riddim/*", "web/riddim-entry/*",
                  "web/riddim-native/*", "tests/riddim_*", "tools/riddim_bank.cjs"),
        ("riddim", "riddim-native", "riddim-prototype"),
        ("riddim/index.html", "riddim-native/index.html", "riddim-native/engine.js", "riddim-prototype/index.html"),
        (("riddim/", "RIDDIM"), ("riddim-prototype/", "Web prototype"))),
    "rizzista": App(
        PIN+("src/apps/koper/*", "src/koper_host/*", "web/koper/*", "tests/koper/*",
             "examples/koper/*", "tools/draw_example_board.py"),
        ("rizzista",), ("rizzista/index.html", "rizzista/classic.html"), (("rizzista/", "RIZZISTA"),)),
    "hekta": App(
        PIN+("src/apps/hekta/*", "src/hekta_host/*", "web/hekta/*", "tests/hekta/*",
             "tools/build_hekta.py", "tools/hekta_crown.py"),
        ("hekta",), ("hekta/index.html", "hekta/engine.js"), (("hekta/", "HEKTA"),)),
    "gravitom": App(
        HELPER+PCM+("src/apps/gravitom/*", "src/gravitom_host/*", "web/gravitom/*",
                   "tests/gravitom/*", "tools/build_gravitom.py", "src/apps/casibari/sound.h"),
        ("gravitom",), ("gravitom/index.html", "gravitom/engine.js"), (("gravitom/", "GRAVITOM"),)),
    "casibari": App(
        HELPER+ARCADE+("src/apps/casibari/*", "src/casibari_host/*", "web/casibari/*",
                   "tests/casibari*", "tools/build_casibari.py", "doc/CASIBARI-CONTRACT.md"),
        ("casibari",), ("casibari/index.html", "casibari/engine.js"), (("casibari/", "CASIBARI"),)),
    "yuana": App(
        PIN+ARCADE+("src/apps/yuana/*", "src/yuana_host/*", "web/yuana/*", "tests/yuana/*",
                "tools/build_yuana.py", "doc/YUANA-CONTRACT.md"),
        ("yuana",), ("yuana/index.html", "yuana/engine.js"), (("yuana/", "YUANA"),)),
    "hellyard": App(
        PIN+PCM+("src/apps/hellyard/*", "src/hellyard_host/*", "web/hellyard/*", "tests/hellyard/*",
                 "tools/build_hellyard.py", "tools/build_yuana.py", "doc/HELLYARD-CONTRACT.md"),
        ("hellyard",), ("hellyard/index.html",), (("hellyard/", "HELLYARD"),)),
    "wolf": App(
        ("src/wolf/*", "src/web/pocket_os_settings.h", "src/runtime/boot_identity.h",
         "src/runtime/euid.h", "web/wolf/*", "web/style.css", "tests/wolf/*",
         "tools/build_wolf.py", "tools/build_web.py", "tools/shareware.py",
         "assets/wolf3d-shareware/NOTICE.md", "licenses/GPL-2.0.txt"),
        ("wolf",), ("wolf/index.html", "wolf/engine.js", "wolf/source.zip"), (("wolf/", "Wolfenstein (own ZIP)"),)),
    "neverball": App(
        ("tools/neverball/*", "tests/neverball/*"),
        ("neverball", "neverball-fenix"),
        ("neverball/index.html", "neverball/neverball.wasm", "neverball-fenix/index.html", "neverball-fenix/neverball.wasm"),
        (("neverball/", "Neverball"), ("neverball-fenix/", "Neverball · FENIX"))),
    # Native app source is genuinely shared with the single-Core integration.
    # Their standalone frontends and game-engine release jobs remain independent.
    "allinone": App(
        PIN+("src/allinone/*", "src/allinone_engines/*", "tools/allinone_engines/*",
             "tools/build_allinone.py", "web/allinone/*", "tests/allinone/*",
             "tests/allinone_engines/*", "src/runtime/boot_identity.h", "src/runtime/euid.h",
             "src/apps/casibari/*", "src/apps/gravitom/*", "src/apps/hekta/*",
             "src/apps/koper/*", "src/apps/riddim_live/*", "src/apps/yuana/*", "src/apps/hellyard/*", "src/apps/raith_arcade/*",
             "web/hellyard/*.webp", "web/hellyard/link.js", "web/hellyard/meet.js", "tools/build_hellyard.py", "tools/build_yuana.py",
             "examples/koper/*", "tools/riddim_bank.cjs", "web/riddim-native/pcm-direct.js",
             "src/web/web_sound.c", "src/wolf/bridge.h", "src/wolf/engine_glue.cpp",
             "src/wolf/sdl_shim.cpp", "src/wolf/unpack.cpp", "src/wolf/blast/*",
             "tools/build_web.py", "tools/build_wolf.py", "web/audio.js", "licenses/GPL-2.0.txt"),
        ("allinone",), ("allinone/index.html", "allinone/engine.js", "allinone/source.zip",
            "allinone/CORE_PIN.txt", "allinone/pcm-direct.js", "allinone/hellyard.js",
            "allinone/hellyard-assets/yard.webp", "allinone/hellyard-assets/yard4.webp",
            "allinone/hellyard-assets/link.js", "allinone/hellyard-assets/meet.js",
            "allinone/engines/doom.js", "allinone/engines/doom.wasm",
            "allinone/engines/wolf.js", "allinone/engines/wolf.wasm",
            "allinone/engines/classic-source.zip"), (("allinone/", "ALL IN ONE"),)),
    # These use the existing independent STK release workflows on main.
    # A sprint preview uses its isolated equivalent, never recompiles other apps.
    "stk-probe": App(
        FENIX+("tools/supertuxkart/driver/*", "tools/supertuxkart/quality/*",
               "tools/supertuxkart/driver-fast.sh", "tools/supertuxkart/prepare.sh",
               "tools/supertuxkart/probe.html", "tests/supertuxkart/driver_*"),
        ("supertuxkart-fenix-probe",), ("supertuxkart-fenix-probe/index.html", "supertuxkart-fenix-probe/driver-fast.wasm"),
        (("supertuxkart-fenix-probe/", "SuperTuxKart · FENIX probe"),), specialist=True),
    "stk-race": App(
        FENIX+("tools/supertuxkart/*", "tests/supertuxkart/*"),
        ("supertuxkart-fenix-race",), ("supertuxkart-fenix-race/index.html", "supertuxkart-fenix-race/supertuxkart.wasm",
          "supertuxkart-fenix-race/game.data", "supertuxkart-fenix-race/source.tar.gz",
          "supertuxkart-fenix-race/asset-licenses.zip"),
        (("supertuxkart-fenix-race/", "SuperTuxKart · FENIX"),), emsdk="4.0.7", specialist=True),
}
# Broad shared build recipes are explicitly shared; app source trees are not.
SHARED_ALL = ("LICENSE", "NOTICE.md", "build.sh")
OWNER_ID = 1383650

def affected(paths, *, include_specialists=True):
    paths = tuple(paths)
    common = any(fnmatchcase(p, pattern) for p in paths for pattern in SHARED_ALL)
    return [name for name, app in APPS.items() if (include_specialists or not app.specialist)
            and (common or any(fnmatchcase(p, pattern) for p in paths for pattern in app.inputs))]

def owns(name, path):
    return PurePosixPath(path).parts[0] in APPS[name].outputs if PurePosixPath(path).parts else False

def preview_slug(branch):
    # A single branch component is its own collision-free stable URL.
    match = re.fullmatch(r"sprint/([a-z0-9][a-z0-9-]{0,47})", branch or "")
    return match.group(1) if match else None

def matrix(names):
    return {"include": [{"app": name, "emsdk": APPS[name].emsdk} for name in names]}
