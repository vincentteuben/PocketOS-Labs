const assert = require("node:assert/strict");
const path = require("node:path");
const http = require("node:http");
const fs = require("node:fs");
const {webkit} = require("playwright");
const {execFileSync} = require("node:child_process");

// Verify the actual FM graph independently of the game/WAD.
execFileSync(process.execPath, [path.join(__dirname, "web_fm_test.cjs")], {stdio: "inherit"});

(async () => {
    const root = path.resolve(__dirname, "../build/web");
    const mime = {".html": "text/html", ".js": "application/javascript", ".css": "text/css",
        ".wasm": "application/wasm", ".json": "application/json"};
    let wadRequests = 0, rejectWad = false, rejectManifest = false;
    const manifest = JSON.parse(fs.readFileSync(path.join(root, "default-iwad.json"), "utf8"));
    const server = http.createServer((req, res) => {
        const pathname = new URL(req.url, "http://localhost").pathname;
        if (pathname === "/default-iwad.json" && rejectManifest) {
            res.writeHead(503); res.end(); return;
        }
        if (pathname === "/" + manifest.path) {
            wadRequests++;
            if (rejectWad) { res.writeHead(503); res.end(); return; }
        }
        const file = path.resolve(root, pathname === "/" ? "index.html" : "." + pathname);
        if (!file.startsWith(root + path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) {
            res.writeHead(404); res.end(); return;
        }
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
        await page.waitForFunction(() => document.querySelector("#fileName").textContent.includes("lokaal gecachet"));
        assert.equal(wadRequests, 1);
        assert(!(await page.locator("#start").isDisabled()));
        // The entire page is still served; both data endpoints are unavailable.
        // Reload must find the verified default in browser IndexedDB storage.
        rejectWad = true; rejectManifest = true;
        await page.reload();
        try {
            await page.waitForFunction(() => document.querySelector("#fileName").textContent.includes("lokaal gecachet"));
        } catch (error) {
            console.error("Cache reload diagnostic", await page.evaluate(async () => ({
                fileName: document.querySelector("#fileName").textContent,
                hasManifest: !!defaultWad, loadFailed: defaultFailed,
                saved: !!(await WadCache.createStore(globalThis).get(new URL("default-iwad.json", document.baseURI).href).catch(() => null))
            })), {wadRequests, errors});
            throw error;
        }
        assert.equal(wadRequests, 1);
        if (process.env.WAD_PATH) {
            await page.locator("#wad").setInputFiles(process.env.WAD_PATH);
            assert.equal(await page.locator("#fileName").textContent(), path.basename(process.env.WAD_PATH));
            assert(await page.locator("#useDefault").isVisible());
            await page.locator("#useDefault").click();
            assert((await page.locator("#fileName").textContent()).includes("lokaal gecachet"));
        }
        console.log("WebKit shareware: verified preload, one WAD request, cache reload, own file selection/revert PASS");
        await page.locator("#testAudio").click();
        await page.waitForFunction(() => audio.diagnostic().state === "running" && audio.diagnostic().testPeak > 0.01,
            null, {timeout: 10000});
        console.log("WebKit WebAudio test signal PASS", await page.evaluate(() => audio.diagnostic().testPeak));
        // Instantiate the real WASM module and verify its exported Core API.
        assert(await page.evaluate(async () => {
            const m = await createDoomLab({labAudio: new LabAudio()});
            const words = allocateBootEuid();
            const booted = await m.ccall("lab_start", "number", ["number","number"], words, {async:true});
            const euid = m.ccall("lab_boot_euid","string",[],[]);
            const expected = [...words].reverse().map(w=>w.toString(16).padStart(8,"0")).join("").toUpperCase().match(/../g).join(":");
            if (!booted || euid !== expected || m._lab_start(1,0) !== 0) return false;
            return typeof m._lab_frames === "function" && typeof m._lab_pixels === "function" && typeof m._lab_shell_mode === "function" && typeof m._lab_game_ticks === "function" && typeof m._lab_boot_euid === "function" && typeof m.FS.writeFile === "function";
        }));
        {
            // The public shareware must work without the upload picker or
            // another WAD network response.
            await page.locator("#start").click();
            await page.locator("#game").waitFor({state: "visible", timeout: 60000});
            assert.equal(await page.evaluate(() => moduleInstance.FS.readFile("/game.wad").length), manifest.bytes);
            assert.equal(wadRequests, 1);
            await page.waitForFunction(() => Number.parseFloat(document.querySelector("#fps").textContent) > 0, {timeout: 30000});
            const waitMode = value => page.waitForFunction(v => moduleInstance._lab_shell_mode() === v,
                value, {timeout: 20000});
            const euid = await page.evaluate(() => moduleInstance.ccall("lab_boot_euid", "string", [], []));
            assert.match(euid, /^(?:[0-9A-F]{2}:){7}[0-9A-F]{2}$/);
            assert.notEqual(euid,"00:00:00:00:00:00:00:00");
            assert.notEqual(euid,"FF:FF:FF:FF:FF:FF:FF:FF");
            await waitMode(1); // real Core has finished booting the native launcher
            await page.screenshot({path: "build/web-launcher.png"});
            // Magic Keyboard activates the first native launcher tile, DOOM.
            await page.keyboard.press("Enter");
            await waitMode(2);
            await page.waitForFunction(() => moduleInstance._lab_game_ticks() > 5);
            await page.keyboard.press("Escape", {delay: 150});
            await page.waitForTimeout(500);
            for (let i = 0; i < 3; i++) {
                await page.keyboard.press("Enter", {delay: 150});
                await page.waitForTimeout(500);
            }

            // Core's real touch recognizer: top edge down opens PULSE.
            const bounds = await page.locator("#screen").boundingBox();
            assert(bounds);
            const x = bounds.x + bounds.width * .5;
            await page.mouse.move(x, bounds.y + bounds.height * .04);
            await page.mouse.down();
            await page.mouse.move(x, bounds.y + bounds.height * .35, {steps: 8});
            await page.mouse.up();
            await waitMode(3);
            const paused = await page.evaluate(() => moduleInstance._lab_game_ticks());
            await page.waitForTimeout(400);
            assert.equal(await page.evaluate(() => moduleInstance._lab_game_ticks()), paused);
            await page.screenshot({path: "build/web-pulse.png"});
            await page.keyboard.press("F2");
            await waitMode(2);
            await page.waitForFunction(t => moduleInstance._lab_game_ticks() > t, paused);

            // Bottom edge up returns HOME without destroying the game.
            const b = await page.locator("#screen").boundingBox();
            const mx = b.x + b.width * .5;
            await page.mouse.move(mx, b.y + b.height * .96);
            await page.mouse.down();
            await page.mouse.move(mx, b.y + b.height * .65, {steps: 8});
            await page.mouse.up();
            await waitMode(1);
            const homeTicks = await page.evaluate(() => moduleInstance._lab_game_ticks());
            await page.waitForTimeout(400);
            assert.equal(await page.evaluate(() => moduleInstance._lab_game_ticks()), homeTicks);
            await page.keyboard.press("Enter");
            await waitMode(2);
            await page.waitForFunction(t => moduleInstance._lab_game_ticks() > t, homeTicks);

            // Fullscreen viewport with no application header/footer. 
            await page.keyboard.press("F10");
            await page.waitForFunction(() => document.body.classList.contains("immersive"));
            assert(await page.locator("header").isHidden());
            assert(await page.locator("footer").isHidden());
            assert(await page.locator("#controls").isHidden());
            await page.screenshot({path: "build/web-fullscreen.png"});
            assert.equal(await page.evaluate(() => moduleInstance.ccall("lab_boot_euid", "string", [], [])),euid);
            console.log("Native Silk launcher, PULSE edge gestures, frozen/resumed DOOM ticks and fullscreen PASS");
            await page.keyboard.press("F10");
            await page.waitForFunction(() => !document.body.classList.contains("immersive"));
            await page.screenshot({path: "build/web-smoke.png"});
        }
        if (process.env.WAD_PATH) {
            // The user's choice takes priority over an available default.
            await page.reload();
            await page.waitForFunction(() => document.querySelector("#fileName").textContent.includes("lokaal gecachet"));
            await page.locator("#wad").setInputFiles(process.env.WAD_PATH);
            await page.locator("#start").click();
            await page.locator("#game").waitFor({state: "visible", timeout: 60000});
            assert.equal(await page.evaluate(() => moduleInstance.FS.readFile("/game.wad").length),
                fs.statSync(process.env.WAD_PATH).size);
            assert.equal(wadRequests, 1);
            console.log("WebKit own IWAD override PASS");
        }
        assert.deepEqual(errors, []);
        console.log("WebKit smoke PASS (cached shareware and optional operator IWAD)");
    } finally {
        if (browser) await browser.close();
        server.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; });
