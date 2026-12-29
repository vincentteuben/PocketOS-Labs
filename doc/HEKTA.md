# HEKTA Studio — parametric CAD

Open HEKTA in Silk, in landscape. The Studio starts with a blank 2D grid. The unchanged PocketOS Core supplies PocketGUI; RASTA, KEHMRA and FENIX handle the graphics on the CPU.

## Sketch → solid → finish → material

- Point: tap; Line, Guide, Triangle, Square, Rectangle, Circle: drag on the grid. Guide is a construction reference, not a solid. Square maintains equal sides. Circle is centre and radius.
- Loop: tap vertices and Close. Closed convex loops are supported, including connected lines; crossing/concave loops are rejected. Select a sketch in the model tree or on the grid. Tap numeric properties to edit width, height, position and point/line thickness.
- Extrude: creates an actual solid with a source-sketch link. A point becomes a cylindrical post; an open line becomes a solid strip of the selected thickness. Edit Depth. Changes to the original sketch regenerate the body.
- Select Sharp, Bevel or Round and edit Radius. Bevel creates tapered cap rims; Round tessellates curved rims and softens profile corners. Radius is bounded by the profile and depth. Move X/Y/Z and rotate RX/RY/RZ in degrees. Duplicate and Delete act on the selected item. Drag the 3D view to orbit; Fit and Zoom adjust the camera.
- Material swatches use actual active theme roles (Surface, Text, Muted, Accent, Bright, Background), PocketOS Gold/Red/Green, and Crown SVG. Themes update live. Crown is rendered on demand from the original SVG on the base cap.
- Open/Save in the browser use local files; the native buttons request a trusted browser file gesture. HEKTA 2 files contain sketches, source references, extrusion parameters, finishes, transforms and materials. Classic retains HEKTA 1 support and the original crown-cube workflow. HOME returns to Silk and preserves the document.

## Definition of done: GRAVITOM test dummy

Tap **Dummy**. HEKTA builds 27 editable profiles and bodies through the same CAD operations as manual modelling: 12 rounded circle extrusions for shafts, 13 rounded circle extrusions for joints/body/head/feet and two eyes. The reset-pose positions, joint radii and shaft endpoints derive from `src/apps/gravitom/physics.h` (metres converted to mm). Parts use Gold, Muted and Background. The body tree is paginated; select a part to edit its radius/depth/placement/material or open its source in 2D. Save and reopen the model as a regular HEKTA 2 project. No prebuilt dummy mesh is imported. This is an editable approximation of the GRAVITOM silhouette, not the original physics rig or exact tapered mesh.

## Scope and tests

This sprint supports independent solids and convex profiles. It is not a general B-rep kernel: arbitrary edge fillets, concave/hole profiles, Boolean operations, assembly constraints and animation/physics rigs are outside scope. Mesh curvature is tessellated. Logical display is 1280 × 800; physical iPad and Tab5 performance require acceptance.

- `sh build.sh hekta-fast`: primitives, guide refusal, closed-loop validation, parametric edits, geometry/mesh/normal checks, bounded serialization, dummy, FENIX picking, framebuffer guards and Classic/SVG checks.
- `sh build.sh hekta-native && build/hekta/host-test 160,160`: real Silk/PocketOS boot, drawing, feature tools, numeric edit, dummy, save/reload/HOME, Classic and all four orbit directions.
- `sh build.sh hekta-web`: actual WASM build; Fast Lane checks Chromium and WebKit.

The original Crown SVG is byte-identical to the pinned Core's `design/PocketOS_crown.svg`. KEHMRA rasterizes its vector paths at runtime into RGB565 at 64–1024 pixels according to projected face size. No pre-rasterized crown bitmap or GPU renderer.
