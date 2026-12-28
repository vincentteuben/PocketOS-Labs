const assert = require("node:assert/strict");
const { chromium, webkit } = require("playwright");
const { createServer } = require("node:http");
const { stat } = require("node:fs/promises");
const { createReadStream } = require("node:fs");
const path = require("node:path");
const root = path.resolve("build/supertuxkart-driver/race-web");
const files=new Set(["index.html","game.data","assets.js","supertuxkart.js","supertuxkart.wasm","silk.js","shell.js"]);
(async()=>{
    const server=createServer(async(req,res)=>{
        const pathname=new URL(req.url,"http://127.0.0.1").pathname;
        const file=pathname==="/"?"index.html":pathname.slice(1);
        if(!files.has(file)){res.writeHead(404).end();return;}
        try{
            const p=path.join(root,file),s=await stat(p);
            const type=file.endsWith(".wasm")?"application/wasm":file.endsWith(".js")?"text/javascript":file.endsWith(".data")?"application/octet-stream":"text/html";
            res.writeHead(200,{"Content-Type":type,"Content-Length":s.size});createReadStream(p).pipe(res);
        }catch{res.writeHead(500).end();}
    });
    await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
    try {
        for(const [name,engine] of [["webkit",webkit],["chromium",chromium]]){
            const browser=await engine.launch({headless:true});
            const page=await browser.newPage({viewport:{width:1024,height:768},hasTouch:true,isMobile:true});
            const errors=[];
            const requested=new Set();
            page.on("request",r=>{
                const url=new URL(r.url());
                if(url.hostname==="127.0.0.1")requested.add(url.pathname+url.search);
            });
            const status=()=>page.locator('#status').textContent();
            const ensure=async()=>assert(!/^(Game failed|Unable to load|Startup failed|Silk unavailable):/.test(await status()),await status());
            page.on("console",m=>console.log(name,m.type(),m.text().slice(0,1000)));
            page.on("pageerror",e=>{errors.push(e.message);console.error(name,e);});
            try{
                await page.addInitScript(()=>{
                    window.gpuRequests=0;
                    window.stkFailed=()=>/^(Game failed|Unable to load|Startup failed|Silk unavailable):/.test(document.querySelector('#status')?.textContent||'');
                    for(const proto of [HTMLCanvasElement.prototype,globalThis.OffscreenCanvas?.prototype].filter(Boolean)){
                        const original=proto.getContext;
                        proto.getContext=function(type,...args){
                            if(/webgl|webgpu/i.test(type)){window.gpuRequests++;throw Error("GPU forbidden");}
                            return original.call(this,type,...args);
                        };
                    }
                });
                await page.goto("http://127.0.0.1:"+server.address().port,{timeout:120000});
                await page.waitForFunction(()=>window.stkFailed()||!document.querySelector("#start").disabled,{},{timeout:180000});
                await ensure();
                const selector=await page.locator("#quality").evaluate(el=>({color:getComputedStyle(el).color,
                    background:getComputedStyle(el).backgroundColor,release:document.documentElement.dataset.release}));
                assert.equal(selector.color,"rgb(21, 35, 44)");
                assert.equal(selector.background,"rgb(238, 243, 246)");
                assert(selector.release&&selector.release!=="__STK_RELEASE__");
                for(const file of ["silk.js","shell.js","game.data","supertuxkart.wasm","supertuxkart.js","assets.js"])
                    assert(requested.has("/"+file+"?v="+selector.release),"Unversioned resource: "+file);
                // Start in the original FAST profile, then switch without reloading.
                await page.selectOption("#quality","0");
                await page.tap("#start");
                await page.waitForFunction(()=>window.stkFailed()||Module.stkRaceProof?.active&&Module.stkRaceProof.track==="lighthouse"&&Module.fenixStats?.frames>5&&Module.fenixStats.triangles>100&&Module.fenixStats.profile===0,{},{timeout:180000});
                await ensure();
                const sample=()=>page.evaluate(()=>{
                    const c=Module.canvas, ctx=c.getContext("2d");
                    const data=ctx.getImageData(0,0,c.width,c.height).data;
                    const pixels=[];
                    // The middle of the framebuffer excludes the touch controls,
                    // DOM overlays and most of the HUD, and must contain a real scene.
                    for(let y=Math.floor(c.height*.2);y<c.height*.8;y+=8)
                        for(let x=Math.floor(c.width*.15);x<c.width*.85;x+=8){
                            const i=4*(y*c.width+x);pixels.push((data[i]<<16)|(data[i+1]<<8)|data[i+2]);
                        }
                    return {pixels,frames:Module.fenixStats.frames,now:performance.now()};
                });
                const priorImage=await sample();
                assert(new Set(priorImage.pixels).size>=24,"FENIX must render a varied race scene, not a black canvas/HUD");
                const proof=await page.evaluate(()=>({...Module.stkRaceProof}));
                assert.equal(proof.track,"lighthouse");
                // Touch-style control must move the only kart in the actual
                // original game's physics world, not just animate the canvas.
                await page.dispatchEvent("#accelerate","pointerdown",{pointerId:1,pointerType:"touch",isPrimary:true,buttons:1});
                try{
                    await page.waitForFunction(before=>{
                        const p=Module.stkRaceProof;
                        return p.active&&p.ticks>before.ticks&&Math.hypot(p.x-before.x,p.z-before.z)>1.5&&p.speed>0.5;
                    },proof,{timeout:60000});
                } finally {
                    await page.dispatchEvent("#accelerate","pointerup",{pointerId:1,pointerType:"touch",isPrimary:true,buttons:0});
                }
                const moved=await page.evaluate(()=>({...Module.stkRaceProof}));
                const nextImage=await sample();
                const changed=nextImage.pixels.filter((px,i)=>px!==priorImage.pixels[i]).length;
                assert(changed>=16,"The visible race scene must change when the kart moves");
                const measuredFPS=(nextImage.frames-priorImage.frames)*1000/Math.max(1,nextImage.now-priorImage.now);
                console.log(name,"FENIX visual proof",{colors:new Set(nextImage.pixels).size,changed,measuredFPS});
                await page.screenshot({path:"build/stk-"+name+"-fast-race.png"});
                await page.selectOption("#quality","1");
                await page.waitForFunction(()=>window.stkFailed()||
                    (Module.fenixStats?.profile===1&&Module.fenixStats.filtered>0&&Module.fenixStats.lit>0&&
                     Module.fenixStats.casters>0&&Module.fenixStats.receivers>0),{},{timeout:120000});
                await ensure();
                const qualityStats=await page.evaluate(()=>({...Module.fenixStats}));
                const qualityImage=await sample();
                assert(new Set(qualityImage.pixels).size>=24,"Quality race cannot be blank");
                assert.equal(qualityStats.renderer,"FENIX RGB565");
                console.log(name,"QUALITY real race",qualityStats);
                await page.screenshot({path:"build/stk-"+name+"-quality-race.png"});
                // The optional AA path must actually execute on a frame.
                await page.selectOption("#quality","2");
                await page.waitForFunction(()=>window.stkFailed()||
                    (Module.fenixStats?.profile===2&&Module.fenixStats.aa===1),{},{timeout:120000});
                await ensure();
                await page.screenshot({path:"build/stk-"+name+"-aa-race.png"});
                console.log(name,"QUALITY + AA",await page.evaluate(()=>Module.fenixStats));
                // Keep QUALITY when going HOME; resume same world and profile.
                await page.selectOption("#quality","1");
                await page.waitForFunction(()=>Module.fenixStats?.profile===1,{},{timeout:60000});
                await page.screenshot({path:"build/stk-"+name+"-race.png"});
                await page.tap("#home");
                await page.waitForFunction(()=>window.stkFailed()||window.stkSilk.visible&&window.stkSilk.mode===1,{},{timeout:60000});
                await ensure();
                // Require visible, non-blank pixels from the real launcher.
                await page.waitForFunction(()=>{
                    const c=document.querySelector("#silk-screen"),d=c.getContext("2d").getImageData(0,0,c.width,c.height).data;
                    const colors=new Set();
                    for(let i=0;i<d.length;i+=64)colors.add((d[i]<<16)|(d[i+1]<<8)|d[i+2]);
                    return window.stkFailed()||colors.size>20;
                },{},{timeout:20000});
                await ensure();
                const paused=await page.evaluate(()=>({ticks:Module.stkRaceProof.ticks,frames:Module.fenixStats.frames}));
                await page.waitForTimeout(1200);
                assert.deepEqual(await page.evaluate(()=>({ticks:Module.stkRaceProof.ticks,frames:Module.fenixStats.frames})),paused);
                await page.screenshot({path:"build/stk-"+name+"-silk.png"});
                const tile=await page.evaluate(()=>{const t=window.stkSilk.tile,r=document.querySelector("#silk-screen").getBoundingClientRect();return [r.left+t[0]*r.width/640,r.top+t[1]*r.height/480]});
                await page.touchscreen.tap(...tile);
                await page.waitForFunction(old=>window.stkFailed()||!window.stkSilk.visible&&Module.stkRaceProof.ticks>old.ticks&&Module.fenixStats.frames>old.frames,paused,{timeout:60000});
                await ensure();
                assert.equal(await page.evaluate(()=>Module.fenixStats.profile),1);
                // Returning to FAST must not restart the session.
                const beforeFast=await page.evaluate(()=>({...Module.stkRaceProof}));
                await page.selectOption("#quality","0");
                await page.waitForFunction(old=>Module.fenixStats?.profile===0&&Module.stkRaceProof.ticks>old,beforeFast.ticks,{timeout:60000});
                assert.equal(await page.evaluate(()=>window.gpuRequests),0);
                assert.deepEqual(errors,[]);
                console.log("PASS real STK race, FAST/QUALITY/AA toggle, touch displacement, genuine Silk HOME/resume, zero GPU contexts",{name,proof,moved,paused,stats:await page.evaluate(()=>Module.fenixStats)});
            }catch(e){
                console.error(name,"acceptance failed",await status().catch(()=>""),errors);
                await page.screenshot({path:"build/stk-"+name+"-failure.png"}).catch(()=>{});
                throw e;
            }finally{await browser.close();}
        }
    }finally{server.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
