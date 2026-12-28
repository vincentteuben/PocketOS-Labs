# HEKTA — parametric CAD, sprint 1

Use the [Labs browser build](https://vincentteuben.github.io/PocketOS-Labs/hekta/) in landscape. Open HEKTA in the actual Silk launcher. This Labs overlay pins the unchanged Core used by RIZZISTA.

1. The initial centered 40 mm square has equal-side and centering constraints. Choose New and drag a rectangle to start from scratch. Enable equal sides and centered in Properties, and tap Width to edit the numeric value.
2. Select Extrude. Preview and commit; by default the depth follows the side. Disable the link to enter an independent depth.
3. Choose Material, select the original face (or select another visible face), then Apply material. Grab and drag the body to orbit; horizontal and vertical motion follow the finger. Fit and Zoom control the view.
4. Return to Sketch and change Width. The committed extrusion and material follow the parameters. Undo restores the previous document.
5. The native Open/Save command requests the browser's Open file/Save file button, allowing a trusted iPad file gesture. Files are local, validated, and versioned; there is no server storage. HOME returns to Silk and resumes the same project. Theme toggles the native theme.

## Vector crown

`src/apps/hekta/crown.svg` is byte-identical to the pinned Core's `design/PocketOS_crown.svg`. The build verifies the original source and generated `crown_paths.h`. The converter preserves the cubic paths, transforms and colours in the SVG. KEHMRA rasterizes those paths at runtime into a bounded RGB565 texture (64–1024 pixels, square, power-of-two); projected face size selects the cache level. FENIX renders a real mesh of 12 triangles with stable UVs and semantic face IDs. There is no pre-rasterized crown bitmap or GPU renderer.

## Scope and tests

This first sprint deliberately supports a single rectangle, one extrusion and one attached face material, not a full constraint solver, assemblies or general SVG import. The fixed 1280 × 800 logical device scales to the browser. Physical Tab5 and iPad performance require hardware acceptance.

- `sh build.sh hekta-fast`: geometry, guarded RGB565, vector cache and file validation.
- `sh build.sh hekta-native && build/hekta/host-test 160,160`: actual PocketOS boot, native touch (including all four orbit directions) and HOME, sketch/extrude/material, file and new sketch.
- `sh build.sh hekta-web`: Emscripten; existing Labs WebKit/Chromium workflow validates the browser target.
