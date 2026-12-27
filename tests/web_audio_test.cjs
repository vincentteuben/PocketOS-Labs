const assert = require("node:assert/strict");
const {decodeEffect, decodeMus, LabAudio, fmPatch, drumPCM, peakGuardCurve} = require("../web/audio.js");

// Synthetic fixtures only: test sample and two short isolated exercise notes.
const sample = new Uint8Array(44);
const sampleHeader = new DataView(sample.buffer);
sampleHeader.setUint16(0, 3, true);
sampleHeader.setUint16(2, 11025, true);
sampleHeader.setUint32(4, 36, true);
sample.set([0, 128, 255, 64], 24);
const decoded = decodeEffect(sample);
assert.equal(decoded.rate, 11025);
assert.equal(decoded.pcm.length, 4);
assert.equal(decoded.pcm[0], -1);
assert.equal(decoded.pcm[1], 0);
assert.equal(decodeEffect(sample.slice(0, 12)), null);
const events = Uint8Array.from([0x90, 0xbc, 90, 14, 0x80, 60, 14, 0x60]);
const mus = new Uint8Array(16 + events.length);
mus.set([77, 85, 83, 26]);
const head = new DataView(mus.buffer);
head.setUint16(4, events.length, true);
head.setUint16(6, 16, true);
mus.set(events, 16);
const song = decodeMus(mus);
assert.equal(song.notes.length, 1);
assert.equal(song.notes[0].note, 60);
assert.equal(song.notes[0].duration, 0.1);
assert.equal(song.duration, 0.2);
assert.equal(decodeMus(mus.slice(0, 18)), null);
console.log("WebAudio decoder FAST: PASS");

// Check every original patch and all GM percussion keys without a WAD.
const patches = Array.from({length: 128}, (_, program) => fmPatch(program));
assert.equal(new Set(patches.map(p => p.join(","))).size, 128);
for (const [ratio, index, attack, decay, sustain, release, level, color] of patches) {
    assert(ratio > 0 && index > 0 && index <= 8);
    assert(attack > 0 && decay > 0 && release > 0);
    assert(sustain >= 0 && sustain <= 1 && level > 0 && color >= 0 && color <= 1);
}
assert.equal(fmPatch(-1), patches[0]);
assert.equal(fmPatch(128), patches[127]);
for (const rate of [44100, 48000]) {
    const seen = new Set();
    for (let note = 35; note <= 81; note++) {
        const pcm = drumPCM(note, rate);
        assert(pcm.length > 10 && pcm.length < rate);
        let peak = 0;
        for (const x of pcm) {
            assert(Number.isFinite(x));
            peak = Math.max(peak, Math.abs(x));
        }
        assert(peak > .85 && peak <= .89);
        assert(pcm[0] === 0);
        assert(Math.abs(pcm.at(-1)) < .001);
        assert.deepEqual(pcm, drumPCM(note, rate));
        seen.add(pcm.slice(0, 64).join(","));
    }
    assert.equal(seen.size, 47);
}
console.log("FM128 FAST: 128 distinct patches; 47 deterministic drums at 44.1/48 kHz PASS");

// The FAST path checks scheduling and cleanup as well as patch data;
// real sample rendering is separately covered by the WebKit test.
class Param {
    constructor() { this.last = -Infinity; this.events = []; }
    setValueAtTime(value, t) {
        assert(Number.isFinite(value) && Number.isFinite(t) && t >= this.last);
        this.last = t; this.events.push([value,t]);
    }
    linearRampToValueAtTime(value, t) { this.setValueAtTime(value,t); }
}
class Node {
    constructor() {
        this.frequency = new Param(); this.gain = new Param(); this.pan = new Param();
        this.edges = []; this.stops = [];
    }
    connect(node) { this.edges.push(node); }
    disconnect() { this.edges = []; }
    start(t) { this.started = t; }
    stop(t) { this.stops.push(t); }
}
const audio = new LabAudio(), sources = [];
const source = () => { const node = new Node(); sources.push(node); return node; };
audio.ctx = {
    sampleRate: 48000, createOscillator: source, createBufferSource: source,
    createGain: () => new Node(), createStereoPanner: () => new Node(),
    createBuffer: (_,size,rate) => {
        const pcm = new Float32Array(size);
        return {duration: size/rate, getChannelData: () => pcm};
    }
};
audio.music = new Node();
const voice = {note: 64, program: 30, velocity: 127, volume: 100, pan: 0};
audio.note(voice, 1, .001);
assert.equal(sources.length, 2);
assert.equal(audio.voices.size, 1);
assert.equal(sources[0].started, sources[1].started);
assert.equal(sources[0].stops[0], sources[1].stops[0]);
assert.equal(sources[1].edges[0].edges[0], sources[0].frequency);
sources[0].onended();
assert.equal(audio.voices.size, 0);
assert.equal(sources[1].edges.length, 0);

for (let i=0; i<49; i++) audio.note({...voice, program: i}, 2, .2);
assert.equal(audio.voices.size, 48);
assert.equal(sources.length, 98);
audio.stopSong();
assert.equal(audio.voices.size, 0);
for (const node of sources.slice(2)) assert.equal(node.stops.length, 2);
audio.note({...voice, note: 36, percussion: true}, 3, .01);
audio.note({...voice, note: 36, percussion: true}, 4, .01);
assert.equal(audio.drums.size, 1);
assert.equal(sources.at(-1).buffer, sources.at(-2).buffer);
audio.stopSong();
console.log("FM128 FAST: short note, two-operator graph, 48-voice cap, cancellation and drum cache PASS");

// The mobile mix keeps every control at its original range, including zero.
const mixer = new LabAudio();
assert.equal(mixer.effectsLevel, 1.5);
mixer.musicVolume(127);
assert.equal(mixer.musicLevel, 2.7);
mixer.musicVolume(0);
assert.equal(mixer.musicLevel, 0);
mixer.master = new Node();
mixer.setSystemVolume(50);
assert.equal(mixer.master.gain.value, .475);
mixer.setMuted(true);
assert.equal(mixer.master.gain.value, 0);
mixer.setMuted(false);
assert.equal(mixer.master.gain.value, .475);
const curve = peakGuardCurve();
assert.equal(curve[2048], 0);
for (let i=0; i<curve.length; i++) {
    assert(Number.isFinite(curve[i]) && Math.abs(curve[i]) <= .941);
    if (i) assert(curve[i] >= curve[i-1]);
    const input = 8*i/(curve.length-1)-4;
    if (Math.abs(input) <= .64) assert(Math.abs(curve[i]-input) < .000001);
}
console.log("Mobile mix FAST: 3x music, 1.5x FX, linear low-level signal, bounded peaks and master mute PASS");
