# The pictures of HELLYARD

The sky, the refinery, the yard, the four weapons and the four heroes are made in Blender, by these scripts. Nothing here
runs in the game. The game holds two results: `src/apps/hellyard/pictures.bin` and `web/hellyard/yard.webp`.

The idea is that of the old games: work out once, slowly, what light does on a detailed shape, and paint that on a simple
one. So FENIX only has to put a picture on a few triangles.

It needs Python with `bpy` (Blender 5), numpy, scipy, scikit-image, opencv, shapely and Pillow, and the font Inter. No
graphics card. Work in one folder, called `art` below, and start everything from there: most scripts read `sky.npy`.

| Step | Command | Gives |
| --- | --- | --- |
| Sky | `sky.py 3072 <samples> sky.npy <threshold> <where> <body> <seed>` | `sky.npy` |
| Refinery | `near.py 3072 <samples> near.npy near`, and the same with `far` | `near.npy`, `far.npy` |
| Those two as pictures | `compose.py .` | `sky.jpg`, `works.jpg`, `works.json` |
| A weapon | `weapons.py bake <weapon> <weapon> 1024 <samples>` | `<weapon>.npy`, `<weapon>.json` |
| A hero | `heroes.py bake <hero> <hero> 1024 <samples>` | `<hero>.npy`, `<hero>.json` |
| Their sheets | `sheets.py . 1024 hailstorm wrecker hangman banshee anvil`, `sheets.py . 768 rattler rocket bolt` | `<name>.jpg` |
| Into the game | `tools/pack_hellyard_pictures.py art` | `pictures.bin` |
| Where the yard lies | build and run `tools/hellyard_yard.cpp` | `layout.json` |
| Light in the yard | `yard.py bake layout.json yard.npy 24` | `yard.npy` |
| Into the page | `yard_sheet.py layout.json yard.npy web/hellyard/yard.webp 80` | `yard.webp` |

`weapons.py look`, `heroes.py look` and `yard.py look` make a picture to judge, without the game.

The numbers with which the sky was chosen were not written down. Another try gives other clouds.

After a change of the arena, or of `Canvas`, the yard has to be made again: rule P14 lets the game refuse a picture of
another yard, and then it paints its own.
