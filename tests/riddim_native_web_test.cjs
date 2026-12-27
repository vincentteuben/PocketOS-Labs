"use strict";
const assert = require("node:assert/strict");
const path = require("node:path");
const http = require("node:http");
const fs = require("node:fs");
const {webkit} = require("playwright");
const root = path.resolve(__dirname, "../build/riddim/web");
const server = http.createServer((req,res)=>{
    const pathname = new URL(req.url,"http://localhost").pathname;
    const file = path.resolve(root, "." + (pathname === "/" ? "/index.html" : pathname));
    if(!file.startsWith(root+path.sep) || !fs.existsSync(file)){res.writeHead(404).end();return;}
    const types={".js":"application/javascript",".html":"text/html",".css":"text/css",".webmanifest":"application/manifest+json"};
    res.setHeader("Content-Type",types[path.extname(file)]||"application/octet-stream");res.end(fs.readFileSync(file));
});

(async()=>{
    await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
    const browser=await webkit.launch();
    try {
        const page=await browser.newPage({viewport:{width:1180,height:820},hasTouch:true});
        const errors=[];page.on("pageerror",e=>errors.push(e.message));
        await page.addInitScript(()=>{
            // Observe the mixed signal at the actual output bus. This works
            // for scheduled buffers as well as pull-based AudioWorklet.
            const AC=globalThis.AudioContext||globalThis.webkitAudioContext;
            const original=AC.prototype.createGain;
            AC.prototype.createGain=function(...args){
                const bus=original.apply(this,args);
                const analyser=this.createAnalyser();
                bus.connect(analyser);
                globalThis.nativeTest={analyser,ctx:this};
                return bus;
            };
        });
        await page.goto("http://127.0.0.1:"+server.address().port+"/");
        const read = ()=>page.evaluate(()=>riddimNative.state());
        await page.waitForFunction(()=>riddimNative.state()?.ready,{},{timeout:20000});
        await page.waitForTimeout(1000);
        const point=async(x,y)=>{
            const r=await page.locator("#screen").boundingBox();
            return {x:r.x+x*r.width/960,y:r.y+y*r.height/540};
        };
        const tap=async(x,y)=>{
            const p=await point(x,y);
            await page.mouse.move(p.x,p.y);await page.mouse.down();await page.waitForTimeout(80);
            await page.mouse.up();await page.waitForTimeout(190);
        };
        assert.equal((await read()).tracks,4);
        assert.equal((await read()).view,3);
        assert.deepEqual(await page.evaluate(()=>[0,1,2,3].map(i=>riddimNative.steps(i))),[0x1111,0x0101,0x4444,0xffff]);
        const screenshot=async(name)=>page.locator("#screen").screenshot({path:path.resolve(__dirname,"../build/"+name)});
        const light=await screenshot("riddim-native-light.png");
        // The first real tablet tap must unlock on release, not mouse-down.
        const theme=await point(865,30);
        await page.touchscreen.tap(theme.x,theme.y);
        await page.waitForFunction(()=>riddimNative.state()?.audioState==="running" && riddimNative.state()?.driver==="buffer" && riddimNative.state()?.blocks>0,{},{timeout:20000});
        assert.equal((await read()).driver,"buffer");
        await page.waitForTimeout(850);
        const dark=await screenshot("riddim-native-dark.png");
        assert.notDeepEqual(light,dark);
        await tap(365,30);
        await page.waitForFunction(()=>riddimNative.state()?.playing && riddimNative.state()?.blocks>4 && riddimNative.state()?.nativePeak>.003);
        await page.waitForFunction(()=>{
            const a=globalThis.nativeTest?.analyser;
            if(!a)return false;
            const data=new Uint8Array(a.fftSize);a.getByteTimeDomainData(data);
            return data.some(v=>Math.abs(v-128)>3);
        });
        const beforeRetry=(await read()).blocks;
        await page.locator("#audio").click();
        await page.waitForFunction(n=>riddimNative.state()?.blocks>n,beforeRetry);
        assert((await read()).playing);
        await tap(253,263);
        assert.equal(await page.evaluate(()=>riddimNative.steps(1)),0x0103);
        await tap(580,76);
        assert.equal((await read()).selected,2);
        await tap(493,510);
        assert.equal((await read()).view,0);
        assert((await read()).playing);
        await screenshot("riddim-native-synth.png");
        const before=await page.evaluate(()=>riddimNative.value(2,15));
        const from=await point(774,280),to=await point(744,280);
        await page.mouse.move(from.x,from.y);await page.mouse.down();await page.waitForTimeout(90);
        for(let i=1;i<=6;i++){
            await page.mouse.move(from.x+(to.x-from.x)*i/6,from.y);
            await page.waitForTimeout(35);
        }
        await page.mouse.up();await page.waitForTimeout(200);
        assert((await page.evaluate(()=>riddimNative.value(2,15)))<before);
        assert((await read()).playing);
        await tap(110,510);
        assert.equal((await read()).view,2);
        await tap(700,212);
        assert.equal(await page.evaluate(()=>riddimNative.preset(2)),1);
        assert((await read()).playing);
        await tap(350,510);await tap(510,451);
        assert.equal((await read()).tracks,5);
        assert((await read()).playing);
        await tap(493,510);
        assert.equal((await read()).view,3);
        assert.equal(await page.evaluate(()=>riddimNative.steps(1)),0x0103);
        assert((await read()).playing);
        await tap(365,30);
        assert(!(await read()).playing);
        await page.setViewportSize({width:820,height:1180});
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        assert.deepEqual(errors,[]);
        console.log("RIDDIM tablet WebKit PASS: touch-release, native PCM signal, live edits, themes and portrait");
        await page.close();
        const desktop=await browser.newPage({viewport:{width:1180,height:820}});
        const desktopErrors=[];desktop.on("pageerror",e=>desktopErrors.push(e.message));
        await desktop.addInitScript(()=>{
            const AC=globalThis.AudioContext||globalThis.webkitAudioContext;
            const original=AC.prototype.createGain;
            AC.prototype.createGain=function(...args){
                const bus=original.apply(this,args);
                const analyser=this.createAnalyser();
                bus.connect(analyser);
                globalThis.nativeTest={analyser,ctx:this};
                return bus;
            };
        });
        await desktop.goto("http://127.0.0.1:"+server.address().port+"/");
        await desktop.waitForFunction(()=>riddimNative.state()?.ready);
        await desktop.waitForTimeout(1000);
        // Verify the visible recovery button, then the native PLAY control.
        await desktop.locator("#audio").click();
        await desktop.waitForFunction(()=>riddimNative.state()?.audioState==="running" && riddimNative.state()?.driver==="buffer" && riddimNative.state()?.blocks>0);
        const box=await desktop.locator("#screen").boundingBox();
        await desktop.mouse.move(box.x+365*box.width/960,box.y+30*box.height/540);
        await desktop.mouse.down();await desktop.waitForTimeout(80);await desktop.mouse.up();
        await desktop.waitForFunction(()=>riddimNative.state()?.playing && riddimNative.state()?.nativePeak>.003);
        await desktop.waitForFunction(()=>{
            const a=globalThis.nativeTest?.analyser;
            if(!a)return false;
            const data=new Uint8Array(a.fftSize);a.getByteTimeDomainData(data);
            return data.some(v=>Math.abs(v-128)>3);
        });
        assert.deepEqual(desktopErrors,[]);
        await desktop.close();
        console.log("RIDDIM native WebKit PASS: tablet and desktop scheduled PCM, real output bus signal, native touch edits and retry");
    }finally{await browser.close();server.close();}
})().catch(err=>{console.error(err);server.close();process.exitCode=1;});
