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
| 3. HOME | A game is running | HOME opens the real pinned PocketOS Silk launcher. Game time and sound stand still. Tapping SuperTux continues at exactly the same point. A click outside the game also makes it stand still | "Silk unavailable", the game carries on |
| 4. Progress | The browser allows storage | Finished levels and settings survive a page reload | "Session only" on screen, the game still works |
| 5. Honest start | - | The game only starts when the data file has the exact expected SHA-256 | A readable message and a working retry button; the engine does not start |
| 6. Licences | - | Every shipped game file is listed with its origin, SHA-256 and licence note. Complete source is next to the game | The build stops |

Always true, also after a failure:

- PocketOS RC1, its Contracts and the other Labs apps are not changed.
- The page only requests its own files. No add-on server, no tracking.
- Upstream game files are shipped byte for byte. Engine changes are a short
  list of checked replacements that stop the build when upstream differs.

## Build and play

Needs Python 3, Git and Emscripten 3.1.74. No system libraries.

```sh
sh build.sh supertux-web                # build/web/supertux/, about 3 minutes
python3 -m http.server -d build/web     # open http://localhost:8000/supertux/
```

Keyboard: arrows walk, Space jumps, Ctrl acts, Esc pauses, Home opens Silk. On a
touch screen the game's own buttons appear; the pause button also skips a story.

## Tests

| Test | Rules | Where |
| --- | --- | --- |
| `python3 tests/supertux/test_build.py` | file choice, licences, checked patches | part of `sh build.sh fast` |
| `node tests/supertux/browser.cjs` | 1 to 6, in the compiled game | Chromium |
| `BROWSER=webkit node tests/supertux/browser.cjs` | 1 to 6 | WebKit |

The browser test needs Playwright. `.github/workflows/supertux.yml` runs all
three for every change to SuperTux. It does not publish anything.

One frame of the first level took 8 ms of CPU in Chromium on the build server
(60 frames per second), and with a four times slower CPU 27 frames per second.

## Limits

- Not tried on a real iPad or iPhone, and nobody has judged the sound by ear.
- It is a browser app with a Silk HOME, like Neverball. It is not a PocketOS app
  package and does not run on the Tab5 or Cardputer.
- The download is about 59 MB; most of it is the original music.
- Only *Icy Island*. The forest world, bonus worlds, level editor and add-ons are
  left out. Languages: English, Dutch, German, French, Spanish and Portuguese.
- Safari needs version 15.2 or later (WebAssembly exceptions). With the older
  WebKit of Playwright 1.49.1 (end of 2024) one test run crashed at the start and
  others opened HOME only after 30 seconds. The cause is not known. WebKitGTK
  2.52 started three out of three times and opened HOME in 0.6 seconds, so the
  tests use the WebKit of Playwright 1.63.
- The Labs web workflow does not build SuperTux yet, so merging this does not
  put it on the Labs site. That is a separate step for the maintainer:
  `sh build.sh supertux-web` before the Pages package, and a link to `supertux/`.
