// Exercise mobile gesture gating and a resume promise that never resolves.
"use strict";
const assert=require("node:assert/strict");
const fs=require("node:fs");
const vm=require("node:vm");
const PCMDirect=require("../web/riddim-native/pcm-direct.js");
const source=fs.readFileSync(require("node:path").join(__dirname,"../web/riddim-native/app.js"),"utf8");

class Element {
    constructor(){this.listeners={};this.textContent="";this.width=960;this.height=540;this.paused=true;}
    addEventListener(name,fn){(this.listeners[name] ||= []).push(fn);}
    emit(name,e={}){for(const fn of this.listeners[name]||[])fn(e);}
    getContext(){return {createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),putImageData:()=>{}};}
    getBoundingClientRect(){return {left:0,top:0,width:960,height:540};}
    setPointerCapture(){}
    pause(){this.paused=true;}
    play(){this.paused=false;return Promise.resolve();}
}

(async()=>{
    const dom=Object.fromEntries(["screen","audio","route","status","mediaOutput","fullscreen"].map(x=>[x,new Element()]));
    let attempts=0, contexts=0, directNode, now=10,pulls=0, gesture=false, onPicture;
    const heap=new Int16Array(512).fill(16384);
    class AudioContext {
        constructor(){assert(gesture,"context must be created during a released gesture");contexts++;this.state="suspended";this.sampleRate=48000;this.destination={};}
        createGain(){return {connect(){},disconnect(){}};}
        createScriptProcessor(size,input,output){
            assert.equal(size,2048);assert.equal(input,0);assert.equal(output,2);
            directNode={connect(){},disconnect(){}};return directNode;
        }
        resume(){
            assert(gesture,"resume should begin during direct touch/click");
            attempts++;
            if(attempts===1)return new Promise(()=>{}); // WKWebView can leave a locked resume pending
            this.state="running";return Promise.resolve();
        }
        createMediaStreamDestination(){return {stream:{}};}
    }
    const wasm={HEAP16:heap,_riddim_start:()=>1,_riddim_pcm:()=>{pulls++;return 0;},
        _riddim_touch:()=>{},_riddim_ready:()=>1,_riddim_playing:()=>1,_riddim_playhead:()=>0,
        _riddim_selected:()=>0,_riddim_tracks:()=>4,_riddim_view:()=>3,_riddim_frames:()=>1};
    const context={document:{getElementById:x=>dom[x],addEventListener(){}},
        navigator:{maxTouchPoints:5,audioSession:{}},performance:{now:()=>now},PCMDirect,AudioContext,
        requestAnimationFrame:fn=>{onPicture=fn;},createRiddim:()=>Promise.resolve(wasm),Uint8ClampedArray,Uint32Array,Int16Array,Math,Promise};
    vm.createContext(context);vm.runInContext(source,context);await Promise.resolve();
    const event={preventDefault(){},pointerId:1,clientX:365,clientY:30};
    dom.screen.emit("pointerdown",event);
    assert.equal(contexts,0,"touch down is not a trusted activation on mobile");
    gesture=true;
    dom.screen.emit("pointerup",event);
    assert.equal(contexts,1);assert.equal(attempts,1);
    dom.audio.emit("click");
    assert.equal(attempts,2,"retry must not be blocked by a pending resume promise");
    assert.equal(context.navigator.audioSession.type,"playback");
    gesture=false;
    const l=new Float32Array(2048),r=new Float32Array(2048);
    directNode.onaudioprocess({outputBuffer:{getChannelData:i=>i?r:l}});
    assert(l.every(x=>x===.5)&&r.every(x=>x===.5));assert(pulls>0);
    const state=context.riddimNative.state();
    assert.equal(state.driver,"direct");assert.equal(state.audioState,"running");
    assert.equal(state.nativePeak,.5);assert.equal(state.blocks,pulls);
    gesture=true;dom.route.emit("click");assert.equal(context.riddimNative.state().output,"media");
    dom.route.emit("click");assert.equal(context.riddimNative.state().output,"speaker");
    assert.equal(contexts,1);
    console.log("RIDDIM mobile unlock FAST PASS: no touch-down unlock, pending resume retries, native PCM direct, media route");
})().catch(err=>{console.error(err);process.exitCode=1;});
