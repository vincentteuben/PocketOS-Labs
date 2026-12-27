# RIDDIM Live Synth — native PocketOS Labs

**Pinned Core:** `fac3bce1d87224370fe5f2c042545f73f8de8db7`, same as the existing Labs applications. The upstream Core, its built-in RIDDIM V2, ABI, contracts, RC1 branch, and existing RIDDIM browser prototype engine remain separate. This is a separate native Labs RIDDIM app, shown on the actual Core RGB565 framebuffer with genuine PocketGUI controls. It starts automatically after the real Silk boot and HOME returns to the real launcher.

## Test on iPad

After Pages deploys, open [RIDDIM](https://vincentteuben.github.io/PocketOS-Labs/riddim/) (the previous native URL is still supported; the older browser prototype is at /riddim-prototype/). Landscape is recommended; the virtual device is 960 × 540 and scales to the browser. Tap PLAY or AUDITION to enable audio on touch release. If audio is suspended or interrupted, tap Enable / retry audio; if the native PCM signal is present but still silent, try Output: media (then PLAY). The status reports the device context, driver, native signal and sample rate. Fullscreen uses the browser API when available; iPad Safari Add to Home Screen is the standalone alternative.

- Four initial tracks (kick, clap, open and closed hi-hat) with 16 editable steps at 132 BPM, all synthesized at the audio contract sample rate, no sample files.
- Opens on Vincent’s approved pattern: kick 1/5/9/13, clap 1/9, open hat 3/7/11/15, closed hat all 16. The first track retains the original synthesized kick (the screenshot called it SYNTH).
- Select a channel in the top strip. Tap its mini step pads to toggle. The large sequencer is the default view. SYNTH and PATTERN switch workspaces without stopping playback; BANK selects a patch and MORE exposes modulation and mixer controls. PREV/NEXT switches pages of four tracks and selects the first visible instrument. The transport and track state are shared throughout.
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
  Browser audio device <---------+  direct callback / AudioWorklet PCM conversion
```

The audio source and native UI share the same serialized WASM instance. No live parameter writes through JavaScript, no audio generation in JS; the AudioBufferSource driver on touch and desktop devices schedules 1024-frame native stereo buffers at 44.1 kHz with a bounded 65 ms lookahead (up to one additional 23 ms chunk); the browser converts them to the device rate. A silent one-frame buffer starts within the touch-release gesture, consuming no native samples. AudioWorklet remains a fallback with a 4096-frame FIFO and 1024-frame requests. The buffer route uses neither ScriptProcessor nor AudioWorklet. Both use the same serialized native engine; output routing can switch to a playing media element without creating a second PCM consumer. Resume begins synchronously on pointer release, touchend or a button click. A pending resume promise never prevents another trusted gesture retry. Where available, the browser audio session is configured for playback, as in DOOM. All clocks are measured in rendered PCM frames, not animation frames. Returning HOME stops and detaches the existing PCM source; the in-memory project is retained. Browser background suspension pauses the sample clock.

## FAST

`sh build.sh riddim-fast` builds the real unchanged pinned Core with the Labs app and host, tests native DSP and real touch input, generates two actual RGB565 framebuffer captures in `build/riddim/theme-*.ppm`. `sh build.sh fast` also runs the pure native DSP regression. `sh build.sh riddim-web` builds Emscripten; the WebKit test exercises the compiled canvas, native PCM from a tablet touch-release and desktop AudioBufferSource route, retry, touch edits during playback, theme swap and adding a track in tablet dimensions. Physical-device performance and iPad acceptance remain separate.

Design source: [design.svg](../src/apps/riddim_live/design.svg).
