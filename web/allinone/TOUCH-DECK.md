# PocketOS Touch Deck — seven game profiles

One virtual Gamepad::State drives the same Core in ALL IN ONE. The accepted
DOOM reference layout is retained; the other profiles use the same controls,
theme colours, pointer handling and lifecycle. The profile follows the active
game automatically; apps and the guest-file picker do not show game controls.

| Game | Left thumb | Right thumb |
| --- | --- | --- |
| DOOM / Wolfenstein | Move, turn, strafe | Fire, use, OK, menu |
| Neverball | Tilt and menu navigation | Camera left/right/view, OK, menu, restart |
| SuperTuxKart | Steering | Accelerate, brake, OK, menu |
| CASIBARI | Four directions | Hold Hap while moving to bite; Bomb/OK, retry, map |
| GRAVITOM | Orbit, body target, angle (according to phase) | Next, force −/+ |
| YUANA | Left/right, up (map), dig | Jump/OK, tongue, pause |

SuperTuxKart's original FENIX quality choices are available above the race:
FAST (0), QUALITY (1, default), QUALITY + AA (2). The selector calls the
existing engine's quality function and reports measured FENIX frames/sec.
It is not a switch to an unrelated renderer.

Touch on/off hides the gameplay deck without resizing the framebuffer or
disabling keyboard/controller input. The preference is shared across games
and saved locally. The ellipsis opens HOME, PULSE and fullscreen. Native
game UI (body selection, power slider, game menus) remains directly usable.
Fullscreen uses the browser API when available; iPad standalone mode can
also be launched via Add to Home Screen.

Every pointer has its own contact. Duplicate controls do not double an axis;
opposites cancel. Quick taps receive an 85 ms minimum gate. Pointer cancel,
lost capture, visibility loss, app changes, HOME and PULSE clear held input.
Standard gamepads and keyboard are independent input sources. Legacy game
adapters translate the common state only at the existing engine boundary.

Native GRAVITOM preserves direct drag and both AIM stages; YUANA and CASIBARI suppress
duplicate painted gameplay buttons only in ALL IN ONE. The pinned production
Core and contracts are unchanged.
