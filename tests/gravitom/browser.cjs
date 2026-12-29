const assert=require("node:assert/strict");
const http=require("node:http");
const fs=require("node:fs");
const path=require("node:path");
const { chromium,webkit }=require("playwright");

(async()=>{
    const root=path.resolve("build/gravitom/web");
    const prefix="/preview/gravitom-arcade-finale/gravitom/";
    const shim=fs.readFileSync("tools/fastlane/preview-storage.js","utf8").replace("__FASTLANE_PREFIX__",JSON.stringify("pocketos.preview.gravitom-arcade-finale."));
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
        const rect=()=>page.evaluate(()=>{
            const r=document.getElementById("screen").getBoundingClientRect();
            return {x:r.x,y:r.y,width:r.width,height:r.height};
        });
        const canvas=await rect();assert.ok(canvas.width>0&&canvas.height>0);
        async function tap(x,y,settle=350){
            const box=await rect();
            await page.mouse.move(box.x+x*box.width/1280,box.y+y*box.height/720);
            await page.mouse.down();await page.waitForTimeout(170);await page.mouse.up();
            await page.waitForTimeout(settle);
        }
        async function animated(){
            const before=await state();
            const image=()=>page.evaluate(()=>{
                const ctx=document.querySelector("#screen").getContext("2d");
                const {data}=ctx.getImageData(0,140,1280,490);
                // Subsample RGB565-derived pixels (avoid a megabyte transport).
                return Array.from({length:Math.floor(data.length/64)},(_,i)=>
                    data[i*64]*65536+data[i*64+1]*256+data[i*64+2]);
            });
            const a=await image();
            await page.waitForTimeout(1000);
            const b=await image();
            const after=await state();
            assert.ok(b.filter((v,i)=>v!==a[i]).length>70,"arena pixels animate at rest");
            assert.equal(after.mode,before.mode);assert.equal(after.ticks,before.ticks);
            assert.equal(after.score,before.score);assert.equal(after.force,before.force);
        }
        await wait(()=>gravitom.state().mode===0&&gravitom.state().camera<.01);
        await tap(70,680);await tap(225,680);await tap(318,680);
        assert.equal((await state()).mode,0);
        assert.equal((await state()).force,100);
        await animated();await tap(1210,31);await animated();
        await wait(()=>gravitom.state().audio==="running");
        await page.screenshot({path:"build/gravitom/"+(process.env.BROWSER||"chromium")+"-overview.png"});
        async function orbitDrag(x,y,dx,dy){
            await page.mouse.move(canvas.x+x*canvas.width/1280,canvas.y+y*canvas.height/720);
            await page.mouse.down();await page.waitForTimeout(170);
            await page.mouse.move(canvas.x+(x+dx)*canvas.width/1280,canvas.y+(y+dy)*canvas.height/720,{steps:5});
            await page.waitForTimeout(200);await page.mouse.up();await page.waitForTimeout(200);
        }
        await orbitDrag(640,350,190,50);
        await wait(()=>gravitom.state().overviewYaw>1&&gravitom.state().overviewTilt>.15);
        await orbitDrag(640,350,0,-35);
        const orbit=await state();
        assert.ok(orbit.overviewTilt<.1&&orbit.mode===0&&orbit.home===0&&orbit.yaw===0&&orbit.ticks===0);
        const aiming=page.waitForFunction(()=>gravitom.state().mode===1&&gravitom.state().camera>0&&gravitom.state().camera<.99,{},{timeout:10000});
        await tap(1145,680,0);await aiming;
        await wait(()=>gravitom.state().mode===1&&gravitom.state().aimPhase===1);
        await animated();
        await wait(()=>gravitom.state().aimPhase===1);
        // Nine projected impact markers in the 1280x720 native viewport.
        const markers=[[640,186],[640,226],[640,301],[571,293],[709,293],[606,435],[674,434],[606,509],[673,509]];
        for(let i=0;i<markers.length;i++){
            await tap(...markers[i]);
            const s=await state();assert.equal(s.target,i);assert.equal(s.aimPhase,1);assert.equal(s.ticks,0);
        }
        await tap(...markers[0]);
        await page.screenshot({path:"build/gravitom/"+(process.env.BROWSER||"chromium")+"-target.png"});
        await tap(1145,680);await wait(()=>gravitom.state().aimPhase===2);
        const before=await state();
        assert.equal(before.mode,1);assert.equal(before.target,0);
        await tap(318,680);assert.equal((await state()).force,10);
        await tap(954,680);assert.equal((await state()).force,100);
        // Drag the native slider through the browser's real pointer path.
        const sy=canvas.y+680*canvas.height/720;
        await page.mouse.move(canvas.x+500*canvas.width/1280,sy);
        await page.mouse.down();await page.waitForTimeout(170);
        await page.mouse.move(canvas.x+778*canvas.width/1280,sy,{steps:5});
        await page.waitForTimeout(170);await page.mouse.up();
        await wait(()=>gravitom.state().force>=74&&gravitom.state().force<=76);
        const tuned=await state();
        assert.equal(tuned.mode,1);assert.equal(tuned.target,0);assert.equal(tuned.yaw,before.yaw);assert.equal(tuned.pitch,before.pitch);
        await page.mouse.move(canvas.x+640*canvas.width/1280,canvas.y+350*canvas.height/720);
        await page.mouse.down();await page.waitForTimeout(200);
        await page.mouse.move(canvas.x+690*canvas.width/1280,canvas.y+325*canvas.height/720,{steps:5});
        await page.waitForTimeout(200);await page.mouse.up();
        await page.waitForFunction(b=>gravitom.state().yaw<b.yaw-.04&&gravitom.state().pitch<b.pitch-.02,before);
        await page.screenshot({path:"build/gravitom/"+(process.env.BROWSER||"chromium")+"-aim.png"});
        await tap(1145,680);
        await wait(()=>gravitom.state().mode===3&&gravitom.state().camera<.01);
        console.log("overview, AIM flight, slider, arrow drag, launch PASS",process.env.BROWSER||"chromium");
        await wait(()=>gravitom.state().mode===4&&gravitom.state().resultCamera>.99);
        await animated();
        const result=await state();
        assert.ok(result.score>0&&result.hits>0&&result.best>=result.score&&result.camera<.01&&result.focusError<.01&&result.stairHits>0&&result.stairSteps>0&&result.groundScore<=120);
        await page.screenshot({path:"build/gravitom/"+(process.env.BROWSER||"chromium")+"-result.png"});
        console.log("close-up PASS",JSON.stringify(result));
        await tap(225,680);await tap(318,680);assert.equal((await state()).mode,4);assert.equal((await state()).force,tuned.force);
        await page.locator("#arcade-home").click();await wait(()=>gravitom.state().home===1);
        await page.locator("#arcade-home").click();await wait(()=>gravitom.state().home===0&&gravitom.state().ready);
        // Silk switches the logical app before completing its visual transition.
        // Match a real player's wait for the resumed screen, then watch flight
        // from before the click so the transient state cannot be missed.
        await page.waitForTimeout(1000);
        assert.equal((await state()).score,result.score);
        const flying=page.waitForFunction(()=>{
            const s=gravitom.state();
            return s.mode===5&&s.camera>0&&s.camera<1?s:false;
        },{},{timeout:10000});
        await tap(1145,680,0);
        const inFlight=await (await flying).jsonValue();
        assert.equal(inFlight.score,result.score);
        await wait(()=>gravitom.state().mode===0&&gravitom.state().camera<.01&&gravitom.state().score===0);
        await page.waitForTimeout(1200);
        assert.equal((await state()).mode,0);
        await animated();
        const retry=await state();
        console.log("return to stable overview PASS",JSON.stringify(retry));
        assert.equal(retry.overviewYaw,orbit.overviewYaw);assert.equal(retry.overviewTilt,orbit.overviewTilt);
        assert.equal(retry.best,result.best);assert.equal(retry.force,tuned.force);
        assert.ok(Math.abs(retry.yaw)<.001&&Math.abs(retry.pitch-.12)<.001);
        await tap(1145,680);
        await wait(()=>gravitom.state().mode===1&&gravitom.state().aimPhase===1);
        assert.equal((await state()).ticks,0);
        assert.equal((await state()).aimPhase,1);assert.equal((await state()).target,2);
        await page.reload();await wait(()=>window.gravitom?.state()?.home===0);await page.waitForTimeout(1000);
        assert.equal((await state()).best,result.best);assert.equal((await state()).force,100);
        assert.equal((await state()).overviewYaw,0); assert.equal((await state()).overviewTilt,0);
        await wait(()=>gravitom.state().mode===0&&gravitom.state().camera<.01);
        assert.equal((await state()).replayScore,result.score);
        await wait(()=>gravitom.state().replaying&&gravitom.state().mode===3);
        await wait(()=>gravitom.state().replaying&&gravitom.state().mode===4);
        const replay=await state();
        assert.equal(replay.score,result.score);assert.equal(replay.ticks,result.ticks);assert.equal(replay.celebrations,0);
        const press=async(key,hold=140)=>{
            await page.keyboard.down(key);await page.waitForTimeout(hold);
            await page.keyboard.up(key);await page.waitForTimeout(180);
        };
        await press("Enter");
        await wait(()=>!gravitom.state().replaying&&gravitom.state().mode===0);
        await press("ArrowRight",300);
        assert.ok((await state()).overviewYaw>.1);
        await press("Enter");await wait(()=>gravitom.state().aimPhase===1);
        await press("ArrowRight");
        assert.ok((await state()).target!==2);
        await press("Enter");await wait(()=>gravitom.state().aimPhase===2);
        await press("ArrowRight",300);await press("ArrowUp",300);await press("Minus",300);
        const keyboard=await state();assert.ok(keyboard.yaw<0&&keyboard.pitch<.12&&keyboard.force<100);
        await press("Enter");await wait(()=>gravitom.state().mode===4);
        await press("Enter");await wait(()=>gravitom.state().mode===0);
        assert.deepEqual(errors,[]);
        console.log("GRAVITOM browser animated SHOWTIME / PocketOS/FENIX overview / AIM flight / force / drag both axes / impact / close-up / fly-back / second AIM / HOME / persistent record PASS",process.env.BROWSER||"chromium");
    }finally{if(browser)await browser.close();server.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});

