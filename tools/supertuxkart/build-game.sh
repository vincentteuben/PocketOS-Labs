#!/bin/sh
# Compile the original game. This is a build-only milestone, not a release.
# No asset archives, music, or tracks are downloaded or bundled.
set -eu
. "$(dirname "$0")/prepare.sh"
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
# Never mutate the pinned checkout or accepted Neverball source.
game="$OUT/game-src"
mkdir -p "$game"
rsync -a --delete --exclude=.git "$STK_CODE/" "$game/"
python3 tools/supertuxkart/overlay.py "$game" "$ROOT" "$FENIX" "$GL_HEADERS"
emcmake cmake -S "$game" -B "$OUT/game-build" -DCMAKE_BUILD_TYPE=Release \
    -DSTK_WASM_PREFIX="$OUT/deps" -DNO_SHADERC=on -DCHECK_ASSETS=off
cmake --build "$OUT/game-build" --target supertuxkart -j "${JOBS:-4}"
test -s "$OUT/game-build/bin/supertuxkart.wasm"
test -s "$OUT/game-build/bin/supertuxkart.js"
printf '%s\n' "STK code-only WASM linked. Gameplay/assets/renderer runtime acceptance still required."
