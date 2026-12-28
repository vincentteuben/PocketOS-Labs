const assert=require("node:assert/strict");
const http=require("node:http");
const fs=require("node:fs");
const path=require("node:path");
const { chromium,webkit }=require("playwright");

(async()=>{
    const root=path.resolve("build/gravitom/web");
    const prefix="/preview/gravitom-flow/gravitom/";
    const shim=fs.readFileSync("tools/fastlane/preview-storage.js","utf8").replace("__FASTLANE_PREFIX__",JSON.stringify("pocketos.preview.gravitom-flow."));
    const server=http.createServer((req,res)=>{
        if(!req.url.startsWith(prefix)){res.writeHead(404).end();return;}
        const name=req.url.slice(prefix.length).split("?")[0]||"index.html";
        if(!["index.html","engine.js","style.css","app.js","pcm-direct.js","arcade-controls.js"].includes(name)){
            res.writeHead(404).end();return;
        }
        res.setHeader("Content-Type",name.endsWith(".js")?"text/javascript":name.endsWith(".css")?"text/css":"text/html");
        if(name==="index.html"){
            const html=fs.readFileSync(path.join(root,name),"utf8");
            res.end(html.replace(/<head\b[^>]*>/i,m=>m+"<script>"+shim+"</script>"));
        }else fs.createReadStream(path.join(root,name)).pipe(res);
    });
    await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
    let browser;
    try{
        browser=await (process.env.BROWSER==="webkit"?webkit:chromium).launch({headless:true});
        const page=await browser.newPage({viewport:{width:1194,height:834}});
        const errors=[];page.on("pageerror",err=>errors.push(String(err)));
        await page.goto("http://127.0.0.1:"+server.address().port+prefix);
        const state=()=>page.evaluate(()=>gravitom.state());
        const wait=fn=>page.waitForFunction(fn,{},{timeout:90000});
        await wait(()=>window.gravitom?.state()?.home===0);await page.waitForTimeout(1000);
        const canvas=await page.locator("#screen").boundingBox();
        async function tap(x,y){
            await page.mouse.move(canvas.x+x*canvas.width/1280,canvas.y+y*canvas.height/720);
            await page.mouse.down();await page.waitForTimeout(170);await page.mouse.up();
            await page.waitForTimeout(350);
        }
        await wait(()=>gravitom.state().mode===1&&gravitom.state().camera>.99);
        const before=await state();
        await page.mouse.move(canvas.x+640*canvas.width/1280,canvas.y+350*canvas.height/720);
        await page.mouse.down();await page.waitForTimeout(200);
        await page.mouse.move(canvas.x+690*canvas.width/1280,canvas.y+325*canvas.height/720,{steps:5});
        await page.waitForTimeout(200);await page.mouse.up();
        await page.waitForFunction(b=>gravitom.state().yaw<b.yaw-.04&&gravitom.state().pitch<b.pitch-.02,before);
        await page.screenshot({path:"build/gravitom/"+(process.env.BROWSER||"chromium")+"-aim.png"});
        await tap(1145,680);
        await wait(()=>gravitom.state().mode===3&&gravitom.state().camera<.01);
        await wait(()=>gravitom.state().mode===4&&gravitom.state().resultCamera>.99);
        const result=await state();
        assert.ok(result.score>0&&result.hits>0&&result.best>=result.score&&result.camera<.01&&result.focusError<.01);
        await page.screenshot({path:"build/gravitom/"+(process.env.BROWSER||"chromium")+"-result.png"});
        await page.locator("#arcade-home").click();await wait(()=>gravitom.state().home===1);
        await page.locator("#arcade-home").click();await wait(()=>gravitom.state().home===0);
        assert.equal((await state()).score,result.score);
        await tap(1145,680);
        await wait(()=>gravitom.state().mode===5&&gravitom.state().camera>0&&gravitom.state().camera<1);
        assert.equal((await state()).score,result.score);
        await wait(()=>gravitom.state().mode===1&&gravitom.state().camera>.99&&gravitom.state().score===0);
        const retry=await state();
        assert.equal(retry.best,result.best);
        assert.ok(Math.abs(retry.yaw)<.001&&Math.abs(retry.pitch-.12)<.001);
        await page.reload();await wait(()=>window.gravitom?.state()?.home===0);await page.waitForTimeout(1000);
        assert.equal((await state()).best,result.best);
        await wait(()=>gravitom.state().mode===1&&gravitom.state().camera>.99);
        assert.deepEqual(errors,[]);
        console.log("GRAVITOM browser PocketOS/FENIX auto-AIM / drag both axes / impact / close-up / fly-back / HOME / persistent record PASS",process.env.BROWSER||"chromium");
    }finally{if(browser)await browser.close();server.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
