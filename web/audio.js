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

    // Original two-operator FM patches in General MIDI program order.
    // Ratio, modulation index, attack/decay (s), sustain, release (s),
    // relative level, and the fraction of modulation retained at sustain.
    // No proprietary OPL ROM, instrument definitions or score data.
    const FM_PATCHES = [
        // Pianos: bright attack, rapidly softening harmonics.
        [1,3.8,.003,.48,.22,.19,.91,.17], [1,5.6,.002,.32,.24,.14,.83,.26],
        [2,3.3,.005,.54,.32,.24,.84,.38], [1,2.1,.008,.37,.31,.23,.90,.28],
        [1,1.8,.006,.65,.37,.22,.91,.22], [3,2.7,.005,.58,.31,.24,.76,.34],
        [3,4.2,.002,.16,.12,.08,.71,.44], [2,5.4,.001,.12,.21,.08,.76,.57],
        // Chromatic percussion: inharmonic bell and mallet spectra.
        [3.5,2.2,.001,.36,.04,.16,.72,.10], [4.1,3.0,.001,.22,.03,.20,.70,.11],
        [2.76,3.2,.004,1.0,.12,.5,.75,.19], [1.01,2.5,.008,.65,.17,.35,.77,.31],
        [1,1.6,.002,.24,.08,.09,.9,.13], [2,1.8,.001,.16,.04,.06,.87,.16],
        [3.46,4.5,.002,.95,.09,.40,.65,.28], [2,3.1,.003,.32,.18,.19,.8,.42],
        // Organs: strong sustained body and gated release.
        [2,1.7,.007,.13,.86,.06,.88,.90], [1,4.2,.002,.13,.76,.08,.76,.82],
        [3,1.5,.007,.20,.91,.08,.83,.98], [1,1.4,.02,.22,.88,.12,.82,.87],
        [2,2.6,.009,.12,.86,.07,.87,.90], [1,2.4,.012,.22,.88,.13,.83,.86],
        [1,3.4,.025,.18,.76,.16,.78,.85], [2,3.0,.006,.18,.73,.11,.80,.85],
        // Guitars: defined picking transient, warm or aggressive decay.
        [2,2.5,.002,.28,.13,.10,.95,.23], [2,4.3,.002,.23,.18,.11,.87,.38],
        [1,2.0,.004,.40,.35,.15,.87,.43], [2,3.4,.002,.32,.29,.12,.84,.48],
        [2,4.8,.001,.10,.14,.05,.80,.36], [1,5.2,.003,.17,.68,.09,.78,.74],
        [1,7.0,.003,.16,.77,.11,.75,.85], [3,3.7,.001,.52,.11,.16,.72,.18],
        // Bass: weight, restrained upper registers, distinct plucked attack.
        [1,2.9,.003,.20,.40,.10,1.08,.38], [1,2.3,.004,.22,.74,.12,1.04,.46],
        [2,3.1,.005,.32,.57,.13,1.01,.50], [1,1.7,.015,.29,.67,.15,1.02,.52],
        [2,5.5,.001,.12,.35,.09,.92,.35], [3,4.1,.002,.16,.27,.11,.91,.42],
        [1,3.7,.002,.20,.74,.09,1.02,.67], [2,2.6,.006,.25,.82,.12,.97,.72],
        // Strings: bows, plucks, harp and timpani.
        [2,2.7,.035,.23,.75,.17,.74,.62], [1,2.2,.046,.30,.78,.24,.77,.65],
        [1,1.8,.052,.35,.82,.23,.83,.58], [1,1.4,.045,.30,.82,.20,.95,.52],
        [2,3.0,.06,.28,.76,.21,.76,.68], [2,2.8,.002,.25,.07,.09,.86,.18],
        [1,1.9,.002,.64,.14,.32,.88,.22], [1.49,2.6,.001,.30,.12,.15,1.0,.15],
        // Ensembles: slower onset for sustained textures, punchy hit.
        [2,2.1,.06,.42,.80,.28,.77,.72], [1,1.9,.10,.40,.88,.45,.73,.62],
        [1,3.2,.026,.26,.81,.17,.79,.78], [2,3.9,.04,.30,.72,.25,.74,.72],
        [2,1.2,.07,.26,.81,.25,.83,.61], [3,1.4,.035,.30,.78,.25,.79,.72],
        [1,2.9,.018,.25,.74,.20,.78,.62], [1,5.5,.001,.28,.10,.12,.94,.36],
        // Brass: modulation blooms during the attack.
        [1,4.5,.018,.19,.78,.09,.84,.73], [1,3.3,.026,.25,.80,.12,.91,.76],
        [1,2.7,.029,.25,.83,.14,.97,.72], [2,3.0,.009,.16,.71,.09,.84,.62],
        [1,2.0,.038,.29,.83,.17,.89,.73], [1,4.4,.017,.24,.79,.12,.85,.82],
        [1,5.2,.01,.23,.72,.16,.81,.85], [2,3.6,.014,.26,.74,.15,.85,.79],
        // Reeds: rich, predominantly odd harmonic spectra.
        [2,2.5,.013,.21,.86,.11,.86,.76], [2,3.3,.017,.23,.83,.13,.84,.77],
        [1,2.8,.02,.27,.80,.12,.88,.70], [1,2.5,.028,.29,.83,.17,.92,.76],
        [2,4.0,.015,.24,.76,.13,.78,.74], [2,3.5,.022,.28,.80,.18,.8,.77],
        [1,2.9,.025,.29,.78,.16,.89,.78], [2,1.95,.016,.20,.85,.12,.89,.80],
        // Pipes: restrained modulation and soft breath-like onset.
        [2,.65,.026,.24,.85,.11,.69,.65], [2,1.1,.022,.25,.85,.12,.80,.61],
        [2,1.45,.013,.18,.81,.09,.82,.62], [1,.75,.010,.20,.79,.13,.81,.52],
        [2,2.3,.04,.27,.76,.17,.74,.54], [3,1.25,.027,.2,.76,.14,.77,.53],
        [2,.35,.028,.22,.83,.14,.72,.60], [1,.4,.022,.16,.82,.12,.77,.65],
        // Synth leads: FM chip bite without band-unlimited square/saw waves.
        [2,2.9,.004,.15,.90,.06,.80,.94], [1,5.4,.004,.20,.87,.07,.78,.94],
        [1,2.1,.008,.18,.84,.13,.88,.81], [3,3.2,.003,.14,.72,.08,.76,.71],
        [2,1.5,.03,.25,.80,.18,.79,.78], [1,7.2,.004,.20,.87,.1,.76,.91],
        [2,4.1,.017,.31,.80,.19,.77,.82], [1,3.6,.007,.23,.79,.1,.88,.84],
        // Pads: slow attack/release and different spectral motion.
        [3,1.5,.16,.40,.82,.42,.67,.73], [1,2.5,.18,.54,.88,.42,.72,.56],
        [2,.9,.12,.38,.84,.38,.78,.64], [3.5,2.4,.10,.62,.75,.46,.66,.72],
        [2,1.8,.20,.46,.82,.44,.72,.62], [1,1.6,.14,.51,.79,.35,.77,.71],
        [2.01,2.0,.21,.54,.83,.46,.71,.78], [3,2.7,.13,.42,.75,.38,.65,.70],
        // Effects: sweeping and bell-like synthetic timbres.
        [3.01,2.8,.08,.44,.61,.35,.68,.47], [4.2,3.5,.035,.63,.58,.41,.66,.65],
        [2.7,3.0,.05,.56,.67,.36,.73,.62], [5.1,2.6,.008,.52,.48,.38,.63,.35],
        [3,4.6,.06,.34,.65,.22,.68,.74], [1.41,1.8,.16,.46,.72,.38,.73,.56],
        [2,5.5,.15,.51,.79,.32,.65,.83], [4,4.4,.04,.41,.61,.28,.66,.64],
        // Ethnic: plucked, struck and reedy voices.
        [2,4.0,.002,.54,.18,.21,.82,.40], [3,3.5,.001,.30,.14,.10,.83,.38],
        [2,3.2,.003,.34,.16,.16,.85,.28], [3,4.8,.002,.22,.13,.10,.78,.40],
        [2.4,2.5,.003,.63,.15,.29,.76,.18], [2,4.2,.035,.32,.82,.17,.80,.83],
        [1,3.1,.018,.31,.84,.19,.81,.78], [2,4.8,.016,.24,.81,.15,.77,.75],
        // Percussive melodic patches.
        [2.76,4.4,.001,.36,.04,.22,.69,.12], [1.49,3.8,.001,.16,.04,.12,.91,.14],
        [3.02,4.7,.001,.37,.03,.19,.76,.10], [1.33,2.5,.001,.21,.08,.13,.94,.15],
        [1.42,3.0,.001,.19,.05,.1,.95,.12], [1,6.0,.001,.12,.05,.07,.86,.12],
        [4,3.5,.002,.14,.10,.08,.69,.23], [3.1,5.0,.08,.35,.22,.27,.67,.37],
        // Miscellaneous effects, still fully synthetic.
        [2.4,6.0,.008,.14,.16,.07,.66,.44], [5.1,1.7,.045,.21,.42,.2,.68,.65],
        [3.8,4.0,.17,.35,.48,.35,.65,.58], [6.9,2.7,.025,.15,.25,.12,.65,.36],
        [2,5.5,.002,.12,.25,.10,.75,.72], [3.1,3.2,.045,.40,.70,.23,.70,.72],
        [4.6,4.8,.015,.21,.30,.14,.71,.48], [1.5,7.2,.001,.10,.02,.09,.84,.12]
    ];

    function fmPatch(program) {
        return FM_PATCHES[clamp(program | 0, 0, 127)];
    }

    // General MIDI percussion voices; pitch, duration and noise proportion.
    // The short buffers are generated on demand, never loaded as samples.
    const DRUMS = [
        ["kick",53,.24,.10], ["kick",65,.19,.07], ["click",780,.065,.30],
        ["snare",185,.19,.78], ["clap",700,.17,.95], ["snare",225,.16,.85],
        ["tom",105,.29,.14], ["hat",7400,.075,.65], ["tom",125,.26,.16],
        ["hat",6300,.13,.72], ["tom",145,.24,.18], ["hat",6800,.39,.70],
        ["tom",165,.23,.18], ["tom",196,.21,.17], ["metal",4100,.68,.74],
        ["tom",234,.20,.15], ["metal",5100,.56,.55], ["metal",950,.25,.26],
        ["click",3300,.18,.42], ["metal",2900,.58,.79], ["metal",2800,.31,.18],
        ["metal",4900,.37,.80], ["metal",1350,.23,.22], ["metal",6500,.51,.70],
        ["metal",4600,.47,.45], ["tom",420,.13,.16], ["tom",305,.17,.20],
        ["tom",385,.12,.12], ["tom",340,.18,.16], ["tom",260,.20,.16],
        ["tom",820,.14,.20], ["tom",640,.20,.24], ["click",3000,.23,.86],
        ["click",4200,.12,.76], ["metal",2100,.29,.27], ["metal",1750,.33,.23],
        ["hat",5200,.19,.88], ["hat",7600,.16,.96], ["click",2100,.11,.07],
        ["click",1600,.29,.11], ["clap",3200,.12,.86], ["clap",2200,.19,.91],
        ["click",2500,.065,.24], ["click",2000,.073,.22], ["click",1700,.085,.24],
        ["metal",3100,.07,.07], ["metal",2800,.41,.07]
    ];

    function drumPCM(note, rate) {
        const [kind, hz, duration, mix] = DRUMS[clamp((note | 0) - 35, 0, 46)];
        const pcm = new Float32Array(Math.ceil(duration * rate));
        let phase = 0, low = 0, old = 0, peak = 0;
        let seed = (note + 1) * 0x45d9f3b | 0;
        const alpha = 1 - Math.exp(-2 * Math.PI * Math.min(hz, 6500) / rate);
        for (let i = 0; i < pcm.length; i++) {
            const t = i / rate, x = t / duration;
            seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5;
            const noise = (seed >>> 0) / 2147483648 - 1;
            low += alpha * (noise - low);
            const high = noise - low, snap = noise - old;
            old = noise;
            const pitch = hz * (1 + (kind === "kick" ? 2.8 : .27) * Math.exp(-t * 65));
            phase += 2 * Math.PI * Math.min(pitch, rate * .2) / rate;
            let body = Math.sin(phase), grit = low;
            if (kind === "snare") grit = .65 * high + .35 * low;
            if (kind === "hat" || kind === "metal") {
                body = Math.sin(phase + 2.1 * Math.sin(phase * 1.41)) * Math.sin(phase * .73);
                grit = .65 * high + .35 * snap;
            }
            if (kind === "clap") {
                body = 0;
                grit = high * (.35 + .65 * Math.exp(-((t * 95) % 1) * 5));
            }
            if (kind === "click") grit = snap;
            const attack = Math.min(1, t / .0015);
            const envelope = attack * Math.exp(-x * (kind === "kick" ? 5 : 6.5)) * Math.min(1, (1-x) * 12);
            const y = envelope * (body * (1-mix) + grit * mix);
            pcm[i] = y;
            peak = Math.max(peak, Math.abs(y));
        }
        // Identical nominal peak across drums; velocity controls loudness.
        if (peak) for (let i = 0; i < pcm.length; i++) pcm[i] *= .88 / peak;
        return pcm;
    }

    function envelope(param, start, duration, attack, decay, release, peak, sustain) {
        const rise = Math.min(attack, duration * .5);
        const fall = Math.min(decay, Math.max(0, duration - rise));
        param.setValueAtTime(0, start);
        param.linearRampToValueAtTime(peak, start + rise);
        param.linearRampToValueAtTime(peak * sustain, start + rise + fall);
        param.setValueAtTime(peak * sustain, start + duration);
        param.linearRampToValueAtTime(0, start + duration + release);
    }

    const MUSIC_GAIN = 3;
    const SFX_GAIN = 1.5;

    // Linear below the knee, smoothly bounded above it. The shaper receives
    // a quarter of the mixed signal, leaving room for simultaneous voices.
    function peakGuardCurve() {
        const curve = new Float32Array(4097);
        for (let i = 0; i < curve.length; i++) {
            const x = 8 * i / (curve.length - 1) - 4;
            const a = Math.abs(x), knee = .64, ceiling = .94;
            curve[i] = Math.sign(x) * (a <= knee ? a :
                knee + (ceiling - knee) * -Math.expm1(-(a - knee) / (ceiling - knee)));
        }
        return curve;
    }

    class LabAudio {
        constructor() {
            this.ctx = null;
            this.effects = new Map();
            this.buffers = new Map();
            this.drums = new Map();
            this.song = null;
            this.playing = false;
            this.voices = new Set();
            this.musicLevel = 0.6 * MUSIC_GAIN;
            this.effectsLevel = SFX_GAIN;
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

        initialize(context = null) {
            if (this.ctx) return;
            const AudioContext = root.AudioContext || root.webkitAudioContext;
            if (!context && !AudioContext) throw new Error("WebAudio ontbreekt");

            this.ctx = context || new AudioContext();
            this.mix = this.ctx.createGain();
            this.master = this.ctx.createGain();
            this.master.gain.value = this.muted ? 0 : 0.95 * this.systemVolume;
            this.sfx = this.ctx.createGain();
            this.sfx.gain.value = this.effectsLevel;
            this.sfx.connect(this.mix);
            this.music = this.ctx.createGain();
            this.music.gain.value = this.musicLevel;
            this.music.connect(this.mix);

            // Preserve a quiet note's gain; control dense passages and sound
            // effects without allowing summed peaks to hard-clip. Volume and
            // mute come AFTER dynamics processing, so 50% really is half.
            let bus = this.mix;
            if (this.ctx.createDynamicsCompressor) {
                this.limiter = this.ctx.createDynamicsCompressor();
                this.limiter.threshold.value = -9;
                this.limiter.knee.value = 6;
                this.limiter.ratio.value = 6;
                this.limiter.attack.value = .003;
                this.limiter.release.value = .15;
                bus.connect(this.limiter);
                bus = this.limiter;
            }
            if (this.ctx.createWaveShaper) {
                const headroom = this.ctx.createGain();
                headroom.gain.value = .25;
                const guard = this.ctx.createWaveShaper();
                guard.curve = peakGuardCurve();
                bus.connect(headroom); headroom.connect(guard);
                bus = guard;
            }
            bus.connect(this.master);

            this.output = this.ctx.createAnalyser();
            this.output.fftSize = 512;
            this.meter = new Float32Array(this.output.fftSize);
            this.byteMeter = new Uint8Array(this.output.fftSize);
            this.master.connect(this.output);
            this.output.connect(this.ctx.destination);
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
            oscillator.connect(gain); gain.connect(this.mix);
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
            oscillator.connect(gain); gain.connect(this.mix);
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
                peak: this.signalPeak, testPeak: this.testPeak, instrumentBank: "FM128 BOOST",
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
            this.musicLevel = clamp(volume / 127, 0, 1) * 0.9 * MUSIC_GAIN;
            if (this.music) this.music.gain.value = this.musicLevel;
        }

        note(voice, when, length) {
            if (this.voices.size >= 48 || !Number.isFinite(length) || length <= 0) return;
            const ctx = this.ctx, gain = ctx.createGain();
            const pan = ctx.createStereoPanner ? ctx.createStereoPanner() : null;
            const nodes = [gain];
            const sources = [];
            const amplitude = .105 * Math.pow(clamp(voice.velocity / 127, 0, 1), 1.4) *
                clamp(voice.volume / 127, 0, 1);

            let end;
            if (voice.percussion) {
                const key = clamp(voice.note | 0, 35, 81);
                if (!this.drums.has(key)) {
                    const pcm = drumPCM(key, ctx.sampleRate);
                    const buffer = ctx.createBuffer(1, pcm.length, ctx.sampleRate);
                    buffer.getChannelData(0).set(pcm);
                    this.drums.set(key, buffer);
                }
                const source = ctx.createBufferSource();
                source.buffer = this.drums.get(key);
                source.connect(gain);
                gain.gain.setValueAtTime(amplitude * 1.12, when);
                end = when + source.buffer.duration;
                sources.push(source);
            } else {
                const [ratio, index, attack, decay, sustain, release, level, color] = fmPatch(voice.program);
                const carrier = ctx.createOscillator(), modulator = ctx.createOscillator();
                const depth = ctx.createGain();
                const hz = 440 * Math.pow(2, (clamp(voice.note, 0, 127) - 69) / 12);
                const modHz = Math.min(hz * ratio, ctx.sampleRate * .20);
                const excursion = Math.max(0, Math.min(modHz * index, ctx.sampleRate * .43 - hz - modHz));
                carrier.type = modulator.type = "sine";
                carrier.frequency.value = hz;
                modulator.frequency.value = modHz;

                // Audio-rate frequency modulation, with a second envelope for
                // the changing spectrum (bright attack, mellow sustain).
                modulator.connect(depth);
                depth.connect(carrier.frequency);
                carrier.connect(gain);
                envelope(depth.gain, when, length, attack, decay, release, excursion, color);
                envelope(gain.gain, when, length, attack, decay, release, amplitude * level, sustain);
                end = when + length + release;
                sources.push(carrier, modulator);
                nodes.push(depth);
            }

            if (pan) {
                pan.pan.value = clamp((voice.pan - 64) / 64, -1, 1);
                gain.connect(pan); pan.connect(this.music);
                nodes.push(pan);
            } else gain.connect(this.music);

            // One logical voice (not one oscillator) counts towards polyphony.
            // Stop every operator together on pause, track change or HOME.
            const active = {stop: () => {
                for (const source of sources) { try { source.stop(); } catch {} }
            }};
            this.voices.add(active);
            sources[0].onended = () => {
                this.voices.delete(active);
                for (const node of [...sources, ...nodes]) node.disconnect();
            };
            for (const source of sources) {
                source.start(when);
                source.stop(end + .005);
            }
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

    if (typeof module !== "undefined" && module.exports) module.exports = {decodeEffect, decodeMus, LabAudio, fmPatch, drumPCM, peakGuardCurve};
    else { root.LabAudio = LabAudio; root.PocketOSFmPatch = fmPatch; }
})(globalThis);

