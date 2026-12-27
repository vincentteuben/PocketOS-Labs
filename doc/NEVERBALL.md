# Neverball / iPad

The Labs browser application uses the upstream, GPL-licensed Neverball web
port, pinned to `bdc84a8b77af4ae1062a9a2c689034669fc61b73`. This is an
independent WASM/WebGL app; the PocketOS RC1 Core and FENIX are not modified.
The rendering adapter for FENIX is a separate future task.

## Build and play

Activate Emscripten 3.1.74, install CMake, GCC, SDL2 development headers,
libpng, libjpeg and pkg-config, then:

```sh
sh build.sh neverball-web
python3 -m http.server 8000 --directory build/web
```

Open `http://localhost:8000/neverball/`. For the deployed version, open
[the Labs Pages app](https://vincentteuben.github.io/PocketOS-Labs/neverball/)
in Safari. Tap **Play Now**, then choose Play and a level. Swipe to tilt the
floor; a second finger rotates the camera. Arrow keys and gamepads are
upstream-supported alternatives. The game canvas fills the visual viewport;
Safari may retain its browser chrome if native fullscreen is unavailable.
For an immersive standalone view, use Safari's Add to Home Screen. LABS
returns to the Labs web entry, not the native Silk launcher.

This first offline-data build includes the Easy, Medium and Hard sets and
the bundled Neverputt course. All game data is served with the app, without
external addon downloads; a network connection is needed to load the page.
The original sound/music and video are not included. It is intentionally silent.
The source archive is published next to the executable, including the
modified build inputs and GL4ES; upstream licenses are retained. The whole
build is isolated under build/neverball and does not change PocketOS Core.

## Tests

`python3 tests/neverball/test_build.py` is the fast packaging/adapter test.
`node tests/neverball/browser.cjs` is the compiled browser smoke test.
Headless browser acceptance is not evidence of physical iPad performance.
