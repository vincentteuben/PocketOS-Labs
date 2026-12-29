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
        await page.waitForFunction(()=>hekta.studio===1);
        const tool=i=>tap(8+i*97+45,89);
        await tool(1);await tap(340,200);
        await tool(2);await drag(400,240,120,0);
        await tool(3);await drag(400,280,120,0);
        await tool(4);await drag(300,330,160,120);
        await tool(5);await drag(550,300,140,140);
        await tool(6);await drag(760,300,140,110);
        await tool(7);await drag(880,490,60,30);
        await tool(8);await tap(330,510);await tap(450,510);await tap(450,650);await tap(330,650);await tool(9);
        assert.equal(await page.evaluate(()=>hekta.sketches),8);
        await page.screenshot({path:"build/hekta/"+(process.env.BROWSER||"chromium")+"-studio-sketch.png"});
        await tap(1138,486);assert.equal(await page.evaluate(()=>hekta.bodies),1);
        assert.equal(await page.evaluate(()=>hekta.studioMode),1);
        await tap(1142,299);assert.equal(await page.evaluate(()=>hekta.studioFinish),1);
        await tap(1230,299);assert.equal(await page.evaluate(()=>hekta.studioFinish),2);
        await tap(1075,615);assert.equal(await page.evaluate(()=>hekta.studioMaterial),6);
        await tap(631,31);
        await page.screenshot({path:"build/hekta/"+(process.env.BROWSER||"chromium")+"-gallery.png"});
        await tap(1180,31);
        assert.equal(await page.evaluate(()=>hekta.bodies),1);
        // Verify every gallery entry through the real PocketGUI surface.
        const counts=[32,1,6,10,20,10,8,10,21,8,16];
        for(let i=1;i<counts.length;++i){
            await tap(631,31);
            await tap(16+(i%4)*312+150,72+Math.floor(i/4)*230+90);
            await page.waitForFunction(n=>hekta.bodies===n&&hekta.studioTriangles>0,counts[i]);
        }
        await tap(631,31);await tap(166,162);
        await page.waitForFunction(()=>hekta.sketches===32&&hekta.bodies===32&&hekta.studioTriangles>2000,{},{timeout:30000});
        await page.screenshot({path:"build/hekta/"+(process.env.BROWSER||"chromium")+"-studio-dummy.png"});
        const studioDownloading=page.waitForEvent("download");
        await page.locator("#save").click();
        const studioDownload=await studioDownloading;
        assert.equal(studioDownload.suggestedFilename(),"HEKTA-project.hekta");
        const studioBytes=fs.readFileSync(await studioDownload.path());
        assert.ok(studioBytes.toString().startsWith("HEKTA 2\n32 32\n"));
        await page.locator("#file").setInputFiles({name:"dummy.hekta",mimeType:"text/plain",buffer:studioBytes});
        await page.waitForFunction(()=>hekta.bodies===32&&hekta.studioTriangles>2000);
        await tap(744,31);
        await page.waitForFunction(()=>hekta.studio===0);
        console.log("HEKTA STUDIO WASM sketch, finish, palette, 11 gallery examples, 32 editable dummy solids and file PASS");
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
