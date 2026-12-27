# RIDDIM Live Synth — native PocketOS Labs

**Pinned Core:** `fac3bce1d87224370fe5f2c042545f73f8de8db7`, same as the existing Labs applications. The upstream Core, its built-in RIDDIM V2, ABI, contracts, RC1 branch, and existing RIDDIM browser prototype remain untouched. This is a separate native Labs RIDDIM app, shown on the actual Core RGB565 framebuffer with genuine PocketGUI controls. It starts automatically after the real Silk boot and HOME returns to the real launcher.

## Test on iPad

After Pages deploys, open [RIDDIM Native](https://vincentteuben.github.io/PocketOS-Labs/riddim-native/). Landscape is recommended; the virtual device is 960 × 540 and scales to the browser. Tap PLAY or AUDITION to enable audio. Fullscreen uses the browser API when available; iPad Safari Add to Home Screen is the standalone alternative.

- Four initial tracks (kick, clap, open and closed hi-hat) with 16 editable steps, all synthesized at the audio contract sample rate, no sample files.
- Select a channel in the top strip. Tap its mini step pads to toggle; PATTERN gives larger native pads, and PREV/NEXT switches pages of four tracks.
- Drag a native PocketGUI rotary knob horizontally to modify its numeric domain live (tap for one increment). Two oscillator shapes, mix, FM ratio/index, noise, pitch envelope, resonant low/high-pass, ADSR, drive and level are visible on the main screen. MORE exposes other parameters, including detune, FM sustain, LFO, burst timing, pan, pitch mode, note, gate, LP/HP blend, mute and adding up to 12 instruments. Tap the master bar to set master volume.
- The preset picker opens the four drums and the same 128 DOOM Labs original FM patch values; changes operate on the active track, preserving transport phase. INIT creates an editable blank synth. AUDITION adds a voice even during playback. Parameter smoothing is block-based; waveform changes and hard preset changes are not guaranteed click-free.
- The native theme-service switches light/dark without resetting transport or instrument state. No browser theme imitation. Projects live in RAM; project file save/load and the original native V2 sampler are not included in this experimental app.

## Audio / device architecture

```
PocketGUI / Silk input  --->  C++ synth + sample-clock sequencer
                           |  bounded 12 tracks x 8 voices
                           +-- stream_pcm(callback)
                                  |
virtual RAITH (WASM)  <-----------+  signed PCM16 at 44100 Hz stereo
  RGB565 canvas / touch              <= 256 frames per callback
                                  |
  Safari AudioWorklet <-----------+  bounded PCM FIFO, output-rate conversion
```

The audio source and native UI share the same serialized WASM instance. No live parameter writes through JavaScript, no audio generation in JS; the AudioWorklet transports native PCM and resamples for the browser device. Queue capacity is 4096 stereo frames, normal requests 1024 frames, pull threshold 1024 frames. All clocks are measured in rendered PCM frames, not animation frames. Returning HOME stops and detaches the existing PCM source; the in-memory project is retained. Browser background suspension pauses the sample clock.

## FAST

`sh build.sh riddim-fast` builds the real unchanged pinned Core with the Labs app and host, tests native DSP and real touch input, generates two actual RGB565 framebuffer captures in `build/riddim/theme-*.ppm`. `sh build.sh fast` also runs the pure native DSP regression. `sh build.sh riddim-web` builds Emscripten; the WebKit test exercises the compiled canvas, native PCM from the worklet, touch edits during playback, theme swap and adding a track in tablet dimensions. Physical-device performance and iPad acceptance remain separate.

Design source: [design.svg](../src/apps/riddim_live/design.svg).
