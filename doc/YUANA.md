# YUANA

A little iguana runs, jumps and bounces from Palm Beach, past the cactuses of
Arikok and through the Fontein cave, to the lighthouse of Aruba. Team Dushi made
it for PocketOS Labs. The words in the game are Dutch.

[The contract](YUANA-CONTRACT.md) was written first. Read it to know what the
game promises; this page is about playing, building and changing it.

## Playing

| | Keyboard | Gamepad | Fingers |
| --- | --- | --- | --- |
| Walk | Arrows, or A and D | Pad or left stick | Left half of the screen |
| Jump | Space, arrow up, W or Z | A or B | Right half of the screen |
| Pause | Escape or P | Start | Button at the top right |
| Sound | M | | Button in the menus |

Hold the jump longer to go higher. Land on an animal to chase it away. A flag
keeps your place, 25 mangoes give a heart, and each level hides three hibiscus
flowers. The game pauses by itself when you leave it.

## Building

```sh
sh build.sh yuana-fast             # All rules of the contract. About 15 seconds.
sh build.sh yuana-fast --sanitize  # The same, and also finds memory faults.
sh build.sh yuana-web              # Needs Emscripten 3.1.74.
node tests/yuana/browser_test.js   # The page in Chromium. Needs Playwright.
```

The first build fetches the pinned PocketOS Core into `vendor/pocketos`, the same
one that RIZZISTA uses. Nothing in PocketOS is changed.

## How it is made

| File | What it does |
| --- | --- |
| `src/apps/yuana/game` | The rules. Whole numbers, no clock, no chance, no drawing |
| `src/apps/yuana/levels` | Four levels as text. The signs are explained at `Part` in `game.h` |
| `src/apps/yuana/paint`, `art_*` | A small brush, and every figure drawn with it at the size of the screen |
| `src/apps/yuana/view` | The camera and the picture. It only looks at the game |
| `src/apps/yuana/sound` | Steel pan, bass, drums and effects as PCM16 |
| `src/apps/yuana/yuana` | The PocketOS app: hands, menus and progress |
| `src/yuana_host` | A PocketOS device made of memory, for the tests and the page |
| `web/yuana` | The page around it. It passes on pixels, fingers, keys and sound |

The figures are painted once, and the world again when a level looks different.
After that a picture is only copying, so the game keeps 60 pictures per second in a browser.

## Changing a level

Change the text in `levels.cpp`, then run `python3 tools/build_yuana.py routes`.
A search plays every level until it finds a way with all flowers and without
losing a heart, and records it in `tests/yuana/routes.h`. When it finds none, the
level is probably too hard, or something cannot be reached.

`tests/yuana/outcome.h` holds the outcome of a long game with fixed buttons. It
only changes when the rules or the levels change. Any other change is a fault.

## Not done

- It has not run on a real PocketOS device. Every test uses the host of this repo.
- A screen that stands up is not supported; the game asks to turn it.
