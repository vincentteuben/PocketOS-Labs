#!/usr/bin/env python3
"""Use bounded synchronous compilation after the WASM bytes are in memory."""
from pathlib import Path
import sys


def patch_glue(directory):
    # Both modules are small and already have in-memory bytes. Avoid WebKit's
    # stalled async compilation path without changing global WebAssembly APIs.
    # Instantiate and deliver the instance in the same call. Returning the
    # instance through nested async functions can strand the run dependency
    # in WebKit. Both files already have their bytes, so this is deterministic.
    old = "var result=await instantiateAsync(wasmBinary,wasmBinaryFile,info);receiveInstantiationResult(result);return result"
    new = (
        'console.log("PocketOS WASM: compiling in-memory module");'
        'var binary=getBinarySync(wasmBinaryFile);'
        'var instance=new WebAssembly.Instance(new WebAssembly.Module(binary),info);'
        'console.log("PocketOS WASM: instance ready");'
        'receiveInstance(instance);'
        'console.log("PocketOS WASM: instance delivered");return instance.exports'
    )
    for name in ("neverball.js", "silk.js"):
        path = Path(directory) / name
        text = path.read_text()
        if text.count(old) != 1:
            raise RuntimeError(f"Unexpected Emscripten instantiation glue: {name}")
        text = text.replace(old, new)
        if name == "neverball.js":
            # Neverball's offline build disables its native fetch feature.
            # Emscripten's unused download cache nevertheless opens IndexedDB
            # as a mandatory run dependency. WebKit may never answer.
            cache = 'Fetch.init();'
            if text.count(cache) != 1:
                raise RuntimeError("Unexpected Emscripten fetch bootstrap")
            text = text.replace(cache, 'Fetch.xhrs=new HandleAllocator;Fetch.dbInstance=false;')
        path.write_text(text)


if __name__ == "__main__":
    patch_glue(sys.argv[1])
