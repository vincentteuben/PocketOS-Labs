"use strict";
// Both real Silk hosts, browser-sized like an iPad. No external requests.
const assert = require("node:assert/strict");
const fs = require("node:fs"), http = require("node:http"), path = require("node:path");
const { chromium, webkit } = require("playwright");
const root = path.resolve(__dirname, "../build/web");
const types = { ".html": "text/html", ".js": "application/javascript", ".css": "text/css" };
const server = http.createServer((req, res) => {
    const name = new URL(req.url, "http://localhost").pathname;
    const file = path.resolve(root, "." + (name.endsWith("/") ? name + "index.html" : name));
    if (!file.startsWith(root + path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) {
        res.writeHead(404).end(); return;
    }
    res.setHeader("Content-Type", types[path.extname(file)] || "application/octet-stream");
    res.end(fs.readFileSync(file));
});

(async () => {
    await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
    const base = "http://127.0.0.1:" + server.address().port;
    try {
        for (const [name, type] of [["Chromium", chromium], ["WebKit", webkit]]) {
            const browser = await type.launch();
            try {
                for (const game of (process.env.LABS_ARCADE_APP ? [process.env.LABS_ARCADE_APP] : ["casibari", "yuana"])) {
                    assert.ok(["casibari","yuana"].includes(game));
                    const context = await browser.newContext({
                        viewport: { width: 1180, height: 820 }, hasTouch: true, isMobile: true
                    });
                    const page = await context.newPage(), errors = [];
                    page.on("pageerror", error => errors.push(String(error)));
                    // The function is evaluated in the real WASM page by Playwright.
                    const state = () => window.casibari?.state()?.home ?? window.yuana?.engine._yuana_home_state() ?? -1;
                    await page.goto(base + "/" + game + "/");
                    await page.waitForFunction(() => document.getElementById("arcade-home").disabled === false);
                    assert.equal(await page.evaluate(state), 0);
                    const canvas = page.locator("#screen");
                    const box = await canvas.boundingBox();
                    assert.ok(box.width > 500 && box.height > 250 && box.y >= 0);
                    assert.ok(box.x + box.width <= 1181 && box.y + box.height <= 821);
                    if (game === "casibari") {
                        await page.waitForFunction(() => casibari.state()?.ready);
                        await page.keyboard.press("Enter");
                        await page.waitForFunction(() => casibari.state().view === 1);
                    } else {
                        await page.waitForFunction(() => yuana.engine._yuana_screen() === 1);
                        await page.keyboard.press("Space");
                        await page.waitForFunction(() => yuana.engine._yuana_screen() === 2);
                        await page.keyboard.press("Enter");
                        await page.waitForFunction(() => yuana.engine._yuana_screen() === 3);
                    }
                    const home = page.locator("#arcade-home");
                    await home.click();
                    await page.waitForFunction(() => document.getElementById("arcade-home").textContent === "Resume");
                    assert.equal(await page.evaluate(state), 1, "real Core is in Silk Launcher");
                    await page.waitForTimeout(700);
                    const counter = () => window.casibari?.state()?.tick ?? window.yuana?.engine._yuana_game_steps();
                    const frozen = await page.evaluate(counter);
                    await page.waitForTimeout(350);
                    assert.equal(await page.evaluate(counter), frozen, "HOME pauses the game");
                    // At 1280x720, the first real Silk Launcher tile occupies x=76..244, y=84..252.
                    // This is a true touch on that tile, not a call to launch_app.
                    await page.touchscreen.tap(box.x + 160 * box.width / 1280, box.y + 168 * box.height / 720);
                    await page.waitForFunction(() => document.getElementById("arcade-home").textContent === "HOME");
                    assert.equal(await page.evaluate(state), 0, "native launcher tile resumes");
                    await page.waitForTimeout(700);
                    if (game === "casibari") assert.equal(await page.evaluate(() => casibari.state().view), 1);
                    else assert.equal(await page.evaluate(() => yuana.engine._yuana_screen()), 4, "paused game retained");
                    // The browser's explicit Resume button works too.
                    await home.click();
                    await page.waitForFunction(() => document.getElementById("arcade-home").textContent === "Resume");
                    await page.waitForTimeout(600);
                    await home.click();
                    await page.waitForFunction(() => document.getElementById("arcade-home").textContent === "HOME");
                    const full = page.locator("#arcade-fullscreen");
                    await full.click();
                    await page.waitForFunction(() => document.getElementById("arcade-fullscreen").getAttribute("aria-pressed") === "true" || !document.getElementById("arcade-hint").hidden);
                    if (await full.getAttribute("aria-pressed") === "true") await full.click();
                    assert.deepEqual(errors, []);
                    console.log(name, game, "PASS iPad-layout, real Silk HOME/tile/resume, fullscreen or honest Safari fallback");
                    await context.close();
                }
            } finally { await browser.close(); }
        }
    } finally { server.close(); }
})().catch(error => { console.error(error); process.exit(1); });
