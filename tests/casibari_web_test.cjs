"use strict";
// CASIBARI in a real browser: keys, a finger, sound, saving, and no errors.
const assert = require("node:assert/strict");
const fs = require("node:fs"), http = require("node:http"), path = require("node:path");
const {chromium, webkit} = require("playwright");
const root = path.resolve(__dirname, "../build/casibari/web");
const TYPES = {".js": "application/javascript", ".html": "text/html", ".css": "text/css"};

const server = http.createServer((req, res) => {
    const name = new URL(req.url, "http://localhost").pathname;
    const file = path.resolve(root, "." + (name === "/" ? "/index.html" : name));
    if (!file.startsWith(root + path.sep) || !fs.existsSync(file)) { res.writeHead(404).end(); return; }
    res.setHeader("Content-Type", TYPES[path.extname(file)] || "application/octet-stream");
    res.end(fs.readFileSync(file));
});

(async () => {
    await new Promise(done => server.listen(0, "127.0.0.1", done));
    const url = "http://127.0.0.1:" + server.address().port + "/";
    const browser = await (process.env.BROWSER === "webkit" ? webkit : chromium).launch();

    async function open(options) {
        const {before, ...rest} = options, context = await browser.newContext(rest), page = await context.newPage(), errors = [];
        page.on("pageerror", e => errors.push(e.message));
        page.on("console", m => { if (m.type() === "error" && !/favicon|404/.test(m.text())) errors.push(m.text()); });
        if (before) await page.addInitScript(before);
        await page.goto(url);
        await page.waitForFunction(() => casibari.state()?.ready, null, {timeout: 25000});
        await page.waitForTimeout(400);
        return {page, errors, state: () => page.evaluate(() => casibari.state())};
    }

    try {
        const desk = await open({viewport: {width: 1280, height: 720}});
        assert.equal((await desk.state()).view, 0, "starts with the menu");
        await desk.page.keyboard.press("Enter");
        await desk.page.waitForFunction(() => casibari.state().view === 1);
        const from = await desk.state();
        await desk.page.keyboard.down("ArrowRight");
        await desk.page.waitForTimeout(500);
        await desk.page.keyboard.up("ArrowRight");
        const to = await desk.state();
        assert.ok(to.x > from.x + 1, "the arrow key walks");
        assert.equal(to.audio, "running", "sound is on after a key");

        const before = await desk.state();
        await desk.page.waitForTimeout(1000);
        const after = await desk.state(), fps = after.frames - before.frames;
        assert.ok(fps >= 25, "at least 25 pictures a second, got " + fps);
        await desk.page.keyboard.press("KeyD");
        await desk.page.waitForTimeout(300);
        assert.equal((await desk.state()).x, after.x, "a bite does not walk");
        await desk.page.screenshot({path: path.join(root, "../web-desk.png")});
        assert.deepEqual(desk.errors, []);

        // A phone held upright, with one finger.
        const phone = await open({viewport: {width: 390, height: 844}, hasTouch: true, isMobile: true, deviceScaleFactor: 3});
        const box = await phone.page.locator("#screen").boundingBox();
        assert.ok(box.x >= 0 && box.x + box.width <= 391, "the picture fits the phone");
        const at = (x, y) => ({x: box.x + x * box.width / 1280, y: box.y + y * box.height / 720});
        const tap = at(620, 200);
        await phone.page.touchscreen.tap(tap.x, tap.y);
        await phone.page.waitForFunction(() => casibari.state().view === 1);

        const finger = async (type, x, y, id = 1) => phone.page.locator("#screen").dispatchEvent(type, {pointerId: id, pointerType: "touch", isPrimary: true, bubbles: true, clientX: at(x, y).x, clientY: at(x, y).y});
        await phone.page.evaluate(() => { document.getElementById("screen").setPointerCapture = () => {}; });
        const first = await phone.state();
        await finger("pointerdown", 600, 300);
        await phone.page.waitForTimeout(80);
        await finger("pointermove", 600, 380);
        await phone.page.waitForTimeout(600);
        await finger("pointerup", 600, 380);
        const last = await phone.state();
        assert.ok(last.y > first.y + 1, "dragging down walks down");

        // Two thumbs: one holds Hap, the other drags.
        await phone.page.keyboard.press("KeyR");
        await phone.page.waitForTimeout(100);
        const still = await phone.state();
        await finger("pointerdown", 92, 608, 2);
        assert.ok((await phone.state()).biting, "the thumb is on Hap");
        await finger("pointerdown", 700, 300, 1);
        await phone.page.waitForTimeout(80);
        await finger("pointermove", 700, 380, 1);
        await phone.page.waitForTimeout(500);
        await phone.page.screenshot({path: path.join(root, "../web-phone.png")});
        await finger("pointerup", 92, 608, 2);
        await phone.page.waitForTimeout(400);
        await finger("pointerup", 700, 380, 1);
        const bitten = await phone.state();
        assert.deepEqual([bitten.x, bitten.y, bitten.biting], [still.x, still.y, false], "biting with two thumbs does not walk");
        assert.ok(bitten.tick > still.tick + 4, "and time went on");
        assert.deepEqual(phone.errors, []);
        // Best times of the first version, which had room for 24 fields.
        const old = await open({viewport: {width: 1280, height: 720}, before: () => {
            const bytes = new Uint8Array(100);
            bytes.set([67, 83, 66, 49, 77]);
            localStorage.setItem("pocketos.casibari.save.v1", btoa(String.fromCharCode(...bytes)));
        }});
        assert.equal((await old.state()).best, 77, "an old save still counts");
        assert.deepEqual(old.errors, []);
        console.log("CASIBARI browser: passed,", fps, "pictures a second");
    } finally {
        await browser.close();
        server.close();
    }
})().catch(e => { console.error(e); process.exit(1); });
