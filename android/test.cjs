"use strict";
// Plays the page from inside a finished APK, in Chromium, as wide as a phone on its side:
//     node android/test.cjs GAME FILE.apk
// The Android shell itself (GameActivity) is not run here.
const assert = require("node:assert/strict"), fs = require("node:fs"), os = require("node:os"), path = require("node:path");
const {execFileSync} = require("node:child_process");
const {chromium} = require("playwright");
const [game, apk] = process.argv.slice(2), out = path.resolve(__dirname, "../build/android");
const PHONE = {viewport: {width: 892, height: 412}, deviceScaleFactor: 2.625, hasTouch: true, isMobile: true};

(async () => {
    fs.mkdirSync(out, {recursive: true});
    const home = fs.mkdtempSync(path.join(os.tmpdir(), "apk-"));
    execFileSync("unzip", ["-q", apk, "assets/*", "-d", home]);
    const context = await chromium.launchPersistentContext(path.join(home, "profile"), PHONE);
    try {
        await context.setOffline(true);
        const page = await context.newPage(), errors = [];
        page.on("pageerror", e => errors.push(e.message));
        page.on("console", m => { if (m.type() === "error") errors.push(m.text()); });
        const cdp = await context.newCDPSession(page);
        const back = () => page.evaluate(() => androidBack());
        const until = (check, what) => page.waitForFunction(check, null, {timeout: 20000}).catch(() => { throw Error(game + ": " + what); });
        const at = async (x, y, id) => { const b = await page.locator("#screen").boundingBox(); return {x: b.x + x * b.width / 1280, y: b.y + y * b.height / 720, id}; };
        const touch = (type, points) => cdp.send("Input.dispatchTouchEvent", {type, touchPoints: points});
        const tap = async (x, y) => { await touch("touchStart", [await at(x, y, 0)]); await page.waitForTimeout(80); await touch("touchEnd", []); };
        await page.goto("file://" + path.join(home, "assets/index.html"));
        await require("./" + game + "/play.cjs")({page, touch, at, tap, back, until, out});
        assert.deepEqual(errors, []);
        console.log(game, "in", path.basename(apk) + ": passed");
    } finally {
        await context.close();
        fs.rmSync(home, {recursive: true});
    }
})().catch(e => { console.error(e); process.exit(1); });
