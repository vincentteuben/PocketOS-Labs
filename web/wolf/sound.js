// PocketOS Labs - plays the 44.1 kHz sound that the engine mixes itself.
// SPDX-License-Identifier: GPL-2.0-or-later
"use strict";

class WolfSound {
    constructor() {
        this.context = null;
        this.volume = 1;
        this.muted = false;
        this.next = 0;          // when the last queued part ends
        this.mixed = 0;         // frames taken from the engine
        this.peak = 0;          // loudest sample so far, for the tests
    }

    // Must be called from a tap or key press: browsers only allow sound then.
    async unlock() {
        const Context = window.AudioContext || window.webkitAudioContext;
        if (!Context) return;
        if (!this.context) {
            this.context = new Context();
            this.gain = this.context.createGain();
            this.gain.connect(this.context.destination);
            this.apply();
        }
        await Promise.race([this.context.resume(), new Promise(done => setTimeout(done, 1500))]);
    }

    apply() { if (this.gain) this.gain.gain.value = this.level(); }
    level() { return this.muted ? 0 : this.volume; }
    setMuted(muted) { this.muted = muted; this.apply(); }

    // The next two are called by PocketOS itself: PULSE volume and system tones.
    setSystemVolume(percent) { this.volume = Math.max(0, Math.min(100, percent)) / 100; this.apply(); }
    systemTone(hz, ms) {
        if (!this.context || this.context.state !== "running" || hz < 20) return;
        const tone = this.context.createOscillator(), soft = this.context.createGain();
        soft.gain.value = 0.05;
        tone.frequency.value = hz;
        tone.connect(soft).connect(this.gain);
        tone.start();
        tone.stop(this.context.currentTime + Math.min(ms, 2000) / 1000);
    }

    // Keeps a short lead. Called once per frame, only while the game is in front.
    pump(engine) {
        const LEAD = 0.1, RATE = 44100;
        const running = this.context && this.context.state === "running";
        const now = running ? this.context.currentTime : 0;
        if (this.next < now) this.next = now + 0.02;
        // Without a sound device the engine still has to finish its effects and songs.
        const frames = running ? Math.ceil((now + LEAD - this.next) * RATE) : 735;
        if (frames < 256) return;

        const count = engine._lab_mix(frames);
        if (!count) return;
        this.mixed += count;
        const start = engine._lab_sound() >>> 1;
        const samples = engine.HEAP16.subarray(start, start + count * 2);
        for (let i = 0; i < samples.length; i += 16) this.peak = Math.max(this.peak, Math.abs(samples[i]) / 32768);
        if (!running) return;

        const buffer = this.context.createBuffer(2, count, RATE);
        for (let side = 0; side < 2; ++side) {
            const channel = buffer.getChannelData(side);
            for (let i = 0; i < count; ++i) channel[i] = samples[2 * i + side] / 32768;
        }
        const source = this.context.createBufferSource();
        source.buffer = buffer;
        source.connect(this.gain);
        source.start(this.next);
        this.next += count / RATE;
    }
}
