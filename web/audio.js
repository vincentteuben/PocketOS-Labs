// PocketOS Labs - local WAD playback. No musical material is bundled.
// SPDX-License-Identifier: GPL-2.0-or-later
(function (root) {
    "use strict";
    const clamp = (v, min, max) => Math.min(max, Math.max(min, v));

    function decodeEffect(bytes) {
        if (bytes.length < 8) return null;
        const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        const rate = view.getUint16(2, true), count = view.getUint32(4, true);
        if (view.getUint16(0, true) !== 3 || rate < 4000 || rate > 48000 || count > bytes.length - 8 || count <= 32) return null;

        const pcm = new Float32Array(count - 32);
        for (let i = 0; i < pcm.length; i++) pcm[i] = (bytes[24 + i] - 128) / 128;
        return { rate, pcm };
    }

    // Decode the original score data supplied by the operator. MUS uses
    // 140 ticks/sec. No notes, samples, or game-specific tracks are built in.
    function decodeMus(bytes) {
        if (bytes.length < 16 || bytes[0] !== 77 || bytes[1] !== 85 ||
            bytes[2] !== 83 || bytes[3] !== 26) return null;

        const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        let pos = view.getUint16(6, true);
        const end = pos + view.getUint16(4, true);
        if (pos < 16 || end > bytes.length || end <= pos) return null;

        const channels = Array.from({length: 16}, () => ({
            velocity: 80, program: 0, volume: 100, pan: 64, active: new Map()
        }));
        const notes = [];
        let time = 0, stopped = false;
        const take = () => {
            if (pos >= end) throw new Error("Truncated MUS event");
            return bytes[pos++];
        };
        function release(ch, note) {
            const voice = channels[ch].active.get(note);
            if (!voice) return;
            channels[ch].active.delete(note);
            voice.duration = Math.max(0.025, time - voice.start);
            notes.push(voice);
        }
        try {
            while (pos < end && !stopped && time <= 1200 && notes.length < 100000) {
                const event = take(), ch = event & 15, type = (event >> 4) & 7;
                const c = channels[ch];
                if (type === 0) release(ch, take() & 127);
                else if (type === 1) {
                    const value = take(), note = value & 127;
                    if (value & 128) c.velocity = take() & 127;
                    release(ch, note);
                    c.active.set(note, {
                        start: time, note, velocity: c.velocity, program: c.program,
                        volume: c.volume, pan: c.pan, percussion: ch === 15
                    });
                } else if (type === 2) take(); // Pitch bends are a documented limitation.
                else if (type === 3) {
                    const control = take();
                    if (control === 10 || control === 11 || control === 14)
                        for (const note of c.active.keys()) release(ch, note);
                } else if (type === 4) {
                    const control = take(), value = take() & 127;
                    if (control === 0) c.program = value;
                    if (control === 3) c.volume = value;
                    if (control === 4) c.pan = value;
                } else if (type === 6) { stopped = true; break; }
                else throw new Error("Unsupported MUS event");

                if (event & 128) {
                    let delay = 0, b, groups = 0;
                    do {
                        if (++groups > 5) throw new Error("Invalid MUS delay");
                        b = take();
                        delay = delay * 128 + (b & 127);
                    } while (b & 128);
                    time += delay / 140;
                }
            }
        } catch { return null; }

        if (!stopped || time > 1200 || notes.length >= 100000) return null;
        for (let ch = 0; ch < 16; ch++)
            for (const note of channels[ch].active.keys()) release(ch, note);
        notes.sort((a, b) => a.start - b.start);
        return { notes, duration: Math.max(0.1, time) };
    }

    class LabAudio {
        constructor() {
            this.ctx = null;
            this.effects = new Map();
            this.buffers = new Map();
            this.song = null;
            this.playing = false;
            this.voices = new Set();
            this.musicLevel = 0.6;
            this.effectsLevel = 1;
            this.muted = false;
            this.systemVolume = 1;
            this.shellPausedSong = false;
            this.route = "direct";
            this.effectsStarted = 0;
            this.songsRegistered = 0;
            this.notesStarted = 0;
            this.testPeak = 0;
            this.signalPeak = 0;
            this.lastError = "";
        }

        initialize() {
            if (this.ctx) return;
            const AudioContext = root.AudioContext || root.webkitAudioContext;
            if (!AudioContext) throw new Error("WebAudio ontbreekt");

            this.ctx = new AudioContext();
            this.master = this.ctx.createGain();
            this.master.gain.value = this.muted ? 0 : 0.95 * this.systemVolume;
            this.sfx = this.ctx.createGain();
            this.sfx.gain.value = this.effectsLevel;
            this.sfx.connect(this.master);
            this.music = this.ctx.createGain();
            this.music.gain.value = this.musicLevel;
            this.music.connect(this.master);

            // Limit summed voices and expose measured digital output, not a
            // claim that the device's speaker is physically audible.
            this.output = this.ctx.createAnalyser();
            this.output.fftSize = 512;
            this.meter = new Float32Array(this.output.fftSize);
            this.byteMeter = new Uint8Array(this.output.fftSize);
            if (this.ctx.createDynamicsCompressor) {
                this.limiter = this.ctx.createDynamicsCompressor();
                this.limiter.threshold.value = -12;
                this.limiter.ratio.value = 4;
                this.master.connect(this.limiter);
                this.limiter.connect(this.output);
            } else this.master.connect(this.output);
            this.output.connect(this.ctx.destination);

            this.noise = this.ctx.createBuffer(1, Math.floor(this.ctx.sampleRate / 4), this.ctx.sampleRate);
            const pcm = this.noise.getChannelData(0);
            for (let i = 0; i < pcm.length; i++) pcm[i] = Math.random() * 2 - 1;
        }

        choosePlaybackSession() {
            // Safari's supported media-session route may bypass silent-mode
            // ambient audio behavior. Feature detection keeps other browsers safe.
            try {
                if (root.navigator && root.navigator.audioSession)
                    root.navigator.audioSession.type = "playback";
            } catch {}
        }

        setRoute(route) {
            if (route === "direct") {
                if (this.route !== "direct") {
                    this.output.disconnect();
                    this.output.connect(this.ctx.destination);
                    if (this.media) this.media.pause();
                }
                this.route = "direct";
                return Promise.resolve();
            }

            // Alternate route: the same mixed PCM through a playing media
            // element. Activation must begin during the user's tap.
            if (!this.ctx.createMediaStreamDestination || !root.document)
                return Promise.reject(new Error("Media-route niet beschikbaar"));
            if (!this.mediaDestination) {
                this.mediaDestination = this.ctx.createMediaStreamDestination();
                this.media = root.document.getElementById("mediaOutput") || root.document.createElement("audio");
                this.media.playsInline = true;
                this.media.srcObject = this.mediaDestination.stream;
                this.media.muted = false;
                this.media.volume = 1;
            }
            if (this.route !== "media") {
                this.output.disconnect();
                this.output.connect(this.mediaDestination);
                this.route = "media";
            }
            let play;
            try { play = this.media.play(); }
            catch (error) {
                this.setRoute("direct");
                return Promise.reject(error);
            }
            return Promise.resolve(play).catch(error => {
                this.setRoute("direct");
                throw error;
            });
        }

        testTone() {
            const ctx = this.ctx, oscillator = ctx.createOscillator(), gain = ctx.createGain();
            const now = ctx.currentTime + 0.05;
            oscillator.type = "sine";
            oscillator.frequency.value = 660;
            gain.gain.setValueAtTime(0, now);
            gain.gain.linearRampToValueAtTime(0.16, now + 0.025);
            gain.gain.setValueAtTime(0.16, now + 0.26);
            gain.gain.linearRampToValueAtTime(0, now + 0.32);
            oscillator.connect(gain); gain.connect(this.master);
            oscillator.onended = () => { oscillator.disconnect(); gain.disconnect(); };
            oscillator.start(now); oscillator.stop(now + 0.34);
            this.testPeak = 0;
        }

        async unlock({test = false, route = this.route} = {}) {
            this.choosePlaybackSession();
            this.initialize();
            this.lastError = "";
            this.setMuted(false);

            // Resume, media.play() and scheduling all begin synchronously in
            // the trusted click, before a file read, fetch or WASM startup.
            const resume = this.ctx.resume();
            const routing = this.setRoute(route).catch(error => {
                this.lastError = "Media-route geweigerd; directe audio actief";
                return error;
            });
            if (test) this.testTone();
            let timeout;
            try {
                await Promise.race([
                    Promise.all([resume, routing]),
                    new Promise((_, reject) => {
                        timeout = setTimeout(() => reject(new Error("Audio wacht op een nieuwe tik")), 1800);
                    })
                ]);
            } finally { clearTimeout(timeout); }
            if (this.ctx.state !== "running") throw new Error("Tik opnieuw op Test geluid om audio te activeren");
        }

        setMuted(muted) {
            this.muted = muted;
            if (this.master) this.master.gain.value = muted ? 0 : 0.95 * this.systemVolume;
        }

        setSystemVolume(percent) {
            this.systemVolume = clamp(percent / 100, 0, 1);
            this.setMuted(this.muted);
        }

        systemTone(hz, ms) {
            if (!this.ctx || this.ctx.state !== "running" || hz <= 0 || ms <= 0) return;
            const oscillator = this.ctx.createOscillator(), gain = this.ctx.createGain();
            const now = this.ctx.currentTime;
            const end = now + Math.min(ms, 1500) / 1000;
            oscillator.frequency.value = hz;
            gain.gain.setValueAtTime(0.08, now);
            gain.gain.linearRampToValueAtTime(0, end);
            oscillator.connect(gain); gain.connect(this.master);
            oscillator.onended = () => { oscillator.disconnect(); gain.disconnect(); };
            oscillator.start(now); oscillator.stop(end);
        }

        setGameForeground(active) {
            if (!active) {
                if (this.playing) {
                    this.pauseSong();
                    this.shellPausedSong = true;
                }
                for (const channel of [...this.effects.keys()]) this.stopEffect(channel);
            } else if (this.shellPausedSong) {
                this.shellPausedSong = false;
                this.resumeSong();
            }
        }

        measure() {
            if (!this.output) return 0;
            let peak = 0;
            if (this.output.getFloatTimeDomainData) {
                this.output.getFloatTimeDomainData(this.meter);
                for (const value of this.meter) peak = Math.max(peak, Math.abs(value));
            } else {
                this.output.getByteTimeDomainData(this.byteMeter);
                for (const value of this.byteMeter) peak = Math.max(peak, Math.abs((value - 128) / 128));
            }
            this.signalPeak = Math.max(peak, this.signalPeak * 0.965);
            this.testPeak = Math.max(peak, this.testPeak);
            return peak;
        }

        diagnostic() {
            return {
                state: this.ctx ? this.ctx.state : "not started",
                route: this.route, muted: this.muted,
                peak: this.signalPeak, testPeak: this.testPeak,
                effects: this.effectsStarted, songs: this.songsRegistered,
                notes: this.notesStarted, error: this.lastError
            };
        }

        effect(channel, lump, bytes, volume, sep) {
            if (!this.ctx || channel < 0 || channel >= 32) return false;
            let buffer = this.buffers.get(lump);
            if (!buffer) {
                const sample = decodeEffect(bytes);
                if (!sample) return false;
                buffer = this.ctx.createBuffer(1, sample.pcm.length, sample.rate);
                buffer.getChannelData(0).set(sample.pcm);
                if (this.buffers.size >= 128) this.buffers.delete(this.buffers.keys().next().value);
                this.buffers.set(lump, buffer);
            }
            this.stopEffect(channel);
            const source = this.ctx.createBufferSource(), gain = this.ctx.createGain();
            source.buffer = buffer;
            const pan = this.ctx.createStereoPanner ? this.ctx.createStereoPanner() : null;
            source.connect(gain);
            if (pan) { gain.connect(pan); pan.connect(this.sfx); }
            else gain.connect(this.sfx);

            const value = {source, gain, pan};
            this.effects.set(channel, value);
            source.onended = () => { if (this.effects.get(channel) === value) this.effects.delete(channel); };
            this.effectParams(channel, volume, sep);
            source.start();
            this.effectsStarted++;
            return true;
        }

        effectParams(channel, volume, sep) {
            const e = this.effects.get(channel);
            if (!e) return;
            e.gain.gain.value = clamp(volume / 127, 0, 1);
            if (e.pan) e.pan.pan.value = clamp((sep - 128) / 127, -1, 1);
        }

        effectPlaying(channel) { return this.effects.has(channel); }
        stopEffect(channel) {
            const e = this.effects.get(channel);
            if (!e) return;
            this.effects.delete(channel);
            try { e.source.stop(); } catch {}
        }

        registerSong(bytes) {
            this.stopSong();
            this.song = decodeMus(bytes);
            if (this.song) this.songsRegistered++;
        }
        musicVolume(volume) {
            this.musicLevel = clamp(volume / 127, 0, 1) * 0.9;
            if (this.music) this.music.gain.value = this.musicLevel;
        }

        note(voice, when, length) {
            if (this.voices.size >= 48) return;
            const ctx = this.ctx, gain = ctx.createGain();
            let source;
            if (voice.percussion) {
                source = ctx.createBufferSource();
                source.buffer = this.noise;
                source.playbackRate.value = voice.note > 60 ? 2 : 1;
                length = Math.min(length, 0.13);
            } else {
                source = ctx.createOscillator();
                source.type = ["triangle", "sine", "sawtooth", "square"][Math.floor(voice.program / 8) % 4];
                source.frequency.value = 440 * Math.pow(2, (voice.note - 69) / 12);
            }
            const amplitude = 0.075 * voice.velocity / 127 * voice.volume / 127;
            gain.gain.setValueAtTime(0, when);
            gain.gain.linearRampToValueAtTime(amplitude, when + Math.min(0.009, length / 3));
            gain.gain.setValueAtTime(amplitude * 0.72, when + Math.max(0.012, length - 0.015));
            gain.gain.linearRampToValueAtTime(0, when + length + 0.025);

            source.connect(gain);
            const pan = ctx.createStereoPanner ? ctx.createStereoPanner() : null;
            if (pan) { pan.pan.value = (voice.pan - 64) / 64; gain.connect(pan); pan.connect(this.music); }
            else gain.connect(this.music);
            this.voices.add(source);
            source.onended = () => this.voices.delete(source);
            source.start(when);
            source.stop(when + length + 0.03);
            this.notesStarted++;
        }

        schedule() {
            if (!this.playing || !this.song || !this.ctx) return;
            const now = this.ctx.currentTime;
            const elapsed = now - this.epoch;
            if (elapsed >= this.song.duration && this.index >= this.song.notes.length) {
                if (!this.looping) { this.stopSong(); return; }
                this.epoch += this.song.duration;
                if (now - this.epoch > this.song.duration) this.epoch = now;
                this.index = 0;
            }
            const horizon = now + 0.16;
            while (this.index < this.song.notes.length) {
                const voice = this.song.notes[this.index];
                const at = this.epoch + voice.start;
                if (at > horizon) break;
                this.index++;
                const remaining = at + voice.duration - Math.max(now, at);
                if (remaining > 0) this.note(voice, Math.max(now + 0.005, at), remaining);
            }
        }

        playSong(looping, offset = 0) {
            this.stopSong();
            if (!this.ctx || !this.song || !this.song.notes.length) return;
            this.looping = looping;
            this.playing = true;
            this.index = 0;
            this.epoch = this.ctx.currentTime + 0.035 - offset;
            this.timer = root.setInterval(() => this.schedule(), 40);
            this.schedule();
        }

        stopSong() {
            if (this.timer) root.clearInterval(this.timer);
            this.timer = 0;
            this.playing = false;
            this.paused = false;
            for (const voice of this.voices) { try { voice.stop(); } catch {} }
            this.voices.clear();
        }

        pauseSong() {
            if (!this.playing) return;
            const offset = Math.max(0, this.ctx.currentTime - this.epoch), looping = this.looping;
            this.stopSong();
            this.paused = true;
            this.pauseOffset = offset;
            this.looping = looping;
        }

        resumeSong() {
            if (this.paused) this.playSong(this.looping, this.pauseOffset);
        }
        musicPlaying() { return this.playing || !!this.paused; }
    }

    if (typeof module !== "undefined" && module.exports) module.exports = {decodeEffect, decodeMus, LabAudio};
    else root.LabAudio = LabAudio;
})(globalThis);
