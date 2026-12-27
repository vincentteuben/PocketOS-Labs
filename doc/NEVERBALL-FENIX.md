# Neverball CPU backend (Labs)

Experimental second target, separate from the verified WebGL version.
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
Not an iPad physical-device performance claim.
