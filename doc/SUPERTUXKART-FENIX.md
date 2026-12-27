# SuperTuxKart FENIX (Labs) - first mesh milestone

Goal: port the real GPL SuperTuxKart game to PocketOS, initially on iPad
via WASM and the CPU-only FENIX framebuffer. No change to PocketOS RC1.
Neverball remains its own accepted release and URL.

## Upstream

- SuperTuxKart 1.5, code commit `1fb491f507216c5d181ccd85f29ff08eca003827`.
- PocketOS RC1, commit `fac3bce1d87224370fe5f2c042545f73f8de8db7`.
- [Upstream source and GPL license](https://github.com/supertuxkart/stk-code/tree/1.5).
- The upstream fixed-pipeline renderer calls Irrlicht scene traversal and
  IVideoDriver (beginScene, drawAll, GUI, endScene). The shader/Vulkan
  renderers are deliberately out of initial scope.
- Upstream release source archive is about 726 MB. Do not fetch it for FAST;
  pin and fetch only required code/headers. Audit the separate asset licenses
  and select a minimal visual-only pack for a future race. No music is bundled.

## Milestone 0: tested mesh ingress

Run `sh build.sh supertuxkart-fast`. The native test compiles against the
actual pinned Irrlicht vertex types and unmodified RC1 FENIX. Test geometry
is an original quad, not a game track. It verifies standard, two-UV and
tangent vertex layouts, 16/32-bit indexed triangles, original positions and
first UV, flat normals, textures, depth ordering and malformed input.
The adapter is allocation-free and submits into caller-owned triangle storage.
It is **not** yet an Irrlicht driver or a playable game.

## Next milestone: a real upstream race

1. Build pinned upstream code with only the required native dependencies;
   offline/no accounts/recorder/Vulkan/shader effects. Establish a native
   first frame and a minimal permitted track/kart asset pack.
2. Implement an Irrlicht video-driver integration for the fixed pipeline
   (world/view/projection, indexed mesh submission, materials, texture
   conversion, skinning, 2D GUI and frame lifecycle). Reuse proven FENIX
   material/UV/depth work from Neverball where possible. Do not imply that
   the mesh ingress alone replaces the full driver.
3. Compile WASM and exercise a single-player course, initially one kart
   and one track, with original gameplay/physics. Prove actual FENIX pixels
   with zero WebGL context requests and real touch controls.
4. Integrate actual pinned Silk HOME and same-session race resume. Browser
   FAST must cover startup, input, rendered frames, pause/resume and WebKit.
   Physical iPad acceptance remains necessary; no FPS promise until measured.

Scope boundary: no shaders, multiplayer, music or whole asset download in the
first race. Use a separate Labs URL and avoid republishing the accepted
Neverball app unless its own acceptance is repeated.

## Milestone 1: actual Irrlicht video-driver integration (native FAST)

The pinned single-threaded [GPL WASM fork](https://github.com/wasmga-me/stk-code-wasm/tree/c034a852383ef1973c994dfb4842c47f2cf4335d)
is based on upstream STK 1.5. The Labs overlay adds CFenixDriver, a real
CNullDriver subclass, and CPU textures. It converts Irrlicht LH projection,
world/view, standard/tangent/2UV mesh data, validated indices, material
flags, rectangular GUI blits and font atlas updates into the same FENIX
RGB565 adapter used by Neverball. No changes to accepted Neverball or RC1.

- `sh tools/supertuxkart/driver-fast.sh`: native real upstream driver,
  perspective triangle, GUI rectangle, font atlas and bad-index rejection.
- `sh tools/supertuxkart/driver-fast.sh wasm`: diagnostic, not gameplay.
  CI must independently verify actual RGB565-to-Canvas2D pixels and refuse
  every WebGL/WebGPU context in Chromium and WebKit before publishing it.
- `sh tools/supertuxkart/build-game.sh`: code-only compile experiment using
  the pinned fork's dependency recipe, stopped before its asset stage.
  Installs the FENIX backend into a disposable checkout, with SDL software
  device and GE image/font texture creation. Full game compile/runtime
  acceptance is still pending; it does not deploy gameplay.

Known limitations: initial fixed pipeline only; vertex colors are averaged
per triangle by the shared adapter, no shader/PBR/video effects, only
single-player/full viewport, no GPU skinning. Texture size limited to 2048.
A visual-only licensed data subset, actual race, touch driving, performance
and Silk pause/resume remain release gates. This is not a playable STK
release yet. Do not advertise a test URL until the actual deployment succeeds.

## Milestone 2: verified live CPU diagnostic; race candidate pipeline

The first dedicated driver workflow verified in native Linux and in both
Chromium and WebKit: 5 submitted triangles, correct RGB565 red/green/white
pixels and zero GPU context requests. The diagnostic is actually deployed at
`/supertuxkart-fenix-probe/`. It is not a game. The accepted Neverball app
and the PocketOS RC1 pin were preserved.

The initial code-only game build completed all pinned dependency builds but
CMake rejected the absent data directory even with CHECK_ASSETS=OFF. The
subsequent build creates the empty directory and caches dependency output
separately. Game compilation is separate from the diagnostic publication.

An original visual-only subset is selected from official upstream SVN revision
18618 (near, not asserted identical to the STK 1.5 release archive). Local
staging of Tux, Around the Lighthouse, six required library assets and shared
textures succeeded; 253 SVN files, 25.6 MiB, plus the code repository's
visual/configuration data. The asset manifest records every SVN origin and
SHA-256. No music, audio, or video files are fetched or shipped.
This single-race candidate uses one kart, time trial, one lap, 800x600, silent
session-only data and the existing actual PocketOS RC1 Silk host.

The separate `SuperTuxKart FENIX race candidate` workflow is triggered only
after the code-only game build succeeds. It requires the actual C++ race
world to report a moving kart following touch control, actual FENIX RGB565
frames, zero GPU context requests, and a paused/frozen game while real Silk
is open followed by same-world resume. Both WebKit and Chromium must pass.
Only then does it publish to a **different** Pages subpath, preserving the
diagnostic and Neverball and shipping a source/asset-license package.
Physical iPad acceptance and full game scope are still pending. The candidate
should not be called a playable release until the checks and deployment succeed.
