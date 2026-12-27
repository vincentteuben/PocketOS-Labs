"use strict";
const assert=require("node:assert/strict");
const path=require("node:path");
const http=require("node:http");
const fs=require("node:fs");
const playwright=require("playwright");
const root=path.resolve(__dirname,"../web");
const server=http.createServer((req,res)=>{
    const p=path.resolve(root,"."+decodeURIComponent(new URL(req.url,"http://localhost").pathname));
    if(!p.startsWith(root+path.sep)){res.writeHead(403).end();return;}
    const file=fs.existsSync(p)&&fs.statSync(p).isDirectory()?path.join(p,"index.html"):p;
    const types={".js":"application/javascript",".html":"text/html",".css":"text/css",".webmanifest":"application/manifest+json"};
    if(!fs.existsSync(file)){res.writeHead(404).end();return;}
    res.setHeader("Content-Type",types[path.extname(file)]||"application/octet-stream");res.end(fs.readFileSync(file));
});
(async()=>{
    await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
    const name=process.env.BROWSER||"chromium";
    const browser=await playwright[name].launch(process.env.CHROMIUM_PATH?{executablePath:process.env.CHROMIUM_PATH,args:["--no-sandbox"]}:{});
    try{
        const page=await browser.newPage({viewport:{width:1180,height:820},hasTouch:true});
        const errors=[];page.on("pageerror",e=>errors.push(e.message));
        await page.addInitScript(()=>{
            const C=globalThis.AudioWorkletNode;
            if(!C)return;
            globalThis.AudioWorkletNode=class extends C {
                constructor(ctx,...args){
                    super(ctx,...args);
                    const analyser=ctx.createAnalyser();
                    this.connect(analyser);
                    globalThis.riddimTest={analyser,ctx};
                }
            };
        });
        await page.goto("http://127.0.0.1:"+server.address().port+"/riddim/");
        assert.equal(await page.locator(".track").count(),4);
        assert.equal(await page.locator(".pad.on").count(),18);
        await page.getByRole("button",{name:"Play",exact:false}).first().click();
        await page.waitForFunction(()=>document.querySelector("#status").textContent.startsWith("Playing"));
        await page.waitForFunction(()=>document.querySelector(".playhead"));
        await page.waitForFunction(()=>{
            const a=globalThis.riddimTest?.analyser;if(!a)return false;
            const data=new Uint8Array(a.fftSize);a.getByteTimeDomainData(data);
            return data.some(v=>Math.abs(v-128)>3);
        });
        await page.getByRole("button",{name:"Open hi-hat",exact:true}).click();
        await page.locator("#param-cutoff").fill("850");
        assert.equal(await page.locator("#out-cutoff").textContent(),"850 Hz");
        await page.locator("#preset").selectOption("gm:81");
        assert.equal(await page.locator("#selected").textContent(),"Saw Lead");
        await page.locator("#add").click();
        assert.equal(await page.locator(".track").count(),5);
        await page.getByRole("button",{name:"Synth 5 step 1",exact:true}).click();
        await page.getByRole("button",{name:"Audition",exact:false}).click();
        assert.equal(await page.locator("#stop").isEnabled(),true);
        await page.waitForFunction(()=>document.querySelector(".playhead"));
        await page.getByRole("button",{name:"Stop",exact:false}).click();
        assert.equal(await page.locator(".playhead").count(),0);
        await page.setViewportSize({width:820,height:1180});
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        await page.screenshot({path:path.resolve(__dirname,"../build/riddim-portrait.png"),fullPage:true});
        assert.deepEqual(errors,[]);
        console.log("RIDDIM "+name+" PASS: actual AudioWorklet output, live selection, FM preset, add/step/audition during playback, stop, tablet layout");
    }finally{await browser.close();server.close();}
})().catch(err=>{console.error(err);server.close();process.exitCode=1;});
