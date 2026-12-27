#!/bin/sh
# Compile the original game. This is a build-only milestone, not a release.
# No asset archives, music, or tracks are downloaded or bundled.
set -eu
. "$(dirname "$0")/prepare.sh"
mode=${1:-all}
case "$mode" in all|deps|game);; *) exit 2;; esac
if [ "$mode" != game ]; then
# Reuse the pinned GPL web port's reviewed dependency recipe, stopping before
# its game/data stages. Checking the marker makes an upstream change fail closed.
recipe="$OUT/dep-recipe"
mkdir -p "$recipe"
git -C "$STK_CODE" show "$STK_PIN:wasmgame/ports.sh" > "$recipe/ports.sh"
git -C "$STK_CODE" show "$STK_PIN:wasmgame/build.sh" > "$recipe/upstream-build.sh"
python3 - "$recipe" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=(p/"upstream-build.sh").read_text()
assert s.count("\n# The game.\n")==1
(p/"deps-only.sh").write_text(s.split("\n# The game.\n")[0]+"\n")
PY
JOBS=${JOBS:-4} sh "$recipe/deps-only.sh" "$OUT"
fi
if [ "$mode" = deps ]; then exit 0; fi
if [ "$mode" = game ]; then
    # Fresh runner/cache hit: only prepare the pinned SDL port.
    mkdir -p "$OUT/dep-recipe"
    git -C "$STK_CODE" show "$STK_PIN:wasmgame/ports.sh" > "$OUT/dep-recipe/ports.sh"
    . "$OUT/dep-recipe/ports.sh"
    port sdl2 libsdl-org/SDL release-2.32.0 SDL-release-2.32.0 https://github.com/libsdl-org/SDL/archive/release-2.32.0.zip
fi
# Never mutate the pinned checkout or accepted Neverball source.
game="$OUT/game-src"
mkdir -p "$game"
rsync -a --delete --exclude=.git "$STK_CODE/" "$game/"
# CMake checks that this directory exists even when CHECK_ASSETS is OFF.
# No game data is needed to compile.
mkdir -p "$game/data"
python3 tools/supertuxkart/overlay.py "$game" "$ROOT" "$FENIX" "$GL_HEADERS"
emcmake cmake -S "$game" -B "$OUT/game-build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DSTK_WASM_PREFIX="$OUT/deps" -DNO_SHADERC=on -DCHECK_ASSETS=off
# Fail early if upstream CMake overrides the adapter's required language level.
python3 - "$OUT/game-build/compile_commands.json" <<'PYTHON'
import json, shlex, sys
from pathlib import Path
entries = json.load(open(sys.argv[1]))
for name in ("CFenixDriver.cpp", "adapter.cpp", "fenix3d.cpp"):
    matches = [e for e in entries if Path(e["file"]).name == name and
               "stkirrlicht" in e.get("command", " ".join(e.get("arguments", [])))]
    assert len(matches) == 1, (name, len(matches))
    e = matches[0]
    flags = e.get("arguments") or shlex.split(e["command"])
    standards = [f for f in flags if f.startswith("-std=")]
    assert standards and standards[-1] in ("-std=c++17", "-std=gnu++17"), (name, standards)
    print("FAST compile standard:", name, standards[-1], flush=True)
PYTHON
cmake --build "$OUT/game-build" --target supertuxkart -j "${JOBS:-4}"
test -s "$OUT/game-build/bin/supertuxkart.wasm"
test -s "$OUT/game-build/bin/supertuxkart.js"
printf '%s\n' "STK code-only WASM linked. Gameplay/assets/renderer runtime acceptance still required."
