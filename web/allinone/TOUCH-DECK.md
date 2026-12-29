# PocketOS Touch Deck — DOOM reference

The DOOM tile uses a shared virtual `Gamepad::State`, not synthetic key events.
Layout: six directional buttons under the left thumb (strafe left, forward,
strafe right / turn left, back, turn right); four actions under the right
thumb (Fire, Use / OK, Menu). It floats over the one Core framebuffer with
large targets, a clear center, and the active PocketOS light/dark theme.

The top-right Touch on/off button hides or restores **all** gameplay touch
buttons, leaving a small restore control. Preference is saved locally. The
ellipsis opens HOME, PULSE and fullscreen. The fullscreen option uses the
browser API if available; otherwise the Labs UI expands to its viewport
without pretending browser chrome is hidden. Use Add to Home Screen on iPad
for standalone display. The outer Silk edge bands remain available.

## State mapping

| DOOM action | PocketOS Gamepad state |
|---|---|
| Forward / back | Left Y + / - (Up / Down on hardware) |
| Turn left / right | Right X - / + (Left / Right on hardware) |
| Strafe left / right | Left X - / + |
| Fire | R1 or right trigger |
| Use | X |
| OK | A |
| Menu | Start |

Every pointer has its own contact, including simultaneous move and fire.
Two contacts on one button do not double an axis; opposing controls cancel.
Quick taps receive an 85 ms minimum gate. Pointer cancellation, lost capture,
visibility loss, app changes, HOME and PULSE clear held input. The hidden
virtual deck does not disable keyboard or a standard browser gamepad.

Raw 14-button, four-axis, two-trigger snapshots are normalized to the pinned
Core contract before the DOOM bridge translates them to legacy engine keys.
The original keyboard source is merged independently, avoiding premature
release when two sources hold the same action. Other games keep their
existing controls until the DOOM reference has been accepted on hardware.
No changes to the pinned production Core or contracts.
