# The pictures of HELLYARD

The skies, the refinery, the five fields, the four weapons and the four heroes are made in Blender, by these scripts.
Nothing here runs in the game. The game holds the results: `src/apps/hellyard/pictures.bin`, and in `web/hellyard`
`yard.webp` (the refinery), `yard1.webp` to `yard4.webp` and `sky1.webp` to `sky4.webp`.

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

Each of the other four fields (1 GOLD MILL, 2 DRY DOCK, 3 DEAD HOTEL, 4 OLD TOWN) takes three steps. `yards.py` holds
what is in them; `yard.py` reads it by itself.

| Step | Command | Gives |
| --- | --- | --- |
| Where it lies | `hellyard_yard <field> > l<field>.json` | `l<field>.json` |
| Sky and horizon | `horizon.py l<field>.json 3072 <samples> .` | `sky<field>.npy`, `sky<field>.webp` |
| Light in the field | `yard.py bake l<field>.json y<field>.npy 16`, `yard_sheet.py l<field>.json y<field>.npy web/hellyard/yard<field>.webp 70` | `yard<field>.webp` |

`weapons.py look`, `heroes.py look` and `yard.py look` make a picture to judge, without the game.

The numbers with which the sky was chosen were not written down. Another try gives other clouds.

After a change of a field in `arena.cpp`, or of `Canvas`, its picture has to be made again: rule P14 lets the game refuse a picture of
another yard, and then it paints its own.
