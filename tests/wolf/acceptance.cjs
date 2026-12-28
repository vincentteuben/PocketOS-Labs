// Acceptance test of doc/WOLF3D.md, in a real browser on the built page.
// SPDX-License-Identifier: GPL-2.0-or-later
// Usage: node tests/wolf/acceptance.cjs [build/wolf] [screenshot folder]
"use strict";
const assert = require("node:assert/strict");
const {execFileSync} = require("node:child_process");
const crypto = require("node:crypto");
const fs = require("node:fs");
const http = require("node:http");
const path = require("node:path");
const playwright = require("playwright");

const ROOT = path.resolve(__dirname, "../..");
const site = path.resolve(process.argv[2] || path.join(ROOT, "build/wolf"));
const shots = process.argv[3];
const archivePath = process.env.WOLF_ARCHIVE;
if (!archivePath) throw Error("Set WOLF_ARCHIVE to your own authorized original 1wolf14.zip. No download is performed.");
const vector = JSON.parse(fs.readFileSync(path.join(__dirname, "vector.json"), "utf8"));
const results = [];

const server = http.createServer((request, response) => {
    const name = decodeURIComponent(new URL(request.url, "http://x").pathname).replace(/\/$/, "/index.html");
    const file = path.join(site, name);
    if (!file.startsWith(site) || !fs.existsSync(file)) {
        response.writeHead(404).end();
        return;
    }
    const body = fs.readFileSync(file);
    const type = {".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json"};
    response.writeHead(200, {"Content-Type": type[path.extname(file)] || "application/octet-stream"}).end(body);
});

async function test(name, body) {
    const start = Date.now();
    try { await body(); results.push({name, ok: true}); }
    catch (error) { results.push({name, ok: false}); console.log(String(error.stack || error).split("\n").slice(0, 8).join("\n")); }
    console.log((results.at(-1).ok ? "PASS  " : "FAIL  ") + name + "  " + (Date.now() - start) + " ms");
}

(async () => {
    await new Promise(done => server.listen(0, "127.0.0.1", done));
    const url = "http://127.0.0.1:" + server.address().port + "/";
    const browser = await playwright[process.env.BROWSER || "chromium"].launch();
    const context = await browser.newContext({viewport: {width: 1366, height: 768}});
    const page = await context.newPage();
    page.setDefaultTimeout(20000);
    const errors = [];
    page.on("pageerror", error => errors.push(String(error)));

    const state = () => page.evaluate(() => WolfLab.state());
    const until = (condition, argument) => page.waitForFunction(condition, argument, {timeout: 20000});
    const shot = async name => { if (shots) await page.screenshot({path: path.join(shots, name + ".png")}); };
    const hold = async (key, ms) => { await page.keyboard.down(key); await page.waitForTimeout(ms); await page.keyboard.up(key); };
    async function boot() {
        await page.goto(url);
        await page.waitForSelector("#start:enabled");
        assert.match(await page.locator("#archiveName").innerText(), /automatisch lokaal geladen/);
        assert.equal(await page.locator("#archive").evaluate(node => node.files.length), 0);
        await page.click("#start:enabled");
        await until(() => WolfLab.state().mode === "launcher");
    }
    async function openTile() {
        // The launcher starts on the first tile, which is this app.
        await page.keyboard.press("Enter");
        await until(() => WolfLab.state().mode === "wolf");
    }
    async function toMenu() {
        // Title pages wait for a key; the menu opens on the next one.
        for (let i = 0; i < 40 && !(await state()).menu; ++i) {
            await page.keyboard.press((await state()).playing ? "Escape" : "Enter");
            await page.waitForTimeout(400);
        }
        assert.ok((await state()).menu, "the game menu did not open");
        await page.waitForTimeout(700);
    }
    async function newGame() {
        await toMenu();
        for (let i = 0; i < 12 && !(await state()).playing; ++i) {
            await page.keyboard.press("Enter");
            await page.waitForTimeout(900);
        }
        await until(() => WolfLab.state().playing);
        await page.waitForTimeout(4500);      // "Get Psyched!" and its fades
    }
    async function chooseLine(letters) {
        // In the game's menus a letter jumps to the next line that starts with it.
        for (const letter of letters) {
            await page.keyboard.press(letter, {delay: 110});
            await page.waitForTimeout(500);
        }
        await page.keyboard.press("Enter", {delay: 110});
        await page.waitForTimeout(900);
    }

    await test("rule 1: missing and changed archives are refused", async () => {
        await page.goto(url);
        assert.equal(await page.isEnabled("#start"), false);
        const damaged = Buffer.from(fs.readFileSync(archivePath)); damaged[1000] ^= 1;
        await page.locator("#archive").setInputFiles({name:"changed.zip",mimeType:"application/zip",buffer:damaged});
        await until(() => /SHA-256/.test(document.querySelector("#status").textContent));
        assert.equal(await page.isEnabled("#start"), false);
    });

    await test("rule 1: the archive is complete, Apogee is named and VENDOR.DOC is readable", async () => {
        const zip = fs.readFileSync(archivePath);
        assert.equal(crypto.createHash("sha256").update(zip).digest("hex"), vector.archive_sha256);
        await page.goto(url);
        await page.locator("#archive").setInputFiles(archivePath);
        await page.waitForSelector("#start:enabled");
        assert.match(await page.textContent("body"), /Apogee/);
        await page.click("#vendor summary");
        await until(() => /BY COPYING, USING OR DISTRIBUTING/.test(document.querySelector("#vendorText").textContent));
    });

    await test("rule 1: the unpacked files have the sizes of VENDOR.DOC", async () => {
        await boot();
        for (const [name, bytes] of Object.entries(vector.files))
            assert.equal(await page.evaluate(n => WolfLab.fileSize(n), name), bytes, name);
        await shot("launcher");
    });

    await test("rule 2: the tile leads to level 1 with full health and 8 bullets", async () => {
        await openTile();
        await newGame();
        const s = await state();
        assert.deepEqual([s.level, s.health, s.ammo], [0, vector.start.health, vector.start.ammo]);
        await shot("level1");
    });

    await test("rule 2: the player walks, turns and shoots", async () => {
        const before = await state();
        await page.keyboard.press("Space", {delay: 120});
        await page.waitForTimeout(900);
        assert.equal((await state()).ammo, before.ammo - 1);
        await hold("ArrowUp", 900);
        const after = await state();
        assert.ok(Math.hypot(after.x - before.x, after.y - before.y) > 0.5, "did not walk");
        const angle = after.angle;
        await hold("ArrowRight", 400);
        assert.notEqual((await state()).angle, angle);
        await hold("ArrowLeft", 400);
    });

    await test("rule 4: music and effects are heard and follow the volume", async () => {
        await until(() => WolfLab.state().peak > 0.01);
        // PULSE, the quick settings of PocketOS: first the volume bar, then its MUTE tile.
        const area = await page.locator("#screen").boundingBox();
        const tap = async (x, y) => {
            await page.mouse.click(area.x + area.width * x, area.y + area.height * y, {delay: 60});
            await page.waitForTimeout(400);
        };
        await page.click("#pulse");
        await until(() => WolfLab.state().mode === "pulse");
        await page.waitForTimeout(900);
        Object.assign(area, await page.locator("#screen").boundingBox());
        const before = (await state()).gain;
        await tap(0.3, 0.32);
        const lower = (await state()).gain;
        assert.ok(lower > 0 && lower < before, "volume " + before + " to " + lower);
        await tap(0.15, 0.68);
        assert.equal((await state()).gain, 0);
        await tap(0.15, 0.68);
        assert.equal((await state()).gain, lower);
        await page.click("#pulse");
        await until(() => WolfLab.state().mode === "wolf");
    });

    await test("rule 3: HOME stops the clock and the sound, and the game continues", async () => {
        await page.click("#home");
        await until(() => WolfLab.state().mode === "launcher");
        const a = await state();
        await page.waitForTimeout(1500);
        const b = await state();
        assert.equal(b.clock, a.clock);
        assert.equal(b.mixed, a.mixed);
        await openTile();
        await page.waitForTimeout(500);
        const c = await state();
        assert.ok(c.playing && c.clock > b.clock && c.mixed > b.mixed);
        assert.deepEqual([c.level, Math.round(c.x), Math.round(c.y)], [a.level, Math.round(a.x), Math.round(a.y)]);
    });

    await test("rule 3: clicking outside the page pauses the game until a click", async () => {
        const a = await state();
        await page.evaluate(() => window.dispatchEvent(new Event("blur")));
        await page.waitForSelector("#paused", {state: "visible"});
        await page.waitForTimeout(200);
        const b = await state();
        await page.waitForTimeout(2000);
        assert.equal((await state()).mixed, b.mixed, "sound went on");
        await shot("paused");
        await page.click("#paused");
        await page.waitForTimeout(400);
        const c = await state();
        assert.ok(c.playing && c.mixed > b.mixed, "did not continue");
        assert.ok(c.clock - a.clock < 1500, "the clock ran on: " + (c.clock - a.clock));
        assert.equal(await page.isVisible("#paused"), false);
    });

    await test("rule 2: touch buttons work and a door opens", async () => {
        const doors = (await state()).doors;
        // Level 1: the cell's door lies straight ahead of the start, facing east.
        for (let i = 0; i < 12 && (await state()).doors === doors; ++i) {
            const button = await page.locator('[data-key="ArrowUp"]').boundingBox();
            await page.mouse.move(button.x + 10, button.y + 10);
            await page.mouse.down();
            await page.waitForTimeout(350);
            await page.mouse.up();
            await page.click('[data-key="KeyE"]', {delay: 120});
            await page.waitForTimeout(250);
        }
        assert.ok((await state()).doors > doors, "no door opened");
        await page.waitForTimeout(900);
        await shot("door");
    });

    let saved;
    await test("rule 5: a saved game is still there after a reload", async () => {
        await page.keyboard.press("Escape", {delay: 120});
        await until(() => WolfLab.state().menu);
        await page.waitForTimeout(700);
        await chooseLine("ss");     // Sound, then Save Game
        await page.keyboard.press("Enter", {delay: 110});
        await page.waitForTimeout(400);
        for (const letter of "wasd") { await page.keyboard.press(letter, {delay: 110}); await page.waitForTimeout(120); }
        await shot("save");
        await page.keyboard.press("Enter", {delay: 110});
        await until(() => WolfLab.saves().length === 1);
        saved = await page.evaluate(() => WolfLab.saves());
        await page.waitForTimeout(1500);
        await boot();
        assert.deepEqual(await page.evaluate(() => WolfLab.saves()), saved);
        assert.match(await page.evaluate(() => WolfLab.saveName(WolfLab.saves()[0])), /wasd$/i);

        // And it can be loaded: the bullet that was fired is still gone.
        await openTile();
        await toMenu();
        await chooseLine("l");
        await page.keyboard.press("Enter", {delay: 110});
        await until(() => WolfLab.state().playing);
        await page.waitForTimeout(4500);
        assert.equal((await state()).ammo, vector.start.ammo - 1);
    });

    await test("rule 6: Quit returns to the start page", async () => {
        await toMenu();
        await chooseLine("q");
        await shot("quit");
        await page.keyboard.press("y", {delay: 110});
        await page.waitForSelector("#start:enabled", {state: "visible"});
    });

    await test("rule 5: forgetting the local ZIP does not erase saved games", async () => {
        await page.click("#forgetArchive");
        await until(() => !document.querySelector("#archive").disabled);
        assert.equal(await page.isEnabled("#start"), false);
        await page.reload();
        await until(() => !document.querySelector("#archive").disabled);
        assert.equal(await page.isEnabled("#start"), false);
        await page.locator("#archive").setInputFiles(archivePath);
        await page.waitForSelector("#start:enabled");
        assert.deepEqual(await page.evaluate(() => WolfLab.saves()), saved);
    });

    await test("always true: pinned sources are unmodified and no game data is in the repository", async () => {
        for (const name of ["pocketos", "intenseflow", "sdl3"])
            assert.equal(execFileSync("git", ["-C", path.join(ROOT, "vendor", name), "status", "--porcelain", "-uno"], {encoding: "utf8"}), "", name);
        const tracked = execFileSync("git", ["-C", ROOT, "ls-files"], {encoding: "utf8"});
        assert.doesNotMatch(tracked, /1wolf14|\.wl1|\.shr$/im);
        assert.deepEqual(errors, []);
    });

    for (let rule = 1; rule <= 6; ++rule)
        assert.ok(results.some(r => r.name.startsWith("rule " + rule + ":")), "no test for rule " + rule);
    await browser.close();
    server.close();
    const failed = results.filter(r => !r.ok).length;
    console.log(results.length - failed + " passed, " + failed + " failed");
    process.exit(failed ? 1 : 0);
})().catch(error => { console.error(error); process.exit(1); });
