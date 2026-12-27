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
