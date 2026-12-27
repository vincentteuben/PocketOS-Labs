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

// User-owned test PCM; no external assets, no microphone permission required.
function monoWav() {
    const n=400,b=Buffer.alloc(44+n*2);
    b.write("RIFF",0);b.writeUInt32LE(b.length-8,4);b.write("WAVEfmt ",8);
    b.writeUInt32LE(16,16);b.writeUInt16LE(1,20);b.writeUInt16LE(1,22);
    b.writeUInt32LE(16000,24);b.writeUInt32LE(32000,28);b.writeUInt16LE(2,32);b.writeUInt16LE(16,34);
    b.write("data",36);b.writeUInt32LE(n*2,40);
    for(let i=0;i<n;i++)b.writeInt16LE(i%32<16?800:-800,44+i*2);
    return b;
}
const legacy=Buffer.from([...fs.readFileSync(path.join(__dirname,"fixtures/riddim_v2_project_v1.h"),"utf8")
    .matchAll(/0x([0-9a-f]{2})/g)].map(m=>Number.parseInt(m[1],16)));

(async()=>{
    await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
    const browser=await webkit.launch();
    try {
        const page=await browser.newPage({viewport:{width:1180,height:820},hasTouch:true,acceptDownloads:true});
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
        assert.equal((await read()).tracks,9);
        assert.equal((await read()).view,7);
        assert.equal((await read()).bpm,84);
        assert.equal((await read()).patterns,5);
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
        const workspace=async(x,y,id)=>{
            if((await read()).view!==1)await tap(350,510);
            await page.waitForFunction(()=>riddimNative.state()?.view===1);
            await tap(x,y);
            await page.waitForFunction(v=>riddimNative.state()?.view===v,id);
        };
        // Save all five factory projects independently via native touch.
        for(let n=0;n<5;n++){
            await workspace(596,332,8);
            await tap(169+n%3*309,199+Math.floor(n/3)*44);
            await page.waitForFunction(i=>riddimNative.state()?.view===7&&riddimNative.state()?.projectSlot===i,n);
            assert.equal((await read()).bpm,[84,124,150,155,200][n]);
            assert(!(await read()).playing);
            await workspace(596,332,8);
            await tap(245,402);
            const key=n?"pocketos.riddim-studio.project.slot"+(n+1)+".v1":"pocketos.riddim-studio.project.v1";
            await page.waitForFunction(k=>!!localStorage.getItem(k),key);
        }
        await tap(259,331);await tap(712,402);
        assert.equal((await read()).bpm,84);
        await screenshot("riddim-native-factory.png");
        // Preserve the full previous V2 test using the bonus groove.
        await tap(787,243);
        await page.waitForFunction(()=>riddimNative.state()?.view===3&&riddimNative.state()?.tracks===4);
        await workspace(596,332,8);
        await tap(259,331);await tap(493,510);
        assert.equal((await read()).view,3);
        assert.deepEqual(await page.evaluate(()=>[0,1,2,3].map(i=>riddimNative.steps(i))),[0x1111,0x0101,0x4444,0xffff]);
        await tap(365,30);
        await page.waitForFunction(()=>riddimNative.state()?.playing && riddimNative.state()?.nativePeak>.003);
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
        await workspace(130,332,6); // Mixer while playback continues.
        assert((await read()).playing);
        await screenshot("riddim-native-mixer.png");
        await tap(365,30);
        assert(!(await read()).playing);
        await workspace(829,230,5);
        await screenshot("riddim-native-keys.png");
        await workspace(363,332,7);
        await screenshot("riddim-native-arrangement.png");
        await workspace(596,332,8);
        await screenshot("riddim-native-project.png");
        const rev=(await read()).projectRevision;
        await tap(245,402); // Native SAVE PROJECT -> local browser file slot.
        await page.waitForFunction(r=>riddimNative.state()?.projectBytes>100&&riddimNative.state().projectRevision>r,rev);
        const projectKey="pocketos.riddim-studio.project.v1";
        const sampleKey="pocketos.riddim-studio.sample.v1";
        await page.waitForFunction(k=>!!localStorage.getItem(k),projectKey);
        const saved=Buffer.from(await page.evaluate(k=>localStorage.getItem(k),projectKey),"base64");
        assert.equal(saved.toString("ascii",0,4),"RV2P");
        assert.equal(saved.readUInt16LE(4),2); // extended Live synth payload

        // The WebKit file bridge imports and exports actual device bytes.
        await page.locator("#deviceTools summary").click();
        const exportProject=page.waitForEvent("download");
        // A genuine touch on the persistent anchor is the user's activation;
        // the handler sets the Blob URL synchronously before default navigation.
        await page.locator("#exportProject").tap();
        const exported=await exportProject;
        assert.equal(exported.suggestedFilename(),"riddim-v2.project");
        assert.deepEqual(fs.readFileSync(await exported.path()),saved);
        const wav=monoWav();
        await page.locator("#sampleFile").setInputFiles({name:"input.wav",mimeType:"audio/wav",buffer:wav});
        await page.waitForFunction(n=>riddimNative.state()?.sampleBytes===n,wav.length);
        assert.deepEqual(Buffer.from(await page.evaluate(k=>localStorage.getItem(k),sampleKey),"base64"),wav);
        const sampleRev=(await read()).sampleRevision;
        await page.locator("#sampleFile").setInputFiles({name:"wrong.txt",mimeType:"text/plain",buffer:Buffer.from("invalid")});
        await page.waitForFunction(()=>document.getElementById("deviceStatus").textContent.includes("Choose PCM16"));
        assert.equal((await read()).sampleRevision,sampleRev);
        await page.locator("#deviceTools summary").click();
        await workspace(596,230,4);
        await tap(363,206); // native LOAD WAV
        await tap(820,206); // normalize
        await tap(771,443); // select sample
        await screenshot("riddim-native-sampler.png");
        await page.waitForFunction(()=>riddimNative.state()?.nativePeak<.003);
        await tap(830,510); // sample audition through same PCM16 path
        await page.waitForFunction(()=>riddimNative.state()?.nativePeak>.003);

        // Load a real legacy project, reload the browser and open it again
        // from restored local storage (the default song itself stays intact).
        await page.locator("#deviceTools summary").click();
        await page.locator("#projectFile").setInputFiles({name:"original-v2.project",mimeType:"application/octet-stream",buffer:legacy});
        await page.waitForFunction(n=>riddimNative.state()?.projectBytes===n,legacy.length);
        assert.deepEqual(Buffer.from(await page.evaluate(k=>localStorage.getItem(k),projectKey),"base64"),legacy);
        await page.locator("#deviceTools summary").click();
        await workspace(596,332,8);
        await tap(712,402);
        await page.waitForFunction(()=>riddimNative.state()?.tracks===3);
        await page.reload();
        await page.waitForFunction(()=>riddimNative.state()?.ready,{},{timeout:20000});
        await page.waitForTimeout(1000);
        assert.equal((await read()).tracks,9);
        assert.equal((await read()).bpm,84);
        assert.equal((await read()).projectBytes,legacy.length);
        assert(await page.evaluate(()=>!!localStorage.getItem("pocketos.riddim-studio.project.slot5.v1")));
        assert.equal((await read()).sampleBytes,wav.length);
        await workspace(596,332,8);
        await tap(712,402);
        await page.waitForFunction(()=>riddimNative.state()?.tracks===3);
        await page.setViewportSize({width:820,height:1180});
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        assert.deepEqual(errors,[]);
        console.log("RIDDIM tablet WebKit PASS: touch-release, native PCM, live edits, V2 workspaces, project/WAV import-export, legacy reload and portrait");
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
