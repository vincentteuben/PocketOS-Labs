#!/bin/sh
set -eu

cd "$(dirname "$0")/../.."
ROOT=$(pwd -P)
OUT="$ROOT/build/supertuxkart"
mkdir -p "$OUT"

STK_PIN=1fb491f507216c5d181ccd85f29ff08eca003827
CORE_PIN=fac3bce1d87224370fe5f2c042545f73f8de8db7

# Fetch code only. No game asset packs, audio, submodules or Core changes.
checkout() {
    dest=$1
    url=$2
    pin=$3
    sparse=$4
    if [ ! -d "$dest/.git" ]; then
        git init -q "$dest"
        git -C "$dest" remote add origin "$url"
        git -C "$dest" sparse-checkout init --no-cone
        printf '%s\n' "$sparse" | git -C "$dest" sparse-checkout set --no-cone --stdin
        git -C "$dest" fetch --depth=1 --filter=blob:none origin "$pin"
        git -C "$dest" checkout --detach "$pin"
    fi
    test "$(git -C "$dest" rev-parse HEAD)" = "$pin"
}

if [ -z "${STK_HEADERS:-}" ]; then
    checkout "$OUT/stk" https://github.com/supertuxkart/stk-code.git "$STK_PIN" /lib/irrlicht/include/
    STK_HEADERS="$OUT/stk/lib/irrlicht/include"
fi
if [ -z "${POCKETOS_CORE:-}" ]; then
    checkout "$OUT/core" https://github.com/vincentteuben/PocketOS.git "$CORE_PIN" /src/graphics/
    POCKETOS_CORE="$OUT/core"
fi
test "$(git -C "$POCKETOS_CORE" rev-parse HEAD)" = "$CORE_PIN"
FENIX="$POCKETOS_CORE/src/graphics/fenix"

"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror \
    -isystem "$STK_HEADERS" -I"$FENIX" -Itools/supertuxkart \
    tests/supertuxkart/mesh_fast.cpp "$FENIX/fenix3d.cpp" -o "$OUT/mesh-fast"
"$OUT/mesh-fast"

# Separately generate the optional STK quality route. The original Core and
# the accepted Neverball generator are never changed.
python3 - "$POCKETOS_CORE" "$OUT/quality" <<'PY'
import sys
from pathlib import Path
sys.path.insert(0,"tools/neverball/fenix")
from extend import generate
generate(Path(sys.argv[1]),Path(sys.argv[2]))
PY
Q="$OUT/quality/graphics/fenix"
python3 tools/supertuxkart/quality/generate.py "$Q" tools/neverball/fenix/adapter.cpp
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$Q" \
    tests/supertuxkart/quality_fast.cpp "$Q/fenix3d.cpp" -o "$OUT/quality-fast"
"$OUT/quality-fast"
