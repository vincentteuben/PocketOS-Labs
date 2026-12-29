# GRAVITOM – official design reference

**ARENA V2 · Design baseline 02 — owner approved 2026-12-29**

The previous [Cinema Loop baseline 01](gravitom-design/GRAVITOM-design-overview.png)
and its individual captures remain archived. Its game build
[`b93550b`](https://github.com/vincentteuben/PocketOS-Labs/commit/b93550bc6e3b0d30ef137a2bf47846a34e07c62b)
was accepted on iPad. ARENA V2 supersedes the visual baseline, not its gameplay.

Original procedural arcade app, no imported game geometry, artwork or music recordings.
Uses the pinned RC1 native app context, PocketGUI and Silk, and FENIX triangle
rasterization into its RGB565 framebuffer. The browser only provides display,
touch, audio transport, and best-score storage. No WebGL.

## Official design reference — ARENA V2

Six actual 1280 × 720 PocketOS framebuffer captures from the approved arena
prototype define the visual baseline: light and dark for all three stable
player states. Each pair uses a matched camera, robot pose and ring phase.
AIM uses 75% force; both result captures show 3,789 points, 6 steps and 3
damaged components. The prototype froze ring phase only for paired stills;
the playable build animates it continuously. No mockups or separate web UI.

![GRAVITOM ARENA V2: three screens in light and dark](gravitom-design/arena-v2/GRAVITOM-Arena-V2-design.png)

[Full-resolution design board](gravitom-design/arena-v2/GRAVITOM-Arena-V2-design.png).

| State | Light | Dark | Primary action |
| --- | --- | --- | --- |
| Overview | [PNG](gravitom-design/arena-v2/overview-light.png) | [PNG](gravitom-design/arena-v2/overview-dark.png) | AIM |
| Aim | [PNG](gravitom-design/arena-v2/aim-light.png) | [PNG](gravitom-design/arena-v2/aim-dark.png) | DISMOUNT |
| Dismount result | [PNG](gravitom-design/arena-v2/result-light.png) | [PNG](gravitom-design/arena-v2/result-dark.png) | TRY AGAIN |

### Visual and interaction rules

- One PocketOS identity: shared theme controls, typography and blue accent.
- Keep the 3D viewport primary, a compact header and minimal footer.
- Fixed bottom-right primary action: AIM → DISMOUNT → TRY AGAIN → AIM.
- The arrow and FORCE are exclusive to aim. The overview and result remain uncluttered.
- The final score and highlighted damage must remain readable in both themes.
- Do not silently change physics, score persistence or camera flow when iterating artwork.

- Use a circular machined arena, titanium staircase with dark stringers,
  inset treads and red/blue safety lights. Keep the standing blue dummy,
  soft grey joints, dark feet and white accents. Damaged parts turn red.
- Two segmented light rings counter-rotate (6 s and 9 s per revolution);
  inner deck arcs turn at half outer speed (12 s). Red and blue panels pulse
  smoothly in opposition over 3 s, without abrupt flashing. Layered
  coloured faces/edges simulate glow using ordinary RGB565 FENIX geometry.
- Dark theme uses deep navy; light theme uses pale aluminium with contrasting
  steel trim. Saturated red/blue lights and dummy identity remain consistent.
- The presentation clock advances independently of fixed-step physics and
  persists across rounds, including AIM and result. The arena rim is
  decorative; the existing stair/ground collision system is unchanged.

### 1. Overview

Full circular arena, complete staircase and standing dummy. The camera waits for AIM; no arrow or FORCE
slider is shown. Best score remains visible.

### 2. AIM

A smooth camera flight reveals the arrow. Drag the arrow to aim and tap or drag
FORCE from 10–100%. The default is 100%; the chosen force is carried into the
next attempt, but returns to 100% when the app is freshly loaded. The slider is
shown and active only once the AIM camera has arrived. DISMOUNT launches the
articulated robot at the selected force after pulling the camera back.

### 3. Dismount result

A cinematic follow camera, impact-only slow motion and original sampled PCM crack and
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
- Eleven native PCM cues and the original **SHOWTIME** electronic
  soundtrack; browser audio unlocks on a user gesture. The PocketOS PCM
  callback runs the 136 BPM, 16-bar stereo sequencer, with state-dependent
  energy, impact ducking, and a soft limiter. HOME detaches the PCM stream;
  resume continues it. PULSE and the browser sound control still apply.

3D physics is experimental: fixed 120 Hz position constraints on 13 masses,
spherical contacts with 3D stair boxes, compliant braces, restitution/friction,
bounded trials. This is not a full rigid-body physics engine or an anatomical
model. Limbs articulate but do not detach. FENIX renders the faceted procedural
geometry, contact shadows and impact particles. No Core or contract changes.

FAST checks deterministic physics, 952 launch combinations, articulation,
bounded simulations, arena framing, phase/rotation/pulse checks and actual FENIX pixels; native acceptance covers touch,
slider endpoints and drag, the actual selected impulse against a deterministic
physics reference, camera cycle, PCM, score and Silk navigation. Browser
acceptance runs on Chromium and WebKit before Pages. Physical iPad acceptance
remains an owner test.


## SHOWTIME — animation and sound pass

The ARENA V2 design reference is unchanged. The new presentation layer
poses a display-only copy of the standing robot, with planted feet,
bracing and breathing. A light packet animates along the aiming arrow;
the platform gathers energy during the launch camera flight. The crane
path curves to the rear of the robot, tracks the fall with a dolly arc,
gently jolts and punches in at impacts, and continues the result orbit.
Depth-tested shockwaves originate at actual contacts, numbered tread
lights briefly light up, and debris has directional streaks. The score
reveal and damaged-part halos animate, with a record indication occupying
the existing BEST label rather than a new control.

No change to the original fixed-step simulation, score format, input
mapping, approved design screenshots, Core pin, or stable Pages routes.
The soundtrack is composed and rendered within the existing native
procedural synthesizer, not a streamed audio asset. FAST covers distinct
cues, the complete sample-clocked loop, stereo mixing, impact ducking,
pose/camera invariants and FENIX output in both themes; native acceptance
adds soundtrack/silence/resume to the existing deterministic launch check.


## ORBIT & FOLEY

In OVERVIEW, drag within the scene to orbit the centre of the arena through
360 degrees and tilt the viewpoint. The camera fits the rim and dummy, and
keeps this view across retries and theme changes. The AIM flight starts at
the selected view; AIM and FORCE retain their original meaning. Silk edge
gestures, HOME and PULSE remain available. Reload restores the design view.

Original generated Foley is embedded as compact mono 22.05 kHz PCM8, trimmed
and normalized: air movement, padded thump, metallic step strike, dry snap,
short gasp and grunt. Eight cues use samples (including vocal variants),
three retain the original procedural transitions. Effects are mixed via the
existing native PCM callback with ducking and soft limiting. The approved
SHOWTIME music source and sequencer are byte-for-byte unchanged. No download
or new external dependency. FAST checks the distinct mixed outputs and all
216 overview camera compositions; native and browser tests exercise actual
drag events, unchanged aim/force, and the return to the selected overview.

## IMPACT & TUMBLE — two-stage AIM

The right-bottom loop is now OVERVIEW → AIM → ANGLE → DISMOUNT →
TRY AGAIN. In the first AIM view, tap one of nine projected markers on the
dummy (head, neck, torso, left/right arm, leg or foot). The selected point
lights up and is named in the footer. ANGLE flies closer to the selected
region and reveals the direction arrow and existing 10–100% force slider.
DISMOUNT applies the impulse at that actual point. Try again restores the
overview and default torso target, preserving orbit, force and best score.

The fixed 120 Hz ragdoll uses the body centre, approximate inertia and
off-centre impulse to create angular velocity. Compliant leg braces allow
the dummy to tuck during rapid rotation; revised restitution and tangential
damping preserve the momentum of a tumble through stair and floor impacts.
This is intentionally arcade physics, not anatomical simulation. The result
reports completed end-over-end revolutions of the simulated head-to-pelvis
axis; camera effects and idle pose do not count as flips. Neither target nor
flip count directly awards points. Unique body/step contacts still determine
the score; non-stair contacts remain capped at 120 points.

Existing ARENA V2 art, theme, music, Foley, PocketOS services and URLs are
unchanged. FAST verifies all nine targets, distinct launch outcomes, the
three-flip regression case, joint lengths, bounded scores and the existing
camera/render/audio invariants. The host/browser tests traverse both AIM
stages using real touch/pointer input.
