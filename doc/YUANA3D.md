# YUANA 3D

The iguana of [YUANA](YUANA.md) in three dimensions, drawn by FENIX. She walks
freely through three levels: a beach, a slide and a row of lianas. The fourth level
is a run along the shore to the lighthouse. Team Dushi made it for PocketOS Labs.
The words in the game are Dutch.

[The contract](YUANA3D-CONTRACT.md) and [the drawings](../src/apps/yuana3d/design.svg)
were made before the code.

## Playing

Collect enough mangoes and the door of the lighthouse opens.

| In a level | Keyboard | Gamepad | Fingers |
| --- | --- | --- | --- |
| Walk | Arrows or W A S D | Left stick or pad | Left side of the screen |
| Jump, let go of a liana | Space | A | Button at the bottom right, or a tap on the right side |
| Turn the camera | Q E R F, or drag the mouse | Right stick | Swipe on the right side |
| Pause | Escape or P | Start | Button at the top right |

In the run a swipe or an arrow to the side changes lane, up jumps and down ducks.

## Building

```sh
sh build.sh yuana3d-fast             # All rules of the contract.
sh build.sh yuana3d-fast --sanitize  # The same, and also finds memory faults.
sh build.sh yuana3d-web              # Needs Emscripten 3.1.74.
node tests/yuana3d/browser_test.js   # The page in Chromium. Needs Playwright.
```

The page is `build/yuana3d/web/index.html`. The Core comes from the same pinned
checkout as for YUANA, and a Mac needs the same case-sensitive disk.

## How it is made

| File | What it does |
| --- | --- |
| `src/apps/yuana3d/walk`, `levels.h` | The rules and the maps of the free levels |
| `src/apps/yuana3d/game` | The rules and the track of the run |
| `src/apps/yuana3d/shapes` | Every figure, built from triangles in code |
| `src/apps/yuana3d/painter` | Prepares triangles for FENIX |
| `src/apps/yuana3d/view`, `land.cpp` | The camera and the picture, for the run and for the levels |
| `src/apps/yuana3d/songs`, `music` | The songs, and the player that mixes them with the effects |
| `src/apps/yuana3d/yuana3d` | The PocketOS app: hands, menus and progress |
| `src/yuana3d_host`, `web/yuana3d` | A PocketOS device made of memory, and the page around it |

## Music

| Level | Song | Beats per minute |
| --- | --- | --- |
| Beach | Bon Bini | 108 |
| Slide | Roetsj | 138 |
| Lianas | Liaan | 100 |
| Run | Naar de Vuurtoren | 152 |

The songs are text in `songs.cpp`: one character for each sixteenth of a drum, a
bass or a pluck, and note names for the melody. `music.cpp` lets RIDDIM's own player
and synths play them while the game runs. The effects, and the steel band in the
menus, come from `src/apps/yuana/sound.cpp`.

`build/yuana3d/music_test <folder>` writes each song there as a `.project` that
RIDDIM Studio can import, and its first 100 seconds as raw stereo PCM16.

## Speed

The painter takes two ideas from the SuperTuxKart work in PR #12: calculate each
corner once, and drop triangles that cannot be seen before FENIX gets them. It
hands the rest to `fenix3d_render_prepared`. Rule V4 checks that every pixel stays
the same. On a laptop this saved 5 to 15 percent of the time for a picture. Most of
the remaining time goes to filling pixels.

## Changing something

After a change to a level, the rules or the cards, run
`python3 tools/build_yuana3d.py design` and look at the drawing. The cards in
`tests/yuana3d` are written by hand, and the tests replay them in the game.
`outcome.h` and `walk_outcome.h` hold the outcome of a long game with fixed
buttons. They only change when the rules or the levels change.

## Not done

- It has not run on a real PocketOS device or on an iPad. One person played it on an Android device, where it ran well.
- It is not in the Labs web build or its index yet.
