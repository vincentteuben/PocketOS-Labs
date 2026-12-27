// Exercise browser file and microphone bridges through the real native host JavaScript.
"use strict";
const fs=require('node:fs');const vm=require('node:vm');const assert=require('node:assert/strict');
const script=fs.readFileSync(require('node:path').join(__dirname,'../web/riddim-native/app.js'),'utf8');
const memory=new Map();const downloads=[];const fakeTrack={enabled:false,stopCalled:false,stop(){this.stopCalled=true}};
function makeModule(){
 const heap=new Uint8Array(3600000), caps=[524288,66048,110000,110000,110000,110000,110000], files=[1040000,1900000,3000000,3110000,3220000,3330000,3440000], versions=caps.map(()=>0), sizes=caps.map(()=>0);
 let allowed=false, armed=false,count=0, capture=[], selectedSlot=0;
 return {HEAPU8:heap,HEAP16:new Int16Array(heap.buffer),HEAPU16:new Uint16Array(heap.buffer),_riddim_start:()=>1,_riddim_step:()=>{},_riddim_frames:()=>1,_riddim_pixels:()=>0,_riddim_ready:()=>1,_riddim_pcm:()=>2000000,
 _riddim_playing:()=>0,_riddim_playhead:()=>0,_riddim_selected:()=>0,_riddim_tracks:()=>4,_riddim_project_slot:()=>selectedSlot,selectSlot:n=>{selectedSlot=n},_riddim_view:()=>3,_riddim_touch:()=>{},_riddim_cancel:()=>{},_riddim_value:()=>0,_riddim_steps:()=>0x1111,_riddim_preset:()=>0,
 _riddim_file_size:i=>sizes[i],_riddim_file_capacity:i=>caps[i],_riddim_file_revision:i=>versions[i],_riddim_file_data:i=>files[i],_riddim_file_buffer:()=>2120000,_riddim_file_import:(i,n)=>{heap.copyWithin(files[i],2120000,2120000+n);sizes[i]=n;versions[i]++;return 1},
 _riddim_capture_enable:b=>{allowed=!!b;if(!allowed)armed=false},_riddim_capture_enabled:()=>allowed,_riddim_capture_active:()=>armed,_riddim_capture_frames:()=>count,_riddim_capture_buffer:()=>2700000,_riddim_capture_capacity:()=>4096,_riddim_capture_feed:(n,r)=>{if(!armed||!allowed||r<8000)return 0;count+=n;capture.push(...new Int16Array(heap.buffer,2700000,n));return 1},
 record:()=>{if(allowed){armed=true;count=0}}, stop:()=>{armed=false}, saved:()=>{heap.set([4,3,2,1],files[0]);sizes[0]=4;versions[0]++}, captured:()=>capture};
}
function start(){
 const wasm=makeModule(), elements={}, raf=[], events={};let processor, inputRequests=0;
 function element(id){return elements[id] ||= {id,listeners:{},textContent:'',width:960,height:540,value:'',addEventListener(n,f){this.listeners[n]=f},getContext:()=>({createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),putImageData(){}}),click(){this.onclick?.()},remove(){},paused:true,pause(){},setPointerCapture(){}}}
 function node(){return {connect(){},disconnect(){},gain:{value:1}}}
 function AudioContext(){Object.assign(this,{state:'running',sampleRate:44100,currentTime:0,destination:node(),createGain:node,resume:()=>Promise.resolve(),createMediaStreamSource:node,createScriptProcessor:()=>processor=node()})}
 function GainNode(ctx,opts){Object.assign(this,node(),{gain:{value:opts.gain}})}
 const input={getTracks:()=>[fakeTrack],getAudioTracks:()=>[fakeTrack]};
 const document={hidden:false,getElementById:element,addEventListener(n,f){events[n]=f},createElement:()=>({click(){downloads.push(this)},remove(){}}),body:{appendChild(){}}};
 const global={document,navigator:{audioSession:{},mediaDevices:{getUserMedia:()=>{inputRequests++;return Promise.resolve(input)} }},performance:{now:()=>2000},AudioContext,GainNode,PCMDirect:class{prime(){}pump(){}close(){}},requestAnimationFrame:f=>raf.push(f),setInterval:()=>1,clearInterval(){},setTimeout(){},window:{addEventListener(n,f){events[n]=f}},createRiddim:()=>Promise.resolve(wasm),URL:{createObjectURL:blob=>{downloads.push(blob);return 'blob:test'},revokeObjectURL(){}},Blob,atob,btoa,localStorage:{getItem:k=>memory.get(k)||null,setItem:(k,v)=>memory.set(k,v)}};
 const context=vm.createContext(global);vm.runInContext(script,context);
 return {context,wasm,el:element,frame:()=>{const f=raf.shift();assert(f);f(2000)},drain:()=>new Promise(r=>setImmediate(r)),processor:()=>processor,inputRequests:()=>inputRequests,events};
}
const selectFile=async(v,id,name,data)=>{const target=v.el(id);target.files=[{name,size:data.length,arrayBuffer:async()=>Uint8Array.from(data).buffer}];target.onchange({target});await v.drain();};
(async()=>{
 let v=start();await v.drain();v.frame();assert(v.context.riddimNative.state().ready);assert.equal(v.inputRequests(),0);
 await selectFile(v,'projectFile','test.project',[1,2,3]);assert.equal(v.context.riddimNative.state().projectBytes,3);assert.equal(memory.get('pocketos.riddim-studio.project.v1'),'AQID');
 await selectFile(v,'sampleFile','sample.wav',[82,73,70,70]);assert.equal(v.context.riddimNative.state().sampleBytes,4);let r=v.context.riddimNative.state().sampleRevision;
 await selectFile(v,'sampleFile','sample.exe',[2]);assert.equal(v.context.riddimNative.state().sampleRevision,r);
 v=start();await v.drain();v.frame();assert.equal(v.context.riddimNative.state().projectBytes,3);assert.equal(v.context.riddimNative.state().sampleBytes,4);
 v.wasm.saved();v.frame();assert.equal(memory.get('pocketos.riddim-studio.project.v1'),'BAMCAQ==');
 v.el('exportProject').onclick({currentTarget:v.el('exportProject'),preventDefault(){assert.fail('download cancelled')}});assert.deepEqual([...new Uint8Array(await downloads[0].arrayBuffer())],[4,3,2,1]);assert.equal(v.el('exportProject').download,'riddim-v2.project');assert.equal(v.el('exportProject').href,'blob:test');
 v.wasm.selectSlot(2);
 let cancelled=false;v.el('exportProject').onclick({currentTarget:v.el('exportProject'),preventDefault(){cancelled=true}});assert(cancelled,'empty slot must not follow the stale link');
 await selectFile(v,'projectFile','slot3.project',[8,9,10]);assert.equal(v.context.riddimNative.state().projectBytes,3);assert.equal(memory.get('pocketos.riddim-studio.project.slot3.v1'),'CAkK');
 v.wasm.selectSlot(0);assert.equal(v.context.riddimNative.state().projectBytes,4);
 v.el('exportSample').onclick({currentTarget:v.el('exportSample'),preventDefault(){assert.fail('download cancelled')}});assert.deepEqual([...new Uint8Array(await downloads[1].arrayBuffer())],[82,73,70,70]);assert.equal(v.el('exportSample').download,'riddim-sample.wav');assert.equal(v.el('exportSample').href,'blob:test');
 v=start();await v.drain();v.frame();v.wasm.selectSlot(2);
 assert.equal(v.context.riddimNative.state().projectBytes,3);v.wasm.selectSlot(0);
 assert.equal(v.context.riddimNative.state().projectBytes,4);
 v.el('microphone').listeners.click();await v.drain();assert.equal(v.inputRequests(),1);assert(v.context.riddimNative.state().captureEnabled);assert(!fakeTrack.enabled);assert.equal(v.context.riddimNative.state().captureFrames,0);
 const out=new Float32Array([1,1,1]);const input=new Float32Array([-1,0,1]);const event={outputBuffer:{numberOfChannels:1,getChannelData:()=>out},inputBuffer:{sampleRate:44100,getChannelData:()=>input}};
 v.processor().onaudioprocess(event);assert.equal(v.context.riddimNative.state().captureFrames,0);assert(out.every(x=>x===0));
 v.wasm.record();v.frame();assert(fakeTrack.enabled);v.processor().onaudioprocess(event);assert.deepEqual(v.wasm.captured(),[-32768,0,32767]);assert(out.every(x=>x===0));
 v.wasm.stop();v.frame();assert(!v.context.riddimNative.state().captureEnabled);assert(!v.context.riddimNative.state().micArmed);assert(fakeTrack.stopCalled);assert.equal(v.processor().onaudioprocess,null);
 console.log('RIDDIM native device bridge FAST PASS: bounded file import, invalid format extension retained, persistence/restore, byte-exact project/WAV export, explicit mic permission, no feeds before Record, mono PCM16, silent output, native detach and browser device release.');
})().catch(err=>{console.error(err);process.exit(1)});
