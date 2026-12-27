// Exercise the real WebAudio graph with original isolated test notes only.
const assert = require("node:assert/strict");
const path = require("node:path");
const { chromium, webkit } = require("playwright");

(async () => {
    const useChromium = process.env.FM_BROWSER === "chromium";
    const browser = await (useChromium ? chromium : webkit).launch(useChromium && process.env.CHROMIUM_PATH
        ? {executablePath: process.env.CHROMIUM_PATH, args: ["--no-sandbox"]} : {});
    try {
        const page = await browser.newPage();
        await page.addScriptTag({path: path.resolve(__dirname, "../web/audio.js")});
        const result = await page.evaluate(async () => {
            const rate = 44100;
            const Offline = globalThis.OfflineAudioContext || globalThis.webkitOfflineAudioContext;
            const context = (seconds) => {
                const audio = new LabAudio();
                audio.ctx = new Offline(2, Math.ceil(rate * seconds), rate);
                audio.music = audio.ctx.createGain();
                audio.music.connect(audio.ctx.destination);
                return audio;
            };
            const voice = {note: 60, velocity: 100, volume: 110, pan: 64, percussion: false};
            let min = Infinity, max = 0, count = 0;
            const distinct = new Set();

            // Render each of the 128 melodic programs and 47 drums, separated
            // by time so no score/loop or external game data is needed.
            for (const percussion of [false, true]) {
                const total = percussion ? 47 : 128;
                for (let offset = 0; offset < total; offset += 8) {
                    const n = Math.min(8, total - offset);
                    const audio = context(n);
                    for (let i = 0; i < n; i++)
                        audio.note({...voice, percussion, program: offset+i,
                            note: percussion ? 35+offset+i : 60}, i+.02, .20);
                    const buffer = await audio.ctx.startRendering();
                    const pcm = buffer.getChannelData(0);
                    for (let i = 0; i < n; i++) {
                        let peak = 0, squares = 0;
                        const start = Math.floor((i+.02)*rate);
                        for (let j = start; j < (i+1)*rate; j++) {
                            const x = pcm[j];
                            if (!Number.isFinite(x)) throw Error("non-finite sample");
                            peak = Math.max(peak, Math.abs(x));
                            squares += x*x;
                        }
                        if (peak < .001 || peak > .2) throw Error("bad peak " + peak);
                        min = Math.min(min, peak); max = Math.max(max, peak); count++;
                        if (!percussion) distinct.add(squares.toFixed(7));
                    }
                    if (audio.notesStarted !== n) throw Error("lost notes");
                }
            }

            // Short high note at full velocity, hard stereo pan, 48 logical
            // voices, and stop-before-start including both FM operators.
            const audio = context(.4);
            for (let i = 0; i < 50; i++)
                audio.note({...voice, note: 127, program: i, velocity: 127, pan: 127}, .10, .025);
            if (audio.voices.size !== 48 || audio.notesStarted !== 48) throw Error("polyphony cap");
            audio.stopSong();
            if (audio.voices.size !== 0) throw Error("stopSong leaked voices");
            const silence = await audio.ctx.startRendering();
            for (const value of silence.getChannelData(0))
                if (Math.abs(value) > .00001) throw Error("cancelled voice audible");

            const stereo = context(.4);
            stereo.note({...voice, note: 110, program: 30, pan: 127}, .02, .03);
            const stereoPCM = await stereo.ctx.startRendering();
            const sum = ch => stereoPCM.getChannelData(ch).reduce((a,b) => a+b*b, 0);
            if (sum(1) <= .0001 || (stereo.ctx.createStereoPanner && sum(0) > sum(1)*.01))
                throw Error("stereo routing or short high note");
            // Exercise the production mixer itself, not just individual
            // patch oscillators. An isolated soft note models phone playback.
            async function renderMix({legacy = false, volume = 100, mute = false, stress = false, music = 64} = {}) {
                const mixed = new LabAudio();
                mixed.initialize(new Offline(2, Math.ceil(rate * .8), rate));
                mixed.musicVolume(music);
                mixed.setSystemVolume(volume);
                mixed.setMuted(mute);
                if (legacy) mixed.music.gain.value /= 3;
                mixed.note({...voice, program: 30, velocity: 62, volume: 88}, .05, .3);
                if (stress) {
                    for (let i=0; i<47; i++)
                        mixed.note({...voice, program: 30, velocity: 127, volume: 127}, .05, .35);
                    for (let i=0; i<8; i++) {
                        const osc = mixed.ctx.createOscillator();
                        osc.frequency.value = 220;
                        osc.connect(mixed.sfx);
                        osc.start(.05); osc.stop(.4);
                    }
                }
                const data = await mixed.ctx.startRendering();
                let peak = 0, energy = 0;
                for(let ch=0; ch<data.numberOfChannels; ch++)
                    for(const value of data.getChannelData(ch)) {
                        if (!Number.isFinite(value)) throw Error("non-finite mix");
                        peak = Math.max(peak, Math.abs(value)); energy += value*value;
                    }
                return {peak, energy};
            }
            const old = await renderMix({legacy: true}), boosted = await renderMix();
            const half = await renderMix({volume: 50}), silent = await renderMix({mute: true, stress: true});
            const off = await renderMix({music: 0}), loud = await renderMix({stress: true, music: 127});
            const gainDb = 10*Math.log10(boosted.energy/old.energy);
            if (!(gainDb > 8 && boosted.peak > .01)) throw Error("insufficient mobile boost: " + gainDb);
            if (Math.abs(half.peak/boosted.peak - .5) > .005) throw Error("master scaling");
            if (silent.peak > .00001 || off.peak > .00001) throw Error("mute/zero music");
            if (loud.peak > .90 || loud.peak < .1) throw Error("bad peak guard: " + loud.peak);
            return {count, distinct: distinct.size, min, max, gainDb, loudPeak: loud.peak};
        });
        assert.equal(result.count, 175);
        assert(result.distinct >= 124, "melodic spectra/envelopes unexpectedly identical");
        console.log((useChromium ? "Chromium" : "WebKit") + " FM128 offline WebAudio PASS", result);
    } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exitCode = 1; });
