#!/bin/sh
# Build the original visual-only assets, genuine Silk and an acceptance shell.
set -eu
. "$(dirname "$0")/prepare.sh"
site="$OUT/race-web"
data="$OUT/race-data"
mkdir -p "$site" "$data"
test -s "$site/supertuxkart.wasm"
test -s "$site/supertuxkart.js"
python3 tools/supertuxkart/stage-game.py "$STK_CODE" "$data"
git -C "$POCKETOS_CORE" sparse-checkout add /src/
python3 tools/supertuxkart/build-silk.py "$ROOT" "$POCKETOS_CORE" "$OUT" "$site"
# Version all executable/data requests so Safari cannot mix old and new WASM.
python3 - tools/supertuxkart/race.html "$site/index.html" "${GITHUB_SHA:-local}" <<'PYHTML'
from pathlib import Path
import re
import sys
src,dst=map(Path,sys.argv[1:3])
version=sys.argv[3]
assert re.fullmatch(r"[a-z0-9]+",version)
text=src.read_text()
assert text.count("__STK_RELEASE__")==3
dst.write_text(text.replace("__STK_RELEASE__",version))
PYHTML
cp "$data/visual-assets-manifest.json" "$site/visual-assets-manifest.json"
python3 tools/supertuxkart/pack-game.py "$data" "$site"
cd "$site"
test -s game.data
test -s assets.js
# A corresponding source bundle for the GPL game and Labs overlay.
# Asset attributions are included separately; no audio or source media.
src="$OUT/race-source"
mkdir -p "$src/upstream" "$src/core" "$src/glheaders" "$src/labs"
rsync -a --exclude=.git --exclude=/data/ "$STK_CODE/" "$src/upstream/"
rsync -a --exclude=.git "$POCKETOS_CORE/" "$src/core/"
rsync -a --exclude=.git "$GL_HEADERS/" "$src/glheaders/"
mkdir -p "$src/labs/tools" "$src/labs/tests"
cp -a "$ROOT/tools/supertuxkart" "$ROOT/tools/neverball" "$src/labs/tools/"
cp -a "$ROOT/tests/supertuxkart" "$src/labs/tests/"
cp -a "$OUT/generated" "$OUT/silk-host" "$src/labs/"
git -C "$STK_CODE" show "$STK_PIN:wasmgame/ports.sh" > "$src/upstream/ports.sh"
git -C "$STK_CODE" show "$STK_PIN:wasmgame/build.sh" | sed '/^# The game\.$/,$d' > "$src/upstream/deps-only.sh"
for repo in "$STK_CODE" "$POCKETOS_CORE" "$GL_HEADERS"; do
    git -C "$repo" rev-parse HEAD
done > "$src/PINS.txt"
tar -czf "$site/source.tar.gz" -C "$src" .
python3 - "$site" "$data" "${GITHUB_SHA:-local}" "${BUILD_SOURCE_SHA:-local}" <<'PY'
from pathlib import Path
import html
import sys
import zipfile
site,data=map(Path,sys.argv[1:3])
sha,build=map(html.escape,sys.argv[3:5])
with zipfile.ZipFile(site/"asset-licenses.zip","w",zipfile.ZIP_DEFLATED) as z:
    for p in data.rglob("*"):
        if p.is_file() and (p.name.lower() in {"license","licenses","copying","credits","license.txt","licenses.txt","copyright","ofl.txt"} or "license" in p.name.lower()):
            z.write(p,p.relative_to(data))
(site/"source.html").write_text(f"""<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>STK source and licenses</title>
<h1>SuperTuxKart / PocketOS Labs</h1>
<p>GPL upstream game, original visual assets from the pinned SVN revision 18618. This is a silent single-circuit port, not the full game distribution.</p>
<ul><li><a href="source.tar.gz">Corresponding source bundle</a></li><li><a href="asset-licenses.zip">Visual asset licenses and credits</a></li><li><a href="visual-assets-manifest.json">Exact asset origins and SHA-256</a></li>
<li><a href="https://github.com/vincentteuben/PocketOS-Labs/tree/{sha}">Labs source {sha}</a></li><li><a href="https://github.com/vincentteuben/PocketOS-Labs/tree/{build}">Compiled game source {build}</a></li>
<li><a href="https://github.com/wasmga-me/stk-code-wasm/tree/c034a852383ef1973c994dfb4842c47f2cf4335d">Pinned upstream WASM fork</a></li>
<li><a href="https://github.com/vincentteuben/PocketOS/tree/fac3bce1d87224370fe5f2c042545f73f8de8db7">Pinned PocketOS RC1</a></li></ul>
<a href="./">Back to game</a>""")
PY
