// Data-free integration acceptance. No protected game archive is fetched or needed.
"use strict";
const assert = require("node:assert/strict"), fs = require("node:fs"), path = require("node:path"), http = require("node:http");
const playwright = require("playwright");
const crypto = require("node:crypto");
const root = path.resolve(__dirname, "../../build/wolf");
const server = http.createServer((req,res) => {
    const name = decodeURIComponent(new URL(req.url,"http://localhost").pathname);
    const file = path.resolve(root, "." + (name === "/" ? "/index.html" : name));
    if (!file.startsWith(root+path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) return res.writeHead(404).end();
    res.setHeader("Content-Type",({".html":"text/html",".css":"text/css",".js":"application/javascript"})[path.extname(file)] || "application/octet-stream");
    res.end(fs.readFileSync(file));
});
(async () => {
    const files = fs.readdirSync(root);
    assert.ok(!files.includes("demo") && !files.includes("shareware.json"), "no bundled archive");
    await new Promise(resolve => server.listen(0,"127.0.0.1",resolve));
    const base="http://127.0.0.1:"+server.address().port;
    const browser=await playwright[process.env.BROWSER || "chromium"].launch();
    try {
        const context=await browser.newContext({viewport:{width:1180,height:820},hasTouch:true,isMobile:true});
        const page=await context.newPage(), requests=[], errors=[];
        page.on("request",r=>requests.push(r.url()));
        page.on("pageerror",e=>errors.push(String(e)));
        await page.goto(base);
        await page.waitForFunction(()=>!document.querySelector("#archive").disabled);
        assert.equal(await page.locator("#start").isDisabled(),true);
        assert.match(await page.locator("#status").innerText(),/Selecteer/);
        const picker=page.locator("#archive");
        await picker.setInputFiles({name:"wrong.zip",mimeType:"application/zip",buffer:Buffer.from("not game data")});
        await page.waitForFunction(()=>document.querySelector("#status").textContent.includes("bestandsgrootte"));
        assert.equal(await page.locator("#start").isDisabled(),true);
        await picker.setInputFiles({name:"fake.zip",mimeType:"application/zip",buffer:Buffer.alloc(856401)});
        await page.waitForFunction(()=>document.querySelector("#status").textContent.includes("SHA-256"));
        assert.equal(await page.locator("#start").isDisabled(),true);
        assert.equal(await page.evaluate(()=>cachedArchive()),undefined,"bad files are not cached");
        // Seed corrupt local bytes to verify that the real restore path rechecks the digest.
        await page.evaluate(()=>rememberArchive(new ArrayBuffer(856401)));
        await page.reload();
        await page.waitForFunction(()=>!document.querySelector("#archive").disabled);
        assert.equal(await page.locator("#start").isDisabled(),true);
        assert.match(await page.locator("#status").innerText(),/ongeldig/);
        assert.equal(await page.evaluate(()=>cachedArchive()),undefined,"bad cache removed");
        assert.ok(!requests.some(url=>/\.zip(?:$|\?)|shareware\.json/i.test(url)), "no archive network request");
        assert.ok(requests.every(url=>url.startsWith(base)||url.startsWith("data:")||url.startsWith("blob:")));
        // Instantiate the existing linked engine, but boot only the genuine PocketOS launcher.
        // Never start the external game without the player's original archive.
        const shell=await page.evaluate(async () => {
            const m=await createWolfLab({labTouchQueue:[],labShellQueue:[],labKeyQueue:[],labBrightness:100});
            if(!m._lab_start(123,456)) throw Error("Core boot failed");
            const until=performance.now()+20000;
            do { m._lab_step(); await new Promise(r=>requestAnimationFrame(r)); }
            while(m._lab_shell_mode()!==1 && performance.now()<until);
            return {mode:m._lab_shell_mode(),frames:m._lab_frames(),gameTicks:m._lab_game_ticks()};
        });
        assert.equal(shell.mode,1,"native Silk launcher");
        assert.ok(shell.frames>0);
        assert.equal(shell.gameTicks,0,"no game executed");
        await page.locator("#fullscreen").click();
        await page.waitForFunction(()=>!document.getElementById("immersiveHud").hidden);
        await page.locator("#immersiveExit").click();
        await page.waitForFunction(()=>document.getElementById("immersiveHud").hidden);
        assert.deepEqual(errors,[]);
        console.log("PASS local archive missing/wrong size/wrong hash, corrupt cache removed, no data network, real Silk boot, fullscreen exit");

        // Test the unchanged cache controller with harmless synthetic bytes. Only
        // this intercepted test script substitutes the fixture hash and engine
        // preparation; the shipped loader always requires the original hash.
        const fixture = Buffer.alloc(856401, 37);
        const hash = crypto.createHash("sha256").update(fixture).digest("hex");
        const app = fs.readFileSync(path.join(root,"app.js"),"utf8");
        const fixtureApp = app.replace(/const ARCHIVE_SHA256 = "[a-f0-9]{64}";/,
            'const ARCHIVE_SHA256 = "'+hash+'";').replace(
            /async function prepare\(zip\) \{[\s\S]*?\n\}\nlet engineMessage/,
            'async function prepare(zip) { window.fixturePrepared = zip.byteLength; status(""); }\nlet engineMessage');
        assert.notEqual(fixtureApp,app);
        assert.ok(fixtureApp.includes("window.fixturePrepared"));
        await context.route("**/app.js",route=>route.fulfill({contentType:"application/javascript",body:fixtureApp}));
        const cached = await context.newPage();
        cached.on("request",r=>requests.push(r.url()));
        cached.on("pageerror",e=>errors.push(String(e)));
        await cached.goto(base);
        await cached.waitForFunction(()=>!document.querySelector("#archive").disabled);
        await cached.locator("#archive").setInputFiles({name:"fixture.zip",mimeType:"application/zip",buffer:fixture});
        await cached.waitForFunction(()=>!document.querySelector("#start").disabled);
        assert.match(await cached.locator("#archiveName").innerText(),/lokaal bewaard/);
        assert.equal(await cached.evaluate(()=>fixturePrepared),fixture.length);
        await cached.close();
        const reopened = await context.newPage();
        reopened.on("request",r=>requests.push(r.url()));
        reopened.on("pageerror",e=>errors.push(String(e)));
        await reopened.goto(base);
        await reopened.waitForFunction(()=>!document.querySelector("#start").disabled);
        assert.match(await reopened.locator("#archiveName").innerText(),/automatisch/);
        assert.equal(await reopened.evaluate(()=>fixturePrepared),fixture.length);
        assert.equal(await reopened.evaluate(()=>document.querySelector("#archive").files.length),0);
        await reopened.locator("#forgetArchive").click();
        await reopened.waitForFunction(()=>!document.querySelector("#archive").disabled);
        assert.equal(await reopened.locator("#start").isDisabled(),true);
        assert.equal(await reopened.evaluate(()=>cachedArchive()),undefined);
        await reopened.reload();
        await reopened.waitForFunction(()=>!document.querySelector("#archive").disabled);
        assert.equal(await reopened.locator("#start").isDisabled(),true);
        assert.match(await reopened.locator("#status").innerText(),/Selecteer/);
        console.log("PASS verified synthetic ZIP cached, restored in a new tab, forgotten, stays forgotten");

        const denied = await context.newPage();
        denied.on("pageerror",e=>errors.push(String(e)));
        await denied.addInitScript(()=>Object.defineProperty(window,"indexedDB",{get(){throw Error("Storage unavailable");}}));
        await denied.goto(base);
        await denied.waitForFunction(()=>!document.querySelector("#archive").disabled);
        assert.match(await denied.locator("#status").innerText(),/opslag niet beschikbaar/);
        await denied.locator("#archive").setInputFiles({name:"fixture.zip",mimeType:"application/zip",buffer:fixture});
        await denied.waitForFunction(()=>!document.querySelector("#start").disabled);
        assert.match(await denied.locator("#archiveName").innerText(),/bewaren lukt niet/);
        assert.equal(await denied.evaluate(()=>fixturePrepared),fixture.length);
        assert.ok(!requests.some(url=>/\.zip(?:$|\?)|shareware\.json/i.test(url)));
        assert.deepEqual(errors,[]);
        console.log("PASS denied IndexedDB falls back to local picker, still no game-data network requests");
    } finally { await browser.close(); server.close(); }
})().catch(error=>{console.error(error);process.exit(1)});
