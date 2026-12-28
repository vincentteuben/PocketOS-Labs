# YUANA: contract

YUANA is a side-scrolling platform game for PocketOS. A little iguana runs from
the beach of Aruba to the lighthouse. This page says what the game promises. It
was written before the code, and each rule has at least one test with its number
in the name. `sh build.sh yuana-fast` fails when a rule has no passing test.

One tile is 48 units. The game takes 60 steps per second.

## The rules of the game (`game.h`)

**Before:** a level is a rectangle of 14 rows with exactly one start and one
goal, known signs only, and at most
256 columns, 96 moving things, 24 loose planks and 32 flowers.
When that is not so, `start()` returns false and the game does not change.

| Rule | Promise |
| --- | --- |
| G1 | The same level and the same buttons give the same game, bit for bit, on every device. Whole numbers only; no clock and no chance |
| G2 | Yuana is never inside the ground, whatever buttons are pressed. The left, right and upper edge of a level hold |
| G3 | A full jump rises at least 3 tiles and less than 4. A short press gives a lower jump |
| G4 | A jump still works 6 steps after leaving an edge, and when pressed up to 6 steps before landing |
| G5 | Being hit costs exactly one heart. The next 90 steps no animal or sharp thing can hurt Yuana |
| G6 | Landing on top of an animal removes it, makes Yuana bounce and costs nothing, also when two animals are in the same place |
| G7 | Falling out of the level costs one heart and brings Yuana back to the last flag, or to the start |
| G8 | A mango counts once. Every 25th mango gives one heart back, never more than 3 hearts |
| G9 | At the goal the level is won, without hearts it is lost. After that no button changes the result |

## The levels (`levels.h`)

| Rule | Promise |
| --- | --- |
| L1 | Every level can be finished, with all its flowers, and without losing a heart. A recorded route proves it |
| L2 | Every level has exactly 3 flowers and at least 25 mangoes |
| L3 | Every mango can be reached, without losing a heart on the way |

## The app (`yuana.h`)

**Before:** the screen is 480 to 1280 pixels wide, 270 to 960 high and
lies down: at least 4 wide for every 3 high. Otherwise the app says that the screen
does not fit, or asks to turn it, and does not draw outside it.

The app reads PocketOS contracts only: `Touch`, `Keyboard` and `Gamepad` for the
buttons, the PCM16 format of `Audio` for sound, app storage for progress.
Each of them may be missing.

| Rule | Promise |
| --- | --- |
| A1 | Two fingers work at the same time: one runs, the other jumps |
| A2 | Leaving the app, losing the window or PULSE lying over the game pauses it. Then no step is taken, no button stays pressed, and what is touched in PULSE does nothing in the game |
| A3 | Finished levels and flowers are kept. A damaged or missing file means a new start, never a crash |
| A4 | When saving fails, the app says so. It never says that something was saved when it was not |
| A5 | Sound is stereo PCM16 at 44100 Hz, it never clips over, and it is silent when paused or switched off |
| A6 | A picture is a function of the game: drawing never changes the game |

## Always

- PocketOS Core stays as it is at the pinned commit.
- All drawings, levels, music and sounds are our own. No picture, level, name or
  tune of another game is used.
- Nothing is sent anywhere.
