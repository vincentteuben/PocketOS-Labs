"use strict";
const assert=require("node:assert/strict");
const D=require("../web/riddim/engine.js");
const {fmPatch}=require("../web/audio.js");
function collect(e,seconds) {
    const n=Math.ceil(e.rate*seconds/128)*128, out=new Float32Array(n);
    const l=new Float32Array(128),r=new Float32Array(128);
    for(let i=0;i<n;i+=128){
        e.render(l,r);out.set(l,i);
        for(let j=0;j<128;j++)assert(Number.isFinite(l[j])&&Number.isFinite(r[j])&&Math.abs(l[j])<=1&&Math.abs(r[j])<=1);
    }
    return out;
}
const rms=a=>Math.sqrt(a.reduce((sum,v)=>sum+v*v,0)/a.length);
const difference=(a,b)=>a.reduce((sum,v,i)=>sum+Math.abs(v-b[i]),0)/a.length;
const signatures=[];
for(const rate of [44100,48000]) {
    const initial=D.initial();
    assert.deepEqual(initial.map(t=>t.name),["Kick","Clap","Open hi-hat","Closed hi-hat"]);
    assert.deepEqual(initial.map(t=>t.steps.reduce((mask,on,i)=>mask+(on?1<<i:0),0)),[0x1111,0x0101,0x4444,0xffff]);
    const chunks=[];
    for(let i=0;i<4;i++){
        const e=new D.Engine(rate);e.trigger(i);
        const pcm=collect(e,.6);assert(rms(pcm)>.001,"drum "+i+" audible");
        chunks.push(pcm);assert(rms(pcm.slice(-1280))<.001,"drum "+i+" ends");
    }
    for(let i=0;i<4;i++)for(let j=i+1;j<4;j++)assert(difference(chunks[i],chunks[j])>.004);
    signatures.push(chunks.map(x=>rms(x).toFixed(4)));
    // Identical drums diverge immediately when an active voice is edited.
    const a=new D.Engine(rate),b=new D.Engine(rate);a.trigger(2);b.trigger(2);
    assert.deepEqual(collect(a,.03),collect(b,.03));b.update(2,{cutoff:800,noise:.05,fm:6});
    assert(difference(collect(a,.1),collect(b,.1))>.005);
    // All GM patches originate from the exact shared DOOM FM bank.
    for(let program=0;program<128;program++){
        const p=D.gmPatch(program,fmPatch), fm=fmPatch(program);
        assert.equal(p.ratio,fm[0]);assert.equal(p.fm,fm[1]);assert.equal(p.fmColor,fm[7]);
        const e=new D.Engine(rate);e.setTracks([{patch:p,steps:[]}]);e.trigger(0,60);
        assert(rms(collect(e,.32))>.0005,"GM program "+program+" audible");
    }
    const steps=[];const e=new D.Engine(rate,s=>steps.push(s));e.start();
    collect(e,1);const prev=e.step;const until=e.until;e.update(0,{frequency:100,drive:5});e.add({patch:D.patch()});
    assert(e.playing&&e.step===prev&&e.until===until);
    collect(e,1);assert(steps.length>=16);assert(steps.every((s,i)=>s===i%16));
    e.stop();collect(e,2.1);assert(!e.playing&&e.tracks.every(t=>t.voices.every(v=>!v.active)));
    // The full control range and polyphony stay bounded; no invalid samples.
    const stress=new D.Engine(rate);for(let i=4;i<12;i++)stress.add({patch:D.patch()});
    for(let i=0;i<12;i++){stress.update(i,{frequency:12000,pitch:48,fm:8,resonance:.92,cutoff:18000,drive:8,release:2000,noise:.5});for(let j=0;j<9;j++)stress.trigger(i);}
    collect(stress,.12);assert(stress.tracks.every(t=>t.voices.length===8));
}
console.log("RIDDIM FAST PASS: 4 procedural drums, 128 shared FM patches × 2 rates, live active-voice edits, clock continuity, stop/release, 12-track polyphony");
console.log("Drum RMS @ 44.1/48 kHz:",signatures);
