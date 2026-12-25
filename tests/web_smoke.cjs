const assert = require("node:assert/strict");
const path = require("node:path");
const http = require("node:http");
const fs = require("node:fs");
const {webkit} = require("playwright");

(async () => {
    const root = path.resolve(__dirname, "../build/web");
    const mime = {".html": "text/html", ".js": "application/javascript", ".css": "text/css", ".wasm": "application/wasm"};
    const server = http.createServer((req, res) => {
        const pathname = new URL(req.url, "http://localhost").pathname;
        if (process.env.WAD_PATH && pathname === "/default-iwad.json") {
            res.setHeader("Content-Type", "application/json");
            res.end(JSON.stringify({path: "demo/doom1.wad"}));
            return;
        }
        const file = process.env.WAD_PATH && pathname === "/demo/doom1.wad"
            ? process.env.WAD_PATH
            : path.join(root, pathname === "/" ? "index.html" : path.basename(pathname));
        if (!fs.existsSync(file)) { res.writeHead(404); res.end(); return; }
        res.setHeader("Content-Type", mime[path.extname(file)] || "application/octet-stream");
        fs.createReadStream(file).pipe(res);
    });
    await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
    let browser;
    try {
        browser = await webkit.launch();
        const page = await browser.newPage({viewport: {width: 1194, height: 834}, hasTouch: true});
        const errors = [];
        page.on("pageerror", e => errors.push(e.message));
        await page.goto("http://127.0.0.1:" + server.address().port);
        await page.waitForFunction(() => typeof createDoomLab === "function" && typeof LabAudio === "function");
        if (process.env.WAD_PATH) {
            await page.waitForFunction(() => !document.querySelector("#start").disabled);
        } else {
            assert(await page.locator("#start").isDisabled());
        }
        await page.locator("#testAudio").click();
        await page.waitForFunction(() => audio.diagnostic().state === "running" && audio.diagnostic().testPeak > 0.01,
            null, {timeout: 10000});
        console.log("WebKit WebAudio test signal PASS", await page.evaluate(() => audio.diagnostic().testPeak));
        // Instantiate the real WASM module and verify its exported Core API.
        assert(await page.evaluate(async () => {
            const m = await createDoomLab({labAudio: new LabAudio()});
            return typeof m._lab_frames === "function" && typeof m._lab_pixels === "function" && typeof m.FS.writeFile === "function";
        }));
        if (process.env.WAD_PATH) {
            // The default file must work without the upload picker.
            await page.locator("#start").click();
            await page.locator("#game").waitFor({state: "visible", timeout: 60000});
            await page.waitForFunction(() => Number.parseFloat(document.querySelector("#fps").textContent) > 0, {timeout: 30000});
            await page.keyboard.press("Escape", {delay: 150});
            await page.waitForTimeout(500);
            await page.keyboard.press("Enter", {delay: 150});
            await page.waitForTimeout(500);
            await page.keyboard.press("Enter", {delay: 150});
            await page.waitForTimeout(500);
            await page.keyboard.press("Enter", {delay: 150});
            await page.waitForTimeout(1000);
            await page.screenshot({path: "build/web-smoke.png"});
        }
        assert.deepEqual(errors, []);
        console.log("WebKit smoke PASS", process.env.WAD_PATH ? "(user-supplied IWAD)" : "(WASM initialization)");
    } finally {
        if (browser) await browser.close();
        server.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; });
