# Neverball CPU backend (Labs)

Accepted Labs target, separate from the verified WebGL version.
`sh build.sh neverball-fenix-web` builds the pinned Neverball gameplay and
licensed bundled visual assets, with a CPU fixed-function submission adapter
instead of GL4ES. FENIX's RGB565 edge/scan conversion and depth buffer render
the geometry. The build generates a Labs-only material extension from
unaltered PocketOS RC1 sources for repeat UVs, per-material tint and alpha.
Canvas2D presents the framebuffer. No GPU context should be created.

A second WASM module boots the actual pinned PocketOS Core and Silk Launcher.
HOME pauses Neverball's existing Emscripten loop; selecting Neverball in the
Silk catalogue resumes that same game module and resets the step clock.
No progress reset or page navigation is intended. Browser acceptance tests
reject WebGL context creation and check game frame counter pause/resume.

Limitations: 640 × 480 CPU raster, nearest-neighbour filtering, simplified
lighting, no reflections, projected shadows, IMGUI scissor clipping, HMD,
environment mapping, point sprites or line primitives. Audio remains disabled.
Audio remains intentionally disabled. No physical-device FPS benchmark was recorded.

## Sprint closure - 2026-12-27

- Accepted by Vincent Teuben on his physical iPad: "dit werkt echt geweldig!"
- Accepted release commit: [615eeb3](https://github.com/vincentteuben/PocketOS-Labs/commit/615eeb34c3004ee25bbac7e9e20437ee908f461e).
- [Browser acceptance and Pages deployment](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52175166205): Chromium and WebKit PASS, CPU RGB565, zero WebGL, level/input and genuine Silk HOME/resume in the same game module. Labs FAST passed at release.
- [Live accepted build](https://vincentteuben.github.io/PocketOS-Labs/neverball-fenix/).
- Safari/WebKit uses session-only saves to avoid the IndexedDB startup hang; Chromium retains IDBFS. Neither path requires the unused Emscripten fetch database or a storage permission prompt.
- RC1 remains pinned and unmodified. Keep this release stable while the next SuperTuxKart experiment proceeds separately.

**Sprint complete.**
