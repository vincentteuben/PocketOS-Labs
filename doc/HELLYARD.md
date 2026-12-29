# HELLYARD

A shooting game for two, drawn by FENIX. Choose who you are, Wrecker, Hangman, Banshee or
Anvil, and where you fight: in HELLYARD (an old refinery), GOLD MILL, DRY DOCK, DEAD HOTEL or
OLD TOWN:
two people on two devices, or one person against the computer. The first one with ten
points wins. Team Dushi made it for PocketOS Labs.

[The contract](HELLYARD-CONTRACT.md) and [the drawings](../src/apps/hellyard/design.svg)
were made before the code.

## Playing

| | Keyboard and mouse | Gamepad | Fingers |
| --- | --- | --- | --- |
| Walk | W A S D | Left stick | Left thumb |
| Aim | Mouse, or arrows | Right stick | Swipe with the right thumb |
| Shoot | Left button, or Enter | R1 or R2 | Red button, which also aims |
| Jump | Space | A | Button with the arrow |
| Dynamite | Right button, G or F | L1 or L2 | Button with the stick |
| Weapon | 1 to 4, wheel, E, Q for the last one | X and Y | Tap the weapon |
| Pause | Escape or P | Start | Button at the top right |

## A friend

One player gets an ID of four letters and numbers, the other one types it. PeerJS, a free
public service, passes on one message each way (`web/hellyard/meet.js`); after that the
service is let go. When it can not be reached there are long codes, which need no service:
one player makes a code and sends it, the other one sends a code back. Either way the two
devices talk directly, over WebRTC. There is no server for the game. A code holds the
address of a device. For a friend somewhere else the browser asks a STUN server of
Cloudflare for that address; on the same wifi it asks nobody.

Both devices calculate the whole fight. They send each other only their hands, and guess
the hands that are still on their way. A wrong guess is played again (`link`).

Two people on two different networks have played it with a short ID (29 December 2026).
A direct connection does not work on every network. Mobile internet often refuses it.

## Building

```sh
sh build.sh hellyard-fast             # All rules of the contract.
sh build.sh hellyard-fast --sanitize  # The same, and also finds memory faults.
sh build.sh hellyard-web              # Needs Emscripten 3.1.74.
node tests/hellyard/browser_test.js   # The page in Chromium. Needs Playwright.
```

The page is `build/hellyard/web/index.html`. It is one file and also works from a disk.

## How it is made

| File in `src/apps/hellyard` | What it does |
| --- | --- |
| `rules`, `arena` | The fight and the five fields, in whole numbers |
| `link` | The same fight on two devices |
| `rival` | The computer as a player: it gives hands, like everybody |
| `heroes.h` | The names, colours and sayings of the four heroes |
| `shapes`, `canvas` | Figures, weapons and paint, all made in code: what the game falls back on |
| `pictures`, `pictures.bin` | Sky, refinery, weapons and heroes, made in Blender |
| `painter`, `fire`, `view` | Light, smoke and the camera, drawn by FENIX |
| `sound`, `sounds.bin` | Sounds, voices and music |
| `hellyard` | The PocketOS app: menus, hands and the words over the picture |

`src/hellyard_host` is a PocketOS device made of memory, and `web/hellyard` the page around it.
`web/hellyard/yard.webp` is the refinery with its light, also made in Blender; the page gives it to the game.
`yard1.webp` to `yard4.webp` and `sky1.webp` to `sky4.webp` are the other fields. The page unpacks one when
somebody chooses that field, so they do not make the start slower.
[tools/blender](../tools/blender/README.md) tells how these pictures are made.

The music, the voices and the sound effects were made with AI (ElevenLabs).
`tools/pack_hellyard_sounds.py` packs them, and `tools/pack_hellyard_voices.py` adds those of
Banshee and Anvil.

## Not done

- It has not run on a real PocketOS device or an iPad. An earlier version was played on an Android phone.
- ALL IN ONE integrates the same native app in the single Core, using its original two-thumb controls, shared device contracts, and peer transport. Physical iPad acceptance remains separate.
