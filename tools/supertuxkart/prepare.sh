#!/bin/sh
# Pinned, code-only prerequisites. Existing Neverball and Core are read-only.
set -eu
cd "$(dirname "$0")/../.."
ROOT=$(pwd -P)
OUT="$ROOT/build/supertuxkart-driver"
mkdir -p "$OUT"
checkout() {
    dest=$1 url=$2 pin=$3 sparse=$4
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
STK_PIN=c034a852383ef1973c994dfb4842c47f2cf4335d
CORE_PIN=fac3bce1d87224370fe5f2c042545f73f8de8db7
GL_PIN=c9895df34cd466c23bc60c2bd3db3d87e98fcbe7
STK_CODE=${STK_CODE:-"$OUT/stk"}
POCKETOS_CORE=${POCKETOS_CORE:-"$OUT/core"}
GL_HEADERS=${GL_HEADERS:-"$OUT/gl"}
checkout "$STK_CODE" https://github.com/wasmga-me/stk-code-wasm.git "$STK_PIN" "/*
!/data/
!/wasmgame/
!*.ogg
!*.mp3
!*.wav
!*.flac
!*.opus
!*.mid
!*.m4a
!*.aac
!*.mp4
!*.webm
!*.mod
!*.xm
!*.s3m
!*.it"
checkout "$POCKETOS_CORE" https://github.com/vincentteuben/PocketOS.git "$CORE_PIN" /src/graphics/
checkout "$GL_HEADERS" https://github.com/ptitSeb/gl4es.git "$GL_PIN" /include/
FENIX="$OUT/generated/graphics/fenix"
python3 - "$POCKETOS_CORE" "$OUT/generated" <<'PY'
import sys
from pathlib import Path
sys.path.insert(0, "tools/neverball/fenix")
from extend import generate
generate(Path(sys.argv[1]), Path(sys.argv[2]))
PY
python3 tools/supertuxkart/quality/generate.py "$FENIX" "$ROOT/tools/neverball/fenix/adapter.cpp"
export ROOT OUT STK_CODE POCKETOS_CORE GL_HEADERS FENIX STK_PIN CORE_PIN GL_PIN
