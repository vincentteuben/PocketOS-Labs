# Wolfenstein 3D in PocketOS Labs

## Contract

**In:** the original shareware archive `1wolf14.zip` (episode 1, version 1.4), and the player's keys or touches.

1. **Original data or nothing.** The page starts only with the archive whose SHA-256 is pinned. The user selects their own complete, unmodified authorized archive from their device once. The browser stores only that verified original ZIP in IndexedDB and checks its size and SHA-256 again whenever it restores it. Apogee is named and `VENDOR.DOC` is readable after local selection. If the archive is missing or different, the page says so and does not start.
2. **A PocketOS app.** The game is a tile in the original launcher. Opening it leads to level 1, where the player can walk, shoot and open doors.
3. **HOME pauses.** Outside the app the game clock stands still and no sound is made. Coming back continues at the same place. The same holds when the player clicks outside the page while playing: the page says it is paused, and a click continues the game.
4. **Sound.** The game's own music and effects are heard, and follow the PocketOS volume.
5. **Saved games stay.** A game saved in the menu is still there after the page is reloaded.
6. **Quitting is safe.** Leaving through the game's own Quit returns to the start page.

**Always true:** the engine and PocketOS Core are compiled from pinned, unmodified sources, and no game data is stored in this repository.

## Test vector

These values do not come from our code.

| Value | Source |
|---|---|
| Names and sizes of the eight data files and `wolf3d.exe` | Section 3.A.1 of `VENDOR.DOC` |
| Level 1 starts with 100% health and 8 bullets | The game's original rules |
| One shot costs one bullet | The game's original rules |

Test names start with the rule they prove. `tests/wolf/acceptance.cjs` fails if a rule has no test.

## How it works

The engine is [Intenseflow](https://github.com/fabiangreffrath/wolf4sdl), the maintained successor of Wolf4SDL, used under the GPL. It normally talks to SDL3. `src/wolf/sdl_shim.cpp` implements the SDL3 calls it makes: one RGB565 picture out, keys in, and sound on demand.

The engine is one long program with its own waits, so it runs on an Emscripten fiber. PocketOS gives it one slice per displayed frame, only while its app is open. PocketOS shows the picture through its public `draw_rgb565_frame` call.

The browser checks `1wolf14.zip`, opens it and reads Apogee's installer file with Mark Adler's `blast`. The archive itself is never changed.

## Build and test

The build includes the existing engine and browser adapter only. No game archive is necessary to build or test the loader. On iPad, select your own authorized original `1wolf14.zip` using Safari Files. The ZIP is checked locally and is not uploaded; the verified ZIP is cached in IndexedDB and restored automatically after reload. The Start button remains necessary for Safari audio activation. If storage is unavailable or cleared, select the ZIP again. The Forget local ZIP button clears only the archive, not saved games. Saved games stay in their separate browser storage.

```sh
python3 tools/build_wolf.py
node tests/wolf/loader.cjs
BROWSER=webkit node tests/wolf/loader.cjs
# Optional gameplay acceptance with an explicit authorized local file:
WOLF_ARCHIVE=/path/to/your/1wolf14.zip node tests/wolf/acceptance.cjs
```

The data-free tests verify file rejection, local archive storage and reload, revalidation, deletion, storage-failure fallback, no game-data network requests, true Silk boot, and the fullscreen controls. They do not prove gameplay or sound acceptance.

## Not included

- Mouse look and game controllers.
- The registered episodes: Apogee's terms cover episode 1 only.
- A native build for the Tab5 or Linux.
- A check by ear, on a real phone or on an iPad.

## Pages release

Only the source-only engine/adapter build is published. Game data is not fetched, included or hosted. Real gameplay acceptance remains conditional on a user-supplied archive.
