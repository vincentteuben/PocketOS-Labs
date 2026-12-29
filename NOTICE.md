# Third-party and media notices

- PocketOS by Vincent Teuben, MIT: https://github.com/vincentteuben/PocketOS
  Original PocketOS crown, fonts, graphics, interface and contracts remain
  in that repository. Labs uses its public API and standard app lifecycle.
- doomgeneric by its contributors, based on the publicly released Doom
  engine source by id Software and related port contributors. Source:
  https://github.com/ozkl/doomgeneric/tree/e257a09527062bfb986b6e5e0780839b6cbd5b71
  License: GPL v2 (upstream source notices allow GPL-2.0-or-later where
  stated). Keep upstream notices intact. The linked worker adapter
  `src/worker/doomgeneric_worker.cpp` is GPL-2.0-or-later. Any distribution
  of the linked external engine must comply with its GPL obligations.
  The MIT app-side adapter communicates with the separate process via IPC.
- **Iron Circuit**, in `assets/iron-circuit.ogg`, is an original generated
  instrumental created specifically for this project, not the DOOM
  soundtrack or a recreation of its music. It is included for use with this
  experiment; the original supplied file is not required for playback.
- The sole distributed DOOM game-data file is the original, unmodified
  shareware v1.8 IWAD supplied by the maintainer. See
  [DOOM shareware notice](assets/doom-shareware/NOTICE.md) for its identity,
  copyright and redistribution clarification. It is not MIT/GPL source.
  No other IWAD or game data is distributed; operator-selected files stay local.

- The linked browser target (PocketOS Core + Doomgeneric) and Labs browser
  adapter are distributed under GPL-2.0-or-later, with the original MIT and
  GPL source notices retained. The source bundle accompanies the WASM site.
  WebAudio plays the original shareware or operator-selected game data
  from its IWAD using generic MUS/FM playback. No score or instrument
  samples are embedded in the engine or GPL source archive.

- **RIZZISTA** (`src/apps/koper`, `src/koper_host`, `web/koper`, `tests/koper`,
  `examples/koper`, `tools/build_koper.py`) is original work under the MIT
  License. It contains no KiCad source code, symbols, footprints or demo
  drawings. It reads the file format that KiCad documents at
  https://dev-docs.kicad.org/en/file-formats/ . The program and the browser
  page link PocketOS Core (MIT) and no GPL code.
  KiCad is made by the KiCad developers; RIZZISTA is not their product and is
  not endorsed by them.

- **CASIBARI** and **YUANA**: original Team Dushi games submitted in Labs PRs
  #9 and #10. Native C++ rules, art and synthesized sound are supplied by
  Team Dushi; the apps use the MIT-licensed pinned PocketOS Core and the
  original Labs MIT license. No third-party game assets are included.

- **HELLYARD**: an original Team Dushi game. Its pictures are made in Blender by
  the scripts in `tools/blender`; music, voices and sound effects are made with
  ElevenLabs. No third-party game assets are included.

- **Wolf3D adapter**: Team Dushi PR #7. The existing pinned Intenseflow engine,
  adapter and browser shell are distributed as source and WASM; see
  [notices](assets/wolf3d-shareware/NOTICE.md). No Wolfenstein game data is bundled,
  fetched or transmitted. The operator selects an authorized local archive.
