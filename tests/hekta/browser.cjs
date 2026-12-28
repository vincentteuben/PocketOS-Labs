// Browser host acceptance. The model and renderer are native WASM, not JS.
const assert=require("node:assert/strict");
const http=require("node:http");
const fs=require("node:fs");
const path=require("node:path");
const { chromium, webkit }=require("playwright");

(async()=>{
    const root=path.resolve("build/hekta/web");
    const server=http.createServer((req,res)=>{
        const name=req.url==="/"?"index.html":req.url.slice(1).split("?")[0];
        if(!["index.html","engine.js","style.css","app.js"].includes(name)){
            res.writeHead(404).end();return;
        }
        res.setHeader("Content-Type",name.endsWith(".js")?"text/javascript":name.endsWith(".css")?"text/css":"text/html");
        fs.createReadStream(path.join(root,name)).pipe(res);
    });
    await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
    let browser;
    try {
        browser=await (process.env.BROWSER==="webkit"?webkit:chromium).launch({headless:true});
        const page=await browser.newPage({viewport:{width:1380,height:940},acceptDownloads:true});
        const errors=[];
        page.on("pageerror",error=>errors.push(String(error)));
        await page.goto("http://127.0.0.1:"+server.address().port);
        await page.waitForFunction(()=>window.hekta?.frames>0,{},{timeout:60000});
        await page.waitForTimeout(7400);
        const box=await page.locator("#screen").boundingBox();
        async function tap(x,y){
            await page.mouse.move(box.x+x*box.width/1280,box.y+y*box.height/800);
            await page.mouse.down();await page.waitForTimeout(150);await page.mouse.up();
            await page.waitForTimeout(400);
        }
        async function drag(x,y,dx,dy){
            await page.mouse.move(box.x+x*box.width/1280,box.y+y*box.height/800);
            await page.mouse.down();await page.waitForTimeout(170);
            await page.mouse.move(box.x+(x+dx)*box.width/1280,box.y+(y+dy)*box.height/800,{steps:4});
            await page.waitForTimeout(170);await page.mouse.up();await page.waitForTimeout(400);
        }
        const snapshot=()=>page.evaluate(()=>({stage:hekta.stage,pitch:hekta.pitch,yaw:hekta.yaw,side:hekta.side,depth:hekta.depth,material:hekta.material,texture:hekta.texture,frames:hekta.frames}));
        await tap(160,160);
        await page.screenshot({path:"build/hekta/"+(process.env.BROWSER||"chromium")+"-sketch.png"});
        await tap(394,89);
        assert.equal((await snapshot()).stage,1);
        await tap(1138,682);
        assert.equal((await snapshot()).stage,2);
        await tap(504,89);
        assert.equal((await snapshot()).stage,3);
        const origin=await snapshot();
        await drag(620,400,60,0);
        const right=await snapshot();
        assert.ok(right.yaw<origin.yaw&&right.pitch===origin.pitch);
        await drag(620,400,-60,0);
        const left=await snapshot();
        assert.ok(left.yaw>right.yaw&&left.pitch===origin.pitch);
        await drag(620,400,0,60);
        const down=await snapshot();
        assert.ok(down.pitch<origin.pitch&&down.yaw===left.yaw);
        await drag(620,400,0,-60);
        const up=await snapshot();
        assert.ok(up.pitch>down.pitch&&up.yaw===left.yaw);
        assert.equal(up.stage,3);
        await tap(944,89); // Fit restores the original orbit.
        const fitted=await snapshot();
        assert.equal(fitted.yaw,origin.yaw);
        assert.equal(fitted.pitch,origin.pitch);
        await tap(1138,682);
        const solid=await snapshot();
        assert.equal(solid.material,0);
        assert.ok(solid.texture>=64);
        await page.screenshot({path:"build/hekta/"+(process.env.BROWSER||"chromium")+"-crown.png"});
        await tap(1054,89);
        assert.ok((await snapshot()).texture>=solid.texture);
        const downloading=page.waitForEvent("download");
        await page.locator("#save").click();
        const download=await downloading;
        assert.equal(download.suggestedFilename(),"Crown-cube.hekta");
        assert.ok(fs.readFileSync(await download.path(),"utf8").startsWith("HEKTA 1\n"));
        await page.waitForTimeout(1500);
        const frames=(await snapshot()).frames;
        await page.locator("#file").setInputFiles({name:"resize.hekta",mimeType:"text/plain",buffer:Buffer.from("HEKTA 1\n1 1 1 60 40 0 0\n1 1 40 0\n")});
        await page.waitForFunction(old=>hekta.side===60&&hekta.depth===60&&hekta.frames>old,frames);
        assert.equal((await snapshot()).material,0);
        await tap(1210,31);await page.waitForTimeout(1000);
        await tap(160,160);assert.equal((await snapshot()).side,60);
        assert.deepEqual(errors,[]);
        console.log("HEKTA WASM "+(process.env.BROWSER||"chromium")+" PASS");
    }finally{
        if(browser) await browser.close();
        server.close();
    }
})().catch(error=>{console.error(error);process.exitCode=1;});
