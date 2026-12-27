#!/usr/bin/env python3
"""Use bounded synchronous compilation after the WASM bytes are in memory."""
from pathlib import Path
import sys


def patch_glue(directory):
    # Both modules are small and already have in-memory bytes. Avoid WebKit's
    # stalled async compilation path without changing global WebAssembly APIs.
    old = "var instance=await WebAssembly.instantiate(binary,imports);return instance"
    new = (
        'console.log("PocketOS WASM: compiling in-memory module");'
        'var instance=new WebAssembly.Instance(new WebAssembly.Module(binary),imports);'
        'console.log("PocketOS WASM: instance ready");return{instance:instance}'
    )
    for name in ("neverball.js", "silk.js"):
        path = Path(directory) / name
        text = path.read_text()
        if text.count(old) != 1:
            raise RuntimeError(f"Unexpected Emscripten instantiation glue: {name}")
        path.write_text(text.replace(old, new))


if __name__ == "__main__":
    patch_glue(sys.argv[1])
