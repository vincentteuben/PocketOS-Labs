# YUANA 3D: contract

YUANA 3D is a running game for PocketOS. The camera follows a little iguana who
runs along the shore of Aruba by herself. The player steers, jumps and ducks.
This page says what the game promises. It was written before the code, and each
rule has at least one test with its number in the name. `sh build.sh yuana3d-fast`
fails when a rule has no passing test.

Lengths are whole millimetres. The game takes 60 steps per second. The track has
three lanes of 1800 mm. A row is one place on the track with things to avoid.

## The run, level 4 (`game.h`)

**Before:** any seed is good. A press is one press: holding a button does not repeat it.

| Rule | Promise |
| --- | --- |
| R1 | The same seed and the same presses give the same run, bit for bit, on every device. Whole numbers only; no clock and no other chance |
| R2 | A press to the side moves Yuana exactly one lane, in 10 steps. She never leaves the three lanes |
| R3 | A jump rises more than 1700 mm and less than 2000 mm: over a crab and a log, never over a rock |
| R4 | A jump pressed up to 8 steps before landing still works. Down in the air brings her to the ground sooner, and there she ducks |
| R5 | She ducks for 36 steps and then fits under a net. Standing she does not. A jump ends it at once |
| R6 | A hit costs exactly one heart. The next 90 steps nothing can hurt her |
| R7 | Landing on a crab removes it, makes her bounce and costs nothing |
| R8 | A mango counts once. Every 25th mango gives one heart back, never more than 3 hearts |
| R9 | Without hearts the run is over. After that no press changes the result |
| R10 | She begins at 9 metres per second, never slows down and never goes faster than 17.4 |
| R11 | The lighthouse stands at 1500 metres. Passing it finishes the level, once. She may run on for a longer record |

## The track

| Rule | Promise |
| --- | --- |
| T1 | Every track can be run without losing a heart, whichever lane she prefers |
| T2 | There are at least 64 steps between two rows, at the speed she has there |
| T3 | Every mango can be taken, without losing a heart on the way |
| T4 | A run begins with one crab, one rock, one log and one net, so that each can be learned |
| T5 | At most 320 things exist at the same time, and nothing appears closer than 200 metres ahead |

## Free levels (`walk.h`)

The main game: levels to walk around in, with a slide and lianas for speed. The run
above is the fourth level. These rules, the drawings and the levels were
written before the code.

A level is a map of cells of 2000 mm. A letter is the height of a cell in steps of
500 mm, or water. The hands give a direction in the world, from -100 to 100 on both
axes, and a press to jump. The camera has its own rules below.

| Rule | Promise |
| --- | --- |
| W1 | The same level and the same hands give the same walk, bit for bit |
| W2 | She walks in every direction, equally fast: at most 120 mm in a step |
| W3 | A step of 500 mm she walks up. Up to 1500 mm she can jump. A higher wall stops her |
| W4 | Water costs one heart and brings her back to the last parasol, or to the start |
| W5 | A crab costs one heart, and then 90 steps nothing hurts. Landing on it chases it away |
| W6 | On the slide she goes faster downhill, up to 300 mm in a step. She can steer and hop but never fall off. At the end she flies on with her speed |
| W7 | A jump towards a liana grabs it. She swings, and the hands can swing her higher. A jump lets go, and she keeps her speed |
| W8 | A mango counts once. The door of the lighthouse opens when she has enough of them |
| W9 | Only the open lighthouse ends a level. Without hearts the level is over |

| Rule | Promise |
| --- | --- |
| L1 | Every level can be finished without losing a heart, and every mango in it can be taken on the way |
| L2 | A map is closed: around it lies water, and every thing stands on dry land, but for lianas and what floats over the slide |

## The camera and the picture (`view.h`)

| Rule | Promise |
| --- | --- |
| V1 | In a level the player turns the camera all the way round, and up and down between 4 and 63 degrees: a finger on the right side, Q E R F, a mouse that drags while keys walk, or the right stick |
| V2 | The camera stays 120 steps where the hands put it. After that it comes behind her again while she walks |
| V3 | Nothing jumps into the picture of the run: a new thing begins in the colour of the haze and comes closer from there |
| V4 | Yuana 3D prepares its triangles itself: every corner once, and nothing for what cannot be seen. The picture is the same, pixel for pixel, as when FENIX does all the work |
| V5 | Around each level lie other islands. Whichever way she looks, there is more than sea |
| V6 | What is left out because it lies outside the picture really lies outside it: the picture of a level is the same as when nothing is left out |

## The app (`yuana3d.h`)

**Before:** the screen is 320 to 1280 pixels wide and 270 to 1280 high, lying down
or standing up, and at most 2.4 times as long as it is wide. Otherwise the app says
that the screen does not fit.

The app reads PocketOS contracts only: `Touch`, `Keyboard` and `Gamepad` for the
presses, the PCM16 format of `Audio` for sound, app storage for the record. Each
of them may be missing. The picture is made by FENIX of the pinned PocketOS Core.

| Rule | Promise |
| --- | --- |
| A1 | A swipe to a side steers, up jumps and down ducks, already while the finger moves. A tap jumps. A finger that stays down can swipe again |
| A2 | Leaving the app, losing the window or PULSE lying over the game pauses it. Then no step is taken |
| A3 | The longest run and the most mangoes are kept. A damaged or missing file means a new start, never a crash |
| A4 | When saving fails, the app says so. It never says that something was saved when it was not |
| A5 | Sound is silent when paused or switched off |
| A6 | A picture is a function of the game: drawing never changes the game |
| A7 | From the title she goes to the choice: three free levels and the run as the fourth, with a finger, keys or a gamepad. After a level comes the next one |
| A8 | In a level the left thumb is a stick wherever it lands, and forward is where the camera looks. A second finger on the right jumps meanwhile: at once on the button, elsewhere with a tap. Arrows with the space bar and a gamepad do the same |
| A9 | The best of each level is kept: most mangoes and least time. Records of the first versions, without all levels, are still read |

## The music (`songs.h`, `music.h`)

**Before:** `update` is called for every picture, and `fill` by one audio thread.

| Rule | Promise |
| --- | --- |
| M1 | Each of the four levels has a song of its own that begins when the level begins. The title and the choice have the steel band of the first YUANA |
| M2 | A song uses the notes of its key only, and where its melody sounds on the first beat of a bar, that note belongs to the chord |
| M3 | Every part of a song can be heard, no sample reaches the limit, not even with all effects at once, and the songs differ at most 3 dB in loudness |
| M4 | A song that has ended begins again by itself, within 6 seconds |
| M5 | While paused or switched off a song stands still. After that it goes on where it was |
| M6 | A song is a project of RIDDIM with synths only and no recordings: RIDDIM's own file format keeps it unchanged |

Whether a song is nice, a person judges by ear.

## The graphic contract

`src/apps/yuana3d/design.svg` shows the maps of the levels, the screens and the
start of the run, and the rules R2 to R9 as pictures of before and after. The pictures are written by hand in
`tests/yuana3d/cards.h` and `walk_cards.h`, with W2 to W9, and V1 and V2 in `view_cards.h`; the sheet is drawn from them.

| Rule | Promise |
| --- | --- |
| G1 | Every picture of before and after happens exactly so in the game |
| G2 | Every picture of the free levels happens so in the game, at most 800 mm from the drawn place |
| G3 | Every picture of the camera happens so in the game, at most 8 degrees from the drawn angle |

The screens on the sheet are sketches. Whether the app looks like that, a person
judges from the pictures that `tests/yuana3d/app_test.cpp` makes. After a change:
`python3 tools/build_yuana3d.py design`.

## Always

- PocketOS Core and FENIX stay as they are at the pinned commit.
- All shapes, tracks, music and sounds are our own.
- Nothing is sent anywhere.
