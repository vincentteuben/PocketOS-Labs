# GRAVITOM – official design reference

**Cinema Loop · Design baseline 01**

Game build: [`b93550b`](https://github.com/vincentteuben/PocketOS-Labs/commit/b93550bc6e3b0d30ef137a2bf47846a34e07c62b) (owner accepted on iPad).

Original procedural arcade app, no imported game geometry, artwork or music.
Uses the pinned RC1 native app context, PocketGUI and Silk, and FENIX triangle
rasterization into its RGB565 framebuffer. The browser only provides display,
touch, audio transport, and best-score storage. No WebGL.

## Design reference — Cinema Loop

Six unretouched 1280 × 720 PocketOS framebuffer captures define the current
visual baseline: light and dark for each of the three stable player states.
They come from a native acceptance run using `sh build.sh gravitom-native`,
with the theme toggled while the scene is stationary. The dark images are
pixel-identical to the previous design lock. The AIM pairs show the same yaw,
pitch and 75% force; both result images show the same 3,789-point outcome.
They are not mockups or a separate web UI.

![GRAVITOM design overview: three states, light and dark, side by side](gravitom-design/GRAVITOM-design-overview.png)

[Open the full-resolution overview](gravitom-design/GRAVITOM-design-overview.png).

| State | Light | Dark | Primary action |
| --- | --- | --- | --- |
| Overview | [PNG](gravitom-design/01-overview-light.png) | [PNG](gravitom-design/01-overview.png) | AIM |
| Aim | [PNG](gravitom-design/02-aim-light.png) | [PNG](gravitom-design/02-aim.png) | DISMOUNT |
| Dismount result | [PNG](gravitom-design/03-dismount-result-light.png) | [PNG](gravitom-design/03-dismount-result.png) | TRY AGAIN |

### Visual and interaction rules

- One PocketOS identity: shared theme controls, typography and blue accent.
- Keep the 3D viewport primary, a compact header and minimal footer.
- Fixed bottom-right primary action: AIM → DISMOUNT → TRY AGAIN → AIM.
- The arrow and FORCE are exclusive to aim. The overview and result remain uncluttered.
- The final score and highlighted damage must remain readable in both themes.
- Do not silently change physics, score persistence or camera flow when iterating artwork.

**Design review note:** the captured light-theme platform and floor have low
contrast in AIM. This is a candidate for the next sprint; the reference
captures deliberately preserve the actual accepted build.

### 1. Overview

Full staircase and standing dummy. The camera waits for AIM; no arrow or FORCE
slider is shown. Best score remains visible.

### 2. AIM

A smooth camera flight reveals the arrow. Drag the arrow to aim and tap or drag
FORCE from 10–100%. The default is 100%; the chosen force is carried into the
next attempt, but returns to 100% when the app is freshly loaded. The slider is
shown and active only once the AIM camera has arrived. DISMOUNT launches the
articulated robot at the selected force after pulling the camera back.

### 3. Dismount result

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
