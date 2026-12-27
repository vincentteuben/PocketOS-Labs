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

// The native buffer route schedules bounded stereo PCM at the contract rate.
// Safari resamples the 44.1 kHz AudioBuffer to the browser's hardware rate.
const PCMDirect=require("../web/riddim-native/pcm-direct.js");
let pulls=0, ctx={state:"suspended",currentTime:0};
const starts=[];
ctx.createBuffer=(channels,length,rate)=>{
    assert.equal(channels,2);assert.equal(rate,44100);
    const buffers=[new Float32Array(length),new Float32Array(length)];
    return {length,getChannelData:i=>buffers[i]};
};
ctx.createBufferSource=()=>({
    connect(){},disconnect(){},stop(){},
    start(t){starts.push({source:this,time:t});}
});
const adapter=new PCMDirect(ctx,{},()=>{
    pulls++;
    const data=new Int16Array(512);
    for(let i=0;i<256;i++){data[i*2]=8192;data[i*2+1]=-4096;}
    return data;
});
adapter.prime();adapter.prime();adapter.pump();
assert.equal(pulls,0);assert.equal(starts.length,1);
ctx.state="running";adapter.pump();
assert.equal(adapter.sources.size,3);assert.equal(pulls,12);
for(const {source} of starts.slice(1)){
    assert.equal(source.buffer.length,1024);
    assert(source.buffer.getChannelData(0).every(x=>x===.25));
    assert(source.buffer.getChannelData(1).every(x=>x===-.125));
}
assert(Math.abs(starts[2].time-starts[1].time-1024/44100)<1e-8);
adapter.pump();assert.equal(pulls,12);
for(let n=0;n<100;n++){
    ctx.currentTime+=.02;
    for(const entry of starts)if(!entry.ended&&entry.time!==undefined&&entry.time+1024/44100<=ctx.currentTime){
        entry.ended=true;entry.source.onended();
    }
    adapter.pump();
    assert(adapter.sources.size<=5);
    assert(adapter.cursor-ctx.currentTime<.1);
}
assert(adapter.underruns===0);
ctx.currentTime+=1;for(const entry of starts)if(!entry.ended){entry.ended=true;entry.source.onended();}
adapter.pump();assert(adapter.underruns>0);
adapter.close();assert.equal(adapter.sources.size,0);
console.log("RIDDIM native buffer PCM FAST PASS: bounded lookahead, contiguous 44100 Hz stereo and late-pump recovery");
