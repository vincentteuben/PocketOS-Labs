# YUANA

A little iguana runs, jumps and bounces over Aruba: three levels on the beach,
three between the cactuses, three in the caves, three along the rough coast, and
then the last night at the lighthouse. Team Dushi made it for PocketOS Labs. The words in the game are Dutch.

[The contract](YUANA-CONTRACT.md) was written first. Read it to know what the
game promises; this page is about playing, building and changing it.

## Playing

| | Keyboard | Gamepad | Fingers |
| --- | --- | --- | --- |
| Walk | Arrows, or A and D | Pad or left stick | Left half of the screen |
| Jump | Space, arrow up, W or Z | A or B | Right half of the screen |
| Tongue | X, C or Shift | X or Y | Round button, when she has the long tongue |
| Into a burrow | Arrow down or S | Pad or left stick down | Round button, when she stands on one |
| Pause | Escape or P | Start | Button at the top right |
| Sound | M | | Button in the menus |

Hold the jump longer to go higher. Land on an animal to chase it away. A flag
keeps your place, 25 mangoes give a heart, and each level hides three hibiscus
flowers.

A papaya makes Yuana big: she breaks cracked blocks, and a hit costs her size and
not a heart. A cactus fruit gives her a long tongue that takes mangoes and animals
from three tiles away. What she is goes along to the next level. After a
fall she is small again.

Every level but the last has one burrow. Some are under a stone that glitters. It
leads to a cave or up to the clouds, where a golden mango waits. At the lighthouse
lives the king crab: land on his back three times.

The game pauses by itself when you leave it.

## Building

```sh
sh build.sh yuana-fast             # All rules of the contract. About 15 seconds.
sh build.sh yuana-fast --sanitize  # The same, and also finds memory faults.
sh build.sh yuana-web              # Needs Emscripten 3.1.74.
node tests/yuana/browser_test.js   # The page in Chromium. Needs Playwright.
```

The first build fetches the pinned PocketOS Core into `vendor/pocketos`, the same
one that RIZZISTA uses. Nothing in PocketOS is changed.

On a Mac the Core needs a disk that is case-sensitive, because it holds both `LICENSE`
and `license/`. Make one with Disk Utility and add `--core /Volumes/name/pocketos`.

## On an Android phone

[YUANA-2.0.apk](../android/YUANA-2.0.apk) is the browser page as an app, for Android 8
and later. Download it on the phone, open it and allow the installation. It is not in
the Play Store, so Android warns about an unknown maker. The app works without internet and
asks for no permissions. The back button pauses the game.

```sh
python3 android/build.py yuana my.keystore                # What it needs is in the file.
node android/test.cjs yuana android/YUANA-2.0.apk         # The page inside the app, in Chromium.
```

An update must be signed with the same key as the app on the phone. That key is not in this
repository, so whoever builds their own version has to remove the old app first.

## How it is made

| File | What it does |
| --- | --- |
| `src/apps/yuana/game` | The rules. Whole numbers, no clock, no chance, no drawing |
| `src/apps/yuana/levels` | Thirteen levels and twelve secret rooms as text. The signs are explained at `Part` in `game.h` |
| `src/apps/yuana/paint`, `art_*` | A small brush, and every figure drawn with it at the size of the screen |
| `src/apps/yuana/view` | The camera and the picture. It only looks at the game |
| `src/apps/yuana/sound` | Steel pan, bass, drums and effects as PCM16 |
| `src/apps/yuana/yuana` | The PocketOS app: hands, menus and progress |
| `src/yuana_host` | A PocketOS device made of memory, for the tests and the page |
| `web/yuana` | The page around it. It passes on pixels, fingers, keys and sound |
| `android` | A full-screen Android window around that page |

The figures are painted once, and the world again when a level looks different.
After that a picture is only copying, so the game keeps 60 pictures per second in a browser.

## Changing a level

Change the text in `levels.cpp`, then run `python3 tools/build_yuana.py routes`.
A search plays every level until it finds a way with all flowers and without
losing a heart, and records it in `tests/yuana/routes.h`. The normal tests then
search a way to every other mango, into the secret room and back. When it finds none, the
level is probably too hard, or something cannot be reached.

`tests/yuana/outcome.h` holds the outcome of a long game with fixed buttons. It
only changes when the rules or the levels change. Any other change is a fault.

## Not done

- It has not run on a real PocketOS device. Every test uses the host of this repo.
- Nobody has played all levels by hand yet. The search shows that they can be won, not how hard they feel.
- A screen that stands up is not supported; the game asks to turn it.
