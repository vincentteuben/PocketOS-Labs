# GRAVITOM – a PocketOS FENIX test robot

Original procedural arcade app, no imported game geometry, artwork or music.
Uses the pinned RC1 native app context, PocketGUI and Silk, and FENIX triangle
rasterization into its RGB565 framebuffer. The browser only provides display,
touch, audio transport, and best-score storage. No WebGL.

## Design reference — Cinema Loop

These three unretouched 1280 × 720 dark-theme native PocketOS frame captures
are the design reference. They come from one tested run of `sh build.sh gravitom-native`,
not a mockup or a separate web UI. The corresponding light theme is driven by
PocketOS THEME. Preserve the screen hierarchy, minimal footer and single primary
button at bottom right across future visual iterations.

### 1. Overview

![Full staircase and standing dummy; AIM at bottom right](gravitom-design/01-overview.png)

Full staircase and standing dummy. The camera waits for AIM; no arrow or FORCE
slider is shown. Best score remains visible.

### 2. AIM

![Rear camera; blue arrow; FORCE set to 75%; DISMOUNT](gravitom-design/02-aim.png)

A smooth camera flight reveals the arrow. Drag the arrow to aim and tap or drag
FORCE from 10–100%. The default is 100%; the chosen force is carried into the
next attempt, but returns to 100% when the app is freshly loaded. The slider is
shown and active only once the AIM camera has arrived. DISMOUNT launches the
articulated robot at the selected force after pulling the camera back.

### 3. Dismount result

![Cinematic close-up of the dummy, final score, and TRY AGAIN](gravitom-design/03-dismount-result.png)

A cinematic follow camera, impact-only slow motion and original PCM crack and
cartoon vocal cues lead to the close-up score reveal and highlighted damaged
parts. TRY AGAIN flies back to the full overview, where the reset dummy waits
for another AIM press. No slider or reset clutter appears here.

## Behaviour

- HOME returns to the real Silk Launcher; Resume keeps the native app state.
- Theme button calls the PocketOS THEME service; PULSE still handles volume.
- The V2 score rewards distinct stair contacts and simulated component wear;
  floor and outer side contacts earn at most 120 points in a round. This is
  fictional crash-test damage, not real injury. Best score is saved locally
  through the PocketOS storage API. Changes to aiming power do not change the
  scoring rules or saved score format.
- Eight original synthetic PCM cues; browser audio unlocks on a user gesture.

3D physics is experimental: fixed 120 Hz position constraints on 13 masses,
spherical contacts with 3D stair boxes, compliant braces, restitution/friction,
bounded trials. This is not a full rigid-body physics engine or an anatomical
model. Limbs articulate but do not detach. FENIX renders the faceted procedural
geometry, contact shadows and impact particles. No Core or contract changes.

FAST checks deterministic physics, 952 launch combinations, articulation,
bounded simulations and actual FENIX pixels; native acceptance covers touch,
slider endpoints and drag, the actual selected impulse against a deterministic
physics reference, camera cycle, PCM, score and Silk navigation. Browser
acceptance runs on Chromium and WebKit before Pages. Physical iPad acceptance
remains an owner test.
