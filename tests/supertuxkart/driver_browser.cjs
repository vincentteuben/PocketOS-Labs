const assert = require("node:assert/strict");
const { chromium, webkit } = require("playwright");
const { createServer } = require("node:http");
const { readFile } = require("node:fs/promises");
const { join } = require("node:path");
const root = join(process.cwd(), "build/supertuxkart-driver/probe-web");
(async () => {
    const server = createServer(async (req,res) => {
        const name = req.url === "/" ? "index.html" : req.url.slice(1);
        if (!["index.html","driver-fast.js","driver-fast.wasm"].includes(name)) {
            res.writeHead(404).end(); return;
        }
        try {
            const type = name.endsWith(".wasm") ? "application/wasm" :
                name.endsWith(".js") ? "text/javascript" : "text/html";
            res.writeHead(200,{"Content-Type":type}).end(await readFile(join(root,name)));
        } catch { res.writeHead(500).end(); }
    });
    await new Promise(resolve => server.listen(0,"127.0.0.1",resolve));
    try {
        for (const [name,engine] of [["chromium",chromium],["webkit",webkit]]) {
            const browser = await engine.launch({headless:true});
            try {
                const page = await browser.newPage({viewport:{width:1024,height:768},hasTouch:true,isMobile:true});
                await page.addInitScript(() => {
                    window.gpuRequests = 0;
                    const original = HTMLCanvasElement.prototype.getContext;
                    HTMLCanvasElement.prototype.getContext = function(type,...args) {
                        if (/webgl|webgpu/i.test(type)) { window.gpuRequests++; throw Error("GPU forbidden"); }
                        return original.call(this,type,...args);
                    };
                });
                await page.goto("http://127.0.0.1:"+server.address().port);
                await page.waitForFunction(()=>document.querySelector("#result").textContent.startsWith("PASS"),{},{timeout:20000});
                const proof = await page.evaluate(() => {
                    const ctx = document.querySelector("canvas").getContext("2d");
                    const pixel = (x,y)=>Array.from(ctx.getImageData(x,y,1,1).data);
                    return {gpu:window.gpuRequests,stats:Module.fenixStats,red:pixel(32,32),green:pixel(5,5),white:pixel(12,0)};
                });
                assert.equal(proof.gpu,0);
                assert.equal(proof.stats.renderer,"FENIX RGB565");
                assert.deepEqual(proof.red,[255,0,0,255]);
                assert.deepEqual(proof.green,[0,255,0,255]);
                assert.deepEqual(proof.white,[255,255,255,255]);
                console.log(name,proof);
            } finally { await browser.close(); }
        }
    } finally { server.close(); }
})().catch(err=>{console.error(err);process.exitCode=1;});
