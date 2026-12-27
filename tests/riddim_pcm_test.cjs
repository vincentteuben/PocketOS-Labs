"use strict";
const assert=require("node:assert/strict");
const fs=require("node:fs");
const vm=require("node:vm");
const path=require("node:path");
const source=fs.readFileSync(path.join(__dirname,"../web/riddim-native/pcm-worklet.js"),"utf8");

for(const rate of [44100,48000,96000]){
    let Type, needed=0;
    class Worklet {
        constructor(){this.port={onmessage:null,postMessage:msg=>{assert.equal(msg.need,1024);needed++;}};}
    }
    const context={AudioWorkletProcessor:Worklet,sampleRate:rate,Int16Array,Math,registerProcessor:(name,C)=>{
        assert.equal(name,"pocketos-pcm");Type=C;
    }};
    vm.runInNewContext(source,context);
    const p=new Type(),left=new Float32Array(128),right=new Float32Array(128);
    const data=new Int16Array(2048);
    for(let i=0;i<1024;i++){data[i*2]=8192;data[i*2+1]=-4096;}
    const process=()=>p.process([],[[left,right]]);
    process();assert.equal(needed,1);
    p.port.onmessage({data});assert.equal(p.count,1024);
    for(let n=0;n<200;n++){
        const prior=needed;
        assert(process());
        assert(left.every(x=>Math.abs(x-.25)<1e-6));
        assert(right.every(x=>Math.abs(x+.125)<1e-6));
        if(needed>prior)p.port.onmessage({data});
        assert(p.count<=p.capacity);
    }
    for(let n=0;n<100;n++)process();
    assert(p.underruns>0 && !p.started);
    p.port.onmessage({data});process();
    assert(left.every(x=>Math.abs(x-.25)<1e-6));
}
console.log("RIDDIM PCM adapter FAST PASS: bounded FIFO, exact stereo, 44.1/48/96 kHz resampling, underrun and recovery");

// Direct fallback interpolates the exact same native stream across blocks.
const PCMDirect=require("../web/riddim-native/pcm-direct.js");
for(const rate of [44100,48000,96000]){
    let count=0,pulls=0;
    const frame = i => [((i%1024)-512)*32,((i%1024)-512)*-16];
    const adapter=new PCMDirect(rate,()=>{
        pulls++;
        const block=new Int16Array(512);
        for(let i=0;i<256;i++){
            const [l,r]=frame(count++);
            block[i*2]=l;block[i*2+1]=r;
        }
        return block;
    });
    let pos=0;
    for(let n=0;n<10;n++){
        const l=new Float32Array(2048),r=new Float32Array(2048);
        adapter.render(l,r);
        for(let i=0;i<l.length;i++){
            const x=pos*44100/rate, base=Math.floor(x), fraction=x-base;
            const a=frame(base),b=frame(base+1);
            assert(Math.abs(l[i]-(a[0]+(b[0]-a[0])*fraction)/32768)<1e-5);
            assert(Math.abs(r[i]-(a[1]+(b[1]-a[1])*fraction)/32768)<1e-5);
            pos++;
        }
    }
    assert(pulls<=Math.ceil((pos*44100/rate+2)/256)+1);
}
console.log("RIDDIM direct PCM FAST PASS: sample-clock continuity, stereo interpolation across 256-frame boundaries and bounded pulls");
