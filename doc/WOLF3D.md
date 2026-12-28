# Wolfenstein 3D in PocketOS Labs

## Contract

**In:** the original shareware archive `1wolf14.zip` (episode 1, version 1.4), and the player's keys or touches.

1. **Original data or nothing.** The page starts only with the archive whose SHA-256 is pinned. It is offered complete and unmodified, with Apogee named and `VENDOR.DOC` readable on the page. If the archive is missing or different, the page says so and does not start.
2. **A PocketOS app.** The game is a tile in the original launcher. Opening it leads to level 1, where the player can walk, shoot and open doors.
3. **HOME pauses.** Outside the app the game clock stands still and no sound is made. Coming back continues at the same place.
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
