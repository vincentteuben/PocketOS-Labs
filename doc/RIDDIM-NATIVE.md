# RIDDIM Studio — native PocketOS Labs

**Pinned Core:** `fac3bce1d87224370fe5f2c042545f73f8de8db7`. The built-in PocketOS V2, ABI, contracts, RC1, and other apps remain unchanged. Labs compiles a fork of the pinned V2 model/runtime (MIT) alongside the Live DSP and actual Core PocketGUI and Silk. There is one authoritative SongStore and one ContinuousPlayer for the entire studio; the diagnostic step masks are computed from the song, not a second sequencer. The previous JS prototype remains at /riddim-prototype/.

## Test on iPad

After Pages deploys, open [RIDDIM Studio](https://vincentteuben.github.io/PocketOS-Labs/riddim-native/?studio=2). Look for RIDDIM Studio, Factory Songs and Audio 3 in the browser footer. Tap **Enable audio**, then PLAY. The browser output status should say PCM signal during playback; if necessary use Enable/retry audio and Output: media. Landscape or full screen is recommended; the native framebuffer is 960 x 540. On iPad Safari Add to Home Screen is the standalone alternative.

- **Pattern:** the bonus Original Groove retains four synthesized tracks, 132 BPM: kick 1/5/9/13, clap 1/9, open hat 3/7/11/15, closed hat all 16. The kick, clap and hats are generated from scratch by the same general-purpose synth; none use sample files. Tap any step, track mini-pad or select its channel; edit a pattern, navigate pattern/track pages, create additional patterns, and record notes.
- **Synth:** two oscillators, mix, FM ratio/index, noise, pitch envelope, resonant LP/HP filter, ADSR, drive and level. MORE → ADVANCED adds detune, FM sustain, LFO, burst timing, pan, pitch mode, default note, gate and LP/HP blend. INIT creates a blank editable instrument. AUDITION adds a voice while playing. Changes apply at the next audio block; compatible live synth edits preserve voices and smooth continuous parameters. Hard waveform/source switches may click or retrigger the affected channel; transport is not reset.
- **Bank:** LIVE FM offers four drums and the same 128 original DOOM Labs FM patch values as editable synths. Cycle SOURCE for the original V2 GM-mapped 128-program bank and local eight-program bank. Selecting a bank instrument applies it immediately; the first synth edit converts a legacy bank/patch to an editable Live patch. Loading a legacy project plays its original V2 runtime until an instrument is edited. No soundfont or external MIDI is required.
- **MORE:** ADVANCED, BANK, SAMPLER, KEYS, MIXER, SONG, PROJECT, PATTERN. Add a synth, bank or sampler track. Up to 12 channels, eight voices per channel, 16 instruments, 8 patterns, 256 events/pattern, 32 order entries. Original V2 pattern lengths up to 256 steps can be paged.
- **Sampler:** built-in kick, imported WAV, mono microphone recording, waveform trim, gain, pitch, release, normalization to -1 dBFS, one-shot/loop, sample selection and audition. The browser device tools stage a PCM16 WAV file (mono/stereo, max 32768 samples); tap LOAD WAV in the native sampler to load it. One user sample asset per project, as in V2. For microphone capture, explicitly enable microphone in browser device tools, then native RECORD/STOP REC. PCM is recorded locally and included in a saved project; there is no microphone monitoring or upload. Browser permission/device support is required.
- **Keys:** select channel/step, enter pitched notes with the native piano, change velocity, length and octave, insert rest/note-off/clear; arm REC during playback to quantize completed notes into the same SongStore. The note knob is the default note for new pad triggers; explicitly entered notes retain their pitch.
- **Mixer:** live channel gain, pan, mute and solo, PCM level meters, master level and mute.
- **Song:** select/create patterns, add/remove/move order entries, adjust repeats, PLAY SONG plays from the first entry through the last repeat. Changing workspaces does not reset playback. Compatible pad and track edits become audible at the next PCM block; changes to tempo or incompatible arrangement topology publish at the next safe pattern boundary.
- **Project:** MORE → PROJECT shows five factory songs and the original groove. Select any to load a fresh editable copy (unsaved session edits are replaced); PLAY SONG in the arrangement starts the whole song. Six independent local slots, initially selected to match the factory song, use native SAVE SLOT / OPEN SLOT and the V2 codec. You can manually select another slot before saving/opening. Browser device tools import/export the selected slot as an individual named .project file. The first slot preserves the previous local save key. Old V2 files decode with their legacy instruments/samples/arrangements intact; extended synth patches and larger capacity use wire v2 and require Labs. Legacy-only compatible files encode in the original wire format. Browser device tools provide local import/export and storage persisted in localStorage when supported (otherwise session memory). Imported project data is staged; explicit native OPEN validates it before replacing the current session. A project may include the existing bounded PCM asset.
- **Themes:** native PocketGUI theme service toggles light/dark without resetting transport or the project. HOME returns to the real launcher; the in-memory session is retained, audio detached. Compact profile is a design study, not a hardware-supported target claim.

## Factory songbook

The Labs RIDDIM application boots with **Palm Shade** loaded, stopped, in the Song workspace. The real PocketOS launcher and frozen RC1 are unchanged. All five arrangements are original, synthesized using the native editable patches — no songs, samples or recordings fetched from outside. Acoustic instruments are synthesized approximations. Each has nine instruments, five four-bar sections and 40 bars in the arrangement.

| Song | Style | BPM | Approx. duration |
|---|---|---:|---:|
| Palm Shade | Acoustic reggae | 84 | 1:54 |
| Mirrorball Circuit | Funky disco house | 124 | 1:17 |
| Skyline in Amber | Euphoric hardstyle | 150 | 1:04 |
| Iron Pulse | RAW hardstyle | 155 | 1:02 |
| Voltage Rush | RAW Frenchcore | 200 | 0:48 |
| RIDDIM | Original four-drum groove | 132 | Pattern loop |

Factory copies are never overwritten by Save. The six local slots store user edits independently in browser localStorage where supported. Export from Device files & microphone for portable backups (including project-owned PCM); import into the selected slot, then OPEN SLOT. Switching factory projects stops the previous transport and discards unsaved edits; save first. No remote storage is used.

## Architecture

```
PocketGUI / Silk input  ---> V2 SongStore
                             | publishLive / instrument & mixer commands
                             v
                       ContinuousPlayer (one sample-clock transport)
                             | Live DSP / legacy V2 synth / sample runtime
                             v
virtual RAITH (WASM)  <---- signed PCM16 44100 Hz stereo (<= 256 frames)
  RGB565 canvas / touch     |
  Browser Audio 3     <-----+ AudioBufferSource / AudioWorklet fallback
  Browser file/mic  -------> bounded storage / PCM input contracts
```

The audio source and native UI share the same serialized WASM instance. No song/patch edits or synth generation in JS. The Audio 3 buffer driver schedules 1024-frame native stereo buffers at 44.1 kHz with bounded 65 ms lookahead (up to one additional 23 ms chunk); the browser converts them to the device rate. A silent one-frame buffer starts within the touch-release gesture, consuming no native samples. AudioWorklet remains the output fallback. Output routing can switch to a playing media element without adding a second PCM consumer. Resume can retry synchronously on trusted gestures. The optional capture adapter is separate from the output driver; capture is silent and explicitly permission-gated. All timing is measured in rendered PCM frames.

## FAST and design

`sh build.sh riddim-fast` builds against the immutable Core pin, tests original Live DSP, seven original V2 regression suites (contracts, bank, sample/preview, project, song store, synth, continuous player), unified model/engine and actual native PocketGUI touch/PCM. Tests include five factory project roundtrips and PCM of every section, independent saveslots, original V2 wire fixture, corrupted project rejection, exact original groove mask, 128 FM patches, live edit continuity, sample import/trim/record, arrangement, mixer and project reopen. `sh build.sh fast` includes the model suites; `sh build.sh riddim-web` builds Emscripten. Browser acceptance runs real WebKit tablet/desktop PCM signal tests and local project/mic adapter checks. Physical iPad audio and capture acceptance are separate from CI.

[Editable design.svg](../src/apps/riddim_live/design.svg) — 11 workspaces, light and dark side by side (22 screens). Original approved pattern and synth plus menu, advanced, bank, sampler, keys, mixer, arrangement, project and compact study.
