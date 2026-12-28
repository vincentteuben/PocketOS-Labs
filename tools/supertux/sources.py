"""Pinned sources of the SuperTux build. Nothing is fetched by tag or branch."""
from pathlib import Path
from typing import NamedTuple
import os
import subprocess

ROOT = Path(__file__).resolve().parents[2]
JOBS = min(4, os.cpu_count() or 2)


class Source(NamedTuple):
    name: str
    url: str
    pin: str
    folder: str
    sparse: str = ""


def github(name):
    return f"https://github.com/{name}.git"


SUPERTUX = Source("SuperTux 0.6.3", github("SuperTux/supertux"),
                  "c1ddb4f28c54de77f07aa9965231a91c0ed06708", "upstream")
POCKETOS = Source("PocketOS RC1", github("vincentteuben/PocketOS"),
                  "fac3bce1d87224370fe5f2c042545f73f8de8db7", "pocketos", "/src/\n/LICENSE\n")
# The libraries SuperTux 0.6.3 itself pins as submodules.
LIBRARIES = (
    Source("tinygettext", github("SuperTux/tinygettext"),
           "355659015e557749f6b514881c3a35d44d6e5f57", "upstream/external/tinygettext"),
    Source("Squirrel", github("albertodemichelis/squirrel"),
           "dda695e95f221b5e038796eab1f13d734dbd7270", "upstream/external/squirrel"),
    Source("sexp-cpp", github("SuperTux/sexp-cpp"),
           "6018831abc1e5d5020c7b62f99962806dacf4c9f", "upstream/external/sexp-cpp"),
    Source("PhysicsFS", github("SuperTux/physfs"),
           "36504d7207df8a93e6f36e016c47fbfabb8e1ed8", "upstream/external/physfs"),
    Source("SDL_ttf", github("SuperTux/SDL_ttf"),
           "8324741c73f15f85a1da96d05bb8362c0f57dabd", "upstream/external/SDL_ttf",
           "/SDL_ttf.c\n/SDL_ttf.h\n/COPYING.txt\n"),
    # The version of Emscripten 3.1.74, compiled here because its ready-made port
    # does not support WebAssembly longjmp.
    Source("SDL_image 2.6.0", github("libsdl-org/SDL_image"),
           "7b3347c0d90d1f1e9cc4e06e145432697ca4e68f", "sdl-image",
           "/IMG*.c\n/*.h\n/LICENSE.txt\n"),
    # Emscripten 3.1.74 ships the matching Boost 1.83 headers.
    Source("Boost.Filesystem 1.83", github("boostorg/filesystem"),
           "e65ddb6ef21697970f7d1438f7a46c5233940059", "boost-filesystem", "/src/\n"),
    Source("GLM 1.0.1", github("g-truc/glm"),
           "0af55ccecd98d4e5a8d1fad7de25ba429d60e863", "glm", "/glm/\n/copying.txt\n"),
)
ALL = (SUPERTUX, *LIBRARIES, POCKETOS)


def run(args, cwd=None, **kwargs):
    print("+", " ".join(map(str, args))[:300], flush=True)
    subprocess.run(list(map(str, args)), cwd=cwd, check=True, **kwargs)


def head(path):
    return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=path, text=True).strip()


def checkout(source, work):
    path = work / source.folder
    if (path / ".git").exists():
        if head(path) != source.pin:
            raise RuntimeError(f"Unexpected checkout: {path}")
        return path
    path.mkdir(parents=True, exist_ok=True)
    run(["git", "init", "-q"], path)
    run(["git", "remote", "add", "origin", source.url], path)
    run(["git", "fetch", "-q", "--depth=1", "--filter=blob:none", "origin", source.pin], path)
    if source.sparse:
        run(["git", "sparse-checkout", "set", "--no-cone", "--stdin"], path,
            input=source.sparse, text=True)
    run(["git", "checkout", "-q", "--detach", source.pin], path)
    if head(path) != source.pin:
        raise RuntimeError(f"Pin verification failed: {source.name}")
    return path
