# HEKTA Studio — parametric CAD

Open HEKTA in Silk, in landscape. The Studio starts with a blank 2D grid. The unchanged PocketOS Core supplies PocketGUI; RASTA, KEHMRA and FENIX handle the graphics on the CPU.

## Sketch → solid → finish → material

- Point: tap; Line, Guide, Triangle, Square, Rectangle, Circle: drag on the grid. Guide is a construction reference, not a solid. Square maintains equal sides. Circle is centre and radius.
- Loop: tap vertices and Close. Closed convex loops are supported, including connected lines; crossing/concave loops are rejected. Select a sketch in the model tree or on the grid. Tap numeric properties to edit width, height, position and point/line thickness.
- Extrude: creates an actual solid with a source-sketch link. A point becomes a cylindrical post; an open line becomes a solid strip of the selected thickness. Edit Depth. Changes to the original sketch regenerate the body.
- Select Sharp, Bevel or Round and edit Radius. Bevel creates tapered cap rims; Round tessellates curved rims and softens profile corners. Radius is bounded by the profile and depth. Move X/Y/Z and rotate RX/RY/RZ in degrees. Duplicate and Delete act on the selected item. Drag the 3D view to orbit; Fit and Zoom adjust the camera.
- Material swatches use actual active theme roles (Surface, Text, Muted, Accent, Bright, Background), PocketOS Gold/Red/Green, Crown SVG, and fixed Blue/Alloy/Graphite/Ivory finishes from GRAVITOM. Themes update live. Crown is rendered on demand from the original SVG on the base cap.
- Open/Save in the browser use local files; the native buttons request a trusted browser file gesture. HEKTA 2 files contain sketches, source references, extrusion parameters, finishes, transforms and materials. Classic retains HEKTA 1 support and the original crown-cube workflow. HOME returns to Silk and preserves the document.

## Examples gallery

Tap **Examples**. Eleven native FENIX thumbnails are generated from the same
source sketches and bodies as the editor. Tap a thumbnail to open an editable
copy. Back leaves the current drawing unchanged; Undo after loading restores
the preceding drawing (including its title and selection).

| Example | Bodies | Techniques |
| --- | ---: | --- |
| GRAVITOM dummy | 32 | Rounded joints, octagonal limbs, eye and chest details |
| Crown cube | 1 | Original vector texture |
| Feature lab | 6 | Triangle, square, rectangle, circle, point, line and guide |
| Hydraulic piston | 10 | Coaxial cylinders and bevels |
| Survey rover | 20 | Wheels, chassis and sensor assembly |
| Rocket | 10 | Rotated fins, rounded nose and window |
| Wind turbine | 8 | Rotated convex blade profiles |
| Pocket console | 10 | Layered rounded enclosure, controls and screen |
| Staircase | 21 | Repeated risers and treads |
| Desk lamp | 8 | Angled rods and hinge assemblies |
| Pavilion | 16 | Columns and extruded roof |

The updated GRAVITOM dummy follows the reset-pose coordinates and joint radii
from `src/apps/gravitom/physics.h` and the current blue/alloy/graphite/ivory
palette and details from `src/apps/gravitom/render.cpp` at Labs 82b92b1.
It uses 12 bevelled octagonal shafts, 13 rounded joints, two dark eyes with
two ivory highlights, one chest stripe and two shoulder highlights. Shafts
approximate the original taper with bevels; this is a CAD reconstruction,
not the game's mesh or physics rig.

All 11 examples can be edited, saved and reopened as HEKTA 2 projects. The
existing material IDs are unchanged; files using the four new fixed finishes
require this release or newer. No pre-rendered thumbnails or imported meshes.

## Scope and tests

This sprint supports independent solids and convex profiles. It is not a general B-rep kernel: arbitrary edge fillets, concave/hole profiles, Boolean operations, assembly constraints and animation/physics rigs are outside scope. Mesh curvature is tessellated. Logical display is 1280 × 800; physical iPad and Tab5 performance require acceptance.

- `sh build.sh hekta-fast`: primitives, guide refusal, closed-loop validation, parametric edits, geometry/mesh/normal checks, bounded serialization, all 11 example meshes and materials, FENIX picking, framebuffer guards and Classic/SVG checks.
- `sh build.sh hekta-native && build/hekta/host-test 160,160`: real Silk/PocketOS boot, drawing, feature tools, numeric edit, every gallery card, Back/Undo, dummy, save/reload/HOME, Classic and all four orbit directions.
- `sh build.sh hekta-web`: actual WASM build; Fast Lane checks Chromium and WebKit.

The original Crown SVG is byte-identical to the pinned Core's `design/PocketOS_crown.svg`. KEHMRA rasterizes its vector paths at runtime into RGB565 at 64–1024 pixels according to projected face size. No pre-rasterized crown bitmap or GPU renderer.
