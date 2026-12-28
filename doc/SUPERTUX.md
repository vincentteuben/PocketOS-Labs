# SuperTux (Labs)

The real GPL platform game with Tux the penguin, played inside PocketOS Labs.
This is **SuperTux** (2D, run and jump), not SuperTuxKart. Made by Team Dushi.

## Contract

Written before the code. Each rule has at least one test, and the test name
starts with the rule number.

| Rule | Condition | Promise | On failure |
| --- | --- | --- | --- |
| 1. Real game | The page is opened from a web server | The pinned, original SuperTux engine plays the original *Icy Island* world: right moves Tux right, jump lifts Tux off the ground, by keyboard and by touch | A readable message, never a black screen |
| 2. CPU only | - | The game is drawn by the CPU into a 640 x 480 RGB565 framebuffer. No WebGL or WebGPU context is ever requested | The browser test fails |
| 3. HOME | A game is running | HOME opens the real pinned PocketOS Silk launcher. Game time and sound stand still. Tapping SuperTux continues at exactly the same point | "Silk unavailable", the game carries on |
| 4. Progress | The browser allows storage | Finished levels and settings survive a page reload | "Session only" on screen, the game still works |
| 5. Honest start | - | The game only starts when the data file has the exact expected SHA-256 | A readable message and a working retry button; the engine does not start |
| 6. Licences | - | Every shipped game file is listed with its origin, SHA-256 and licence note. Complete source is next to the game | The build stops |

Always true, also after a failure:

- PocketOS RC1, its Contracts and the other Labs apps are not changed.
- The page only requests its own files. No add-on server, no tracking.
- Upstream game files are shipped byte for byte. Engine changes are a short
  list of checked replacements that stop the build when upstream differs.
