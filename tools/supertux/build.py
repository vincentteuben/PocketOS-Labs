#!/usr/bin/env python3
"""Build the original SuperTux as a CPU-drawn PocketOS Labs app."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import zipfile

import assets
import patches
import sources
from sources import ROOT, run

HERE = Path(__file__).resolve().parent
WORK = ROOT / "build/supertux"
OUT = ROOT / "build/web/supertux"
NEVERBALL = ROOT / "tools/neverball/fenix"
# WebAssembly exceptions work in Safari from version 15.2.
EXCEPTIONS = ["-fwasm-exceptions", "-sSUPPORT_LONGJMP=wasm"]
PORTS = ["-sUSE_SDL=2", "-sUSE_FREETYPE=1", "-sUSE_LIBPNG=1", "-sUSE_LIBJPEG=1",
         "-sUSE_VORBIS=1", "-sUSE_OGG=1", "-sUSE_ZLIB=1", "-sUSE_BOOST_HEADERS=1"]
STAMP = (2026, 1, 1, 0, 0, 0)


def write(path, text):
    """Write only real changes, so a rebuild compiles only what changed."""
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def prepare(upstream):
    """Make the changed copy of the engine source; the checkout stays clean."""
    engine = WORK / "engine"
    for path in sorted((upstream / "src").rglob("*")):
        if path.is_file():
            name = path.relative_to(upstream).as_posix()
            text = path.read_text(errors="surrogateescape")
            if name in patches.ENGINE:
                text = patches.ENGINE[name](text)
            target = engine / name
            target.parent.mkdir(parents=True, exist_ok=True)
            data = text.encode(errors="surrogateescape")
            if not target.exists() or target.read_bytes() != data:
                target.write_bytes(data)
    for name in ("labs.hpp", "labs.cpp"):
        write(engine / "src" / name, (HERE / name).read_text())
    write(engine / "generated/version.h", '#pragma once\n#define PACKAGE_VERSION "0.6.3"\n#define SUPERTUX_BUILD_NUMBER ""\n')
    write(engine / "generated/config.h", """#pragma once
#define PACKAGE_NAME "supertux2"
#define INSTALL_SUBDIR_BIN "games"
#define INSTALL_SUBDIR_SHARE "share/games/supertux2"
#define ICONV_CONST
#define BUILD_DATA_DIR "/data"
#define BUILD_CONFIG_DATA_DIR "/data"
#define ENABLE_TOUCHSCREEN_SUPPORT
#define REMOVE_QUIT_BUTTON
""")
    write(engine / "generated/tinygettext_Export.h", "#pragma once\n#define TINYGETTEXT_API\n")
    return engine


def compile_all(units, folder):
    """Compile (source, flags) pairs in parallel, skipping up-to-date objects."""
    folder.mkdir(parents=True, exist_ok=True)

    def compile_one(item):
        index, (path, flags) = item
        target = folder / f"{index:03d}-{path.stem}.o"
        depend = target.with_suffix(".d")
        command = target.with_suffix(".cmd")
        compiler = "em++" if path.suffix == ".cpp" else "emcc"
        args = [compiler, "-O2", "-w", *flags, "-MMD", "-MF", str(depend), "-c", str(path), "-o", str(target)]
        if target.exists() and depend.exists() and command.exists() and command.read_text() == " ".join(args):
            names = depend.read_text().replace("\\\n", " ").split(":", 1)[1].split()
            if all(Path(name).exists() and Path(name).stat().st_mtime <= target.stat().st_mtime for name in names):
                return target
        if subprocess.run(args).returncode:
            return None
        command.write_text(" ".join(args))
        return target

    print(f"Compiling {len(units)} files", flush=True)
    with ThreadPoolExecutor(max_workers=sources.JOBS) as pool:
        objects = list(pool.map(compile_one, enumerate(units)))
    failed = [str(unit[0]) for unit, target in zip(units, objects) if target is None]
    if failed:
        raise RuntimeError("Not compiled: " + ", ".join(failed))
    return objects


def game(upstream, engine, boost, glm, image):
    external = upstream / "external"
    include = [f"-I{path}" for path in (
        engine / "generated", engine / "src", external / "findlocale", external / "obstack",
        external / "sexp-cpp/include", external / "SDL_SavePNG", external / "partio_zip",
        external / "tinygettext/include", external / "squirrel/include", external / "physfs/src",
        external / "SDL_ttf", upstream / "mk/emscripten/AL", glm, image)]
    common = [*EXCEPTIONS, *PORTS]
    cpp = ["-std=c++17", *common, *include]
    units = [(path, [*cpp, "-DRELEASE", "-DGLM_ENABLE_EXPERIMENTAL"]) for path in sorted((engine / "src").rglob("*.cpp"))
             if not {"gl", "ppc"} & set(path.relative_to(engine / "src").parts)]
    units += [(path, [*cpp, "-DSEXP_USE_LOCALE"]) for path in sorted((external / "sexp-cpp/src").glob("*.cpp"))]
    units += [(path, [*cpp, "-DHAVE_SDL"]) for path in sorted((external / "tinygettext/src").glob("*.cpp"))]
    units += [(path, cpp) for folder in ("squirrel", "sqstdlib")
              for path in sorted((external / "squirrel" / folder).glob("*.cpp"))]
    units += [(external / "partio_zip/zip_manager.cpp", cpp)]
    units += [(path, [*cpp, "-DBOOST_FILESYSTEM_SOURCE", "-DBOOST_FILESYSTEM_NO_CXX20_ATOMIC_REF"])
              for path in sorted((boost / "src").glob("*.cpp")) if "windows" not in path.name]
    units += [(path, [*common, *include]) for path in (
        external / "findlocale/findlocale.c", external / "obstack/obstack.c",
        external / "SDL_SavePNG/savepng.c", external / "SDL_ttf/SDL_ttf.c",
        *sorted((external / "physfs/src").glob("*.c")))]
    units += [(path, [*common, *include, "-DLOAD_PNG", "-DLOAD_JPG"]) for path in sorted(image.glob("IMG*.c"))
              if path.name != "IMG_WIC.c"]
    objects = compile_all(units, WORK / "objects")
    run(["em++", "-O2", *common, *objects, "-lopenal",
         "-sMODULARIZE=1", "-sEXPORT_NAME=createSuperTux", "-sENVIRONMENT=web",
         "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=134217728", "-sSTACK_SIZE=1048576",
         "-sFORCE_FILESYSTEM=1", "-sINVOKE_RUN=0",
         "-sEXPORTED_FUNCTIONS=_main,_labs_pause,_labs_state,_labs_finish_level",
         "-sEXPORTED_RUNTIME_METHODS=FS,callMain,UTF8ToString",
         "-o", OUT / "supertux.js"])


def silk(core):
    """The pinned PocketOS Core and Silk launcher, as Labs builds it for Neverball."""
    host = WORK / "silk/launcher.cpp"
    write(host, patches.silk((NEVERBALL / "launcher.cpp").read_text()))
    source = core / "src"
    folders = ("core", "drivers", "services", "resources", "graphics", "runtime", "vm", "silk")
    files = sorted(path for folder in folders for path in (source / folder).rglob("*.cpp"))
    files += [source / "apps" / name / f"{name}.cpp" for name in ("launcher", "hello_world", "fountain", "theme")]
    flags = ["-std=c++17", f"-I{NEVERBALL}", f"-I{source}"]
    objects = compile_all([(path, flags) for path in [*files, host]], WORK / "silk-objects")
    run(["em++", "-O2", *objects, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createSuperTuxSilk",
         "-sSINGLE_FILE=1", "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=33554432",
         "-sEXPORTED_RUNTIME_METHODS=HEAPU16", "-o", OUT / "silk.js"])


def add(archive, name, data):
    entry = zipfile.ZipInfo(name, STAMP)
    # Pictures and music are already compressed; stored music can also be streamed.
    packed = name.endswith((".png", ".jpg", ".ogg"))
    archive.writestr(entry, data, zipfile.ZIP_STORED if packed else zipfile.ZIP_DEFLATED)


def data_file(upstream):
    names = assets.select(upstream)
    listing = assets.manifest(upstream, names)
    data = upstream / "data"
    target = OUT / "supertux.zip"
    with zipfile.ZipFile(target, "w") as archive:
        for name in names:
            if name == "levels/misc/menu.stl.in":
                add(archive, "levels/misc/menu.stl", patches.menu_level((data / name).read_text()).encode())
            else:
                add(archive, name, (data / name).read_bytes())
    write(OUT / "ASSETS.json", json.dumps(listing, indent=1, ensure_ascii=False) + "\n")
    print(f"{len(names)} files, {target.stat().st_size / 1e6:.1f} MB")
    return target


def page(data):
    digest = hashlib.sha256(data.read_bytes()).hexdigest()
    text = patches.replace((HERE / "index.html").read_text(), "@DATA_SHA256@", digest)
    write(OUT / "index.html", patches.replace(text, "@DATA_BYTES@", str(data.stat().st_size)))
    shutil.copyfile(HERE / "shell.js", OUT / "shell.js")


def source_archive(upstream, boost, glm, image, core):
    """Complete corresponding source; the game data is already in supertux.zip."""
    folders = [(upstream / "src", "upstream/src"), (upstream / "external", "upstream/external"),
               (upstream / "mk/emscripten/AL", "upstream/mk/emscripten/AL"),
               (WORK / "engine", "engine"), (boost, "boost-filesystem"), (glm, "glm"), (image, "sdl-image"),
               (core / "src", "pocketos/src"), (HERE, "labs/tools/supertux"),
               (NEVERBALL, "labs/tools/neverball/fenix")]
    files = [(upstream / "LICENSE.txt", "LICENSE.txt"), (upstream / "README.md", "upstream/README.md"),
             (upstream / "CMakeLists.txt", "upstream/CMakeLists.txt"), (core / "LICENSE", "pocketos/LICENSE"),
             (ROOT / "build.sh", "labs/build.sh"), (ROOT / "doc/SUPERTUX.md", "labs/doc/SUPERTUX.md")]
    for folder, name in folders:
        files += [(path, f"{name}/{path.relative_to(folder).as_posix()}") for path in sorted(folder.rglob("*"))
                  if path.is_file() and not {".git", "__pycache__"} & set(path.parts)]
    with zipfile.ZipFile(OUT / "supertux-source.zip", "w") as archive:
        for path, name in files:
            add(archive, name, path.read_bytes())


def notices(upstream):
    shutil.copyfile(upstream / "LICENSE.txt", OUT / "LICENSE.txt")
    shutil.copyfile(upstream / "data/AUTHORS", OUT / "AUTHORS.txt")
    shutil.copyfile(upstream / "data/ACKNOWLEDGEMENTS.txt", OUT / "ACKNOWLEDGEMENTS.txt")
    pins = "\n".join(f"- {source.name}: {source.url} @ {source.pin}" for source in sources.ALL)
    write(OUT / "NOTICE.txt", f"""SuperTux 0.6.3, Copyright (c) 2003-2021 SuperTux Devel Team
https://www.supertux.org/

This is a modified build by Team Dushi for PocketOS Labs. It is not an
official SuperTux release and is not endorsed by the SuperTux team.

Engine and this build: GNU GPL version 3 or later, see LICENSE.txt.
Pictures, levels, music and sounds: GPL and/or Creative Commons licences.
AUTHORS.txt has the makers' own list, ASSETS.json the note for every file.
Libraries: ACKNOWLEDGEMENTS.txt.

Changed: CPU drawing into a 640x480 RGB565 screen, HOME/pause, saving in the
browser, and a menu without add-ons, editor and donation page. The title level
does not play the Christmas song and has its logo a little lower. Included: the Icy Island world. The exact
changes are in labs/tools/supertux/patches.py in supertux-source.zip.
All other game files are unchanged.

Sources:
{pins}
""")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    folders = {source.name: sources.checkout(source, WORK) for source in sources.ALL}
    upstream = folders[sources.SUPERTUX.name]
    boost, glm, image = (WORK / name for name in ("boost-filesystem", "glm", "sdl-image"))
    core = folders[sources.POCKETOS.name]
    engine = prepare(upstream)
    page(data_file(upstream))
    notices(upstream)
    game(upstream, engine, boost, glm, image)
    silk(core)
    source_archive(upstream, boost, glm, image, core)
    print("SuperTux:", OUT)


if __name__ == "__main__":
    main()
