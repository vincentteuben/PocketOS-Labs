# GRAVITOM – a PocketOS FENIX test robot

Original procedural arcade app, no imported game geometry, artwork or music.
Uses the pinned RC1 native app context, PocketGUI and Silk, and FENIX triangle
rasterization into its RGB565 framebuffer. The browser only provides display,
touch, audio transport, and best-score storage. No WebGL.

- AIM or touch the view: camera pans to the robot's back.
- Drag horizontally or vertically in the view to adjust yaw/pitch. FORCE sets the impulse.
- DISMOUNT: camera pans back to the overview, then the articulated body launches.
- RESET restores the robot to the landing.
- HOME returns to the real Silk Launcher; Resume keeps the native app state.
- Theme button calls the PocketOS THEME service; PULSE still handles volume.
- Score represents impact energy and simulated component wear, not real injury.
  The best result is saved locally through the PocketOS storage API.
- Placeholder push / clink / thud effects reuse the Labs native PCM synth;
  browser audio unlocks on a user gesture.

3D physics is experimental: fixed 120 Hz position constraints on 13 masses,
spherical contacts with 3D stair boxes, compliant braces, restitution/friction, bounded nine
second trials. This is not a full rigid-body physics engine or an anatomical
model. Limbs articulate but do not detach. Simplified stair contact may not
capture every lateral collision. The RC1 2D Game library updates the little
impact-feedback entities; FENIX draws the 3D scene. The visual renderer uses
flat-faceted procedural geometry and simple contact shadows, not the mockup's
high-detail render. No protected Core or contract changes.

FAST checks deterministic physics, articulation, bounded simulations and actual
FENIX pixels; native acceptance covers touch, camera, PCM, score and Silk
navigation. Browser acceptance runs on Chromium and WebKit before Pages.
Physical iPad acceptance remains an owner test.
