//
//  PocketOS Labs - YUANA - the finished page in a real browser
//
//  node tests/yuana/browser_test.js [picture folder]
//

"use strict";
const fs = require("fs"), path = require("path"), { pathToFileURL } = require("url");
const { chromium } = require("playwright");

const ROOT = path.join(__dirname, "../..");
const PAGE = pathToFileURL(path.join(ROOT, "build/yuana/web/index.html")).href;
const PICTURES = process.argv[2] || path.join(ROOT, "build/yuana/browser");
const ROUTES = fs.readFileSync(path.join(__dirname, "routes.h"), "utf8").split("{").pop().split('",')
    .map(route => [...route.matchAll(/"?([a-h]+)"?/g)].map(found => found[1]).join("")).filter(route => route.length > 100);
const TITLE = 1, MAP = 2, PLAY = 3, PAUSED = 4, WON = 5;

if (ROUTES.length !== 13) throw new Error("routes.h does not hold thirteen routes");

const check = (good, text) => {
    if (!good) throw new Error("FAILED: " + text);
    console.log("PASS " + text);
};

// A page that keeps a list of everything that went wrong in it.
async function open(context, before) {
    const page = await context.newPage();
    page.wrong = [];
    page.on("pageerror", error => page.wrong.push(String(error)));
    page.on("console", message => { if (message.type() === "error") page.wrong.push(message.text()); });
    page.on("request", request => { if (!/^(file|data|blob):/.test(request.url())) page.wrong.push("asks the network: " + request.url()); });
    if (before) await page.addInitScript(before);
    await page.goto(PAGE);
    await page.waitForFunction(() => window.yuana);
    return page;
}

const screen = page => page.evaluate(() => yuana.engine._yuana_screen());
const until = (page, wanted) => page.waitForFunction(wanted => yuana.engine._yuana_screen() === wanted, wanted);
const x = page => page.evaluate(() => yuana.engine._yuana_x());

// The clock stands still for the page; the test turns it itself, as fast as it can.
const holdClock = () => { window.requestAnimationFrame = () => 0; };
const playRoute = (page, route) => page.evaluate(route => {
    const e = yuana.engine;
    let now = 0;
    const tick = () => e._yuana_step(now += 16);
    const key = (code, down) => e._yuana_key(code, down);
    const press = code => { key(code, 1); tick(); tick(); key(code, 0); tick(); tick(); };
    for (let i = 0; i < 2000 && e._yuana_screen() !== 1; ++i) tick();
    press(44);
    key(40, 1);
    for (let i = 0; i < 5 && e._yuana_screen() !== 3; ++i) tick();
    key(40, 0);
    if (e._yuana_screen() !== 3 || e._yuana_game_steps() !== 0) return "did not start";

    let held = 0;
    for (const sign of route)
        for (let i = 0; i < 6 && e._yuana_screen() === 3; ++i) {
            const next = sign.charCodeAt(0) - 97;
            [80, 79, 44].forEach((code, bit) => { if ((next ^ held) >> bit & 1) key(code, next >> bit & 1); });
            held = next;
            const before = e._yuana_game_steps();
            for (let guard = 0; guard < 5 && e._yuana_game_steps() === before && e._yuana_screen() === 3; ++guard) tick();
        }
    return { screen: e._yuana_screen(), steps: e._yuana_game_steps(), failed: e._yuana_save_failed() };
}, route);

async function main() {
    fs.mkdirSync(PICTURES, { recursive: true });
    const browser = await chromium.launch({ args: ["--autoplay-policy=user-gesture-required"] });
    const picture = (page, name) => page.screenshot({ path: path.join(PICTURES, name + ".png") });
    const pages = [];

    {   // Keyboard, sound, speed.
        const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
        const page = await open(context);
        pages.push(page);
        await until(page, TITLE);
        await picture(page, "title");
        await page.keyboard.press("Space");
        await until(page, MAP);
        await page.keyboard.press("Enter");
        await until(page, PLAY);
        const start = await x(page);
        const from = await page.evaluate(() => [performance.now(), yuana.engine._yuana_game_steps()]);
        await page.keyboard.down("ArrowRight");
        await page.waitForTimeout(700);
        await page.keyboard.up("ArrowRight");
        const to = await page.evaluate(() => [performance.now(), yuana.engine._yuana_game_steps()]);
        await picture(page, "play");
        check(await x(page) > start + 60, "the arrow key walks");
        const speed = (to[1] - from[1]) / (to[0] - from[0]) * 1000;
        check(speed > 45 && speed < 66, "about 60 steps per second: " + speed.toFixed(1));

        const sound = await page.evaluate(async () => {
            const ear = yuana.audio.createAnalyser(), heard = new Float32Array(ear.fftSize);
            yuana.speaker.bus = ear;
            let most = 0;
            for (let i = 0; i < 30; ++i) {
                await new Promise(done => setTimeout(done, 30));
                ear.getFloatTimeDomainData(heard);
                for (const value of heard) most = Math.max(most, Math.abs(value));
            }
            return { state: yuana.audio.state, most };
        });
        check(sound.state === "running" && sound.most > 0.02 && sound.most <= 1, "music reaches the speaker: " + sound.most.toFixed(2));

        // A gamepad, as browsers describe it: button 15 is right, 9 is start.
        const pad = pressed => page.evaluate(pressed => {
            const buttons = Array.from({ length: 17 }, (_, i) => ({ pressed: i === pressed }));
            navigator.getGamepads = () => [null, { connected: true, mapping: "standard", axes: [0, 0, 0, 0], buttons }];
        }, pressed);
        const stood = await x(page);
        await pad(15);
        await page.waitForTimeout(400);
        await pad(9);
        await until(page, PAUSED);
        check(await x(page) > stood + 30, "a gamepad walks and pauses");
        await pad(-1);
        await page.waitForTimeout(100);
        await pad(0);
        await until(page, PLAY);
        await pad(-1);

        // Command on a Mac hides the end of other keys.
        await page.keyboard.down("ArrowRight");
        await page.keyboard.down("Meta");
        await page.waitForTimeout(500);
        const still = await x(page);
        await page.waitForTimeout(200);
        check(await x(page) === still, "no key stays down behind Command");
        await page.keyboard.up("Meta");
        await page.keyboard.up("ArrowRight");

        await page.keyboard.down("ArrowRight");
        await page.evaluate(() => window.dispatchEvent(new Event("blur")));
        await until(page, PAUSED);
        await page.keyboard.up("ArrowRight");
        check(true, "leaving the page pauses");
        await context.close();
    }

    {   // A phone: two fingers at once.
        const context = await browser.newContext({ viewport: { width: 844, height: 390 }, hasTouch: true, isMobile: true, deviceScaleFactor: 2 });
        const page = await open(context);
        pages.push(page);
        const touch = await context.newCDPSession(page);
        const box = await page.locator("#screen").boundingBox();
        const at = (id, px, py) => ({ id, x: box.x + px * box.width / 1280, y: box.y + py * box.height / 720 });
        const send = (type, ...touchPoints) => touch.send("Input.dispatchTouchEvent", { type, touchPoints });
        const tap = async (px, py) => {
            await send("touchStart", at(9, px, py));
            await page.waitForTimeout(80);
            await send("touchEnd");
        };
        await until(page, TITLE);
        await tap(640, 500);
        await until(page, MAP);
        await page.waitForTimeout(200);
        await tap(165, 215); // Palm Beach.
        await until(page, PLAY);
        await page.waitForTimeout(100);
        const start = await x(page), ground = await page.evaluate(() => yuana.engine._yuana_y());
        const right = at(1, 275, 620), jump = at(2, 1160, 610);
        await send("touchStart", right);
        await page.waitForTimeout(250);
        await send("touchStart", right, jump);
        await page.waitForTimeout(200);
        const high = await page.evaluate(() => yuana.engine._yuana_y());
        await picture(page, "phone");
        await send("touchEnd");
        check(await x(page) > start + 40 && high < ground - 40, "one finger walks while the other jumps");
        const inside = await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth && document.documentElement.scrollHeight <= innerHeight);
        check(inside, "the page does not scroll on a phone");
        await context.close();
    }

    {   // The same route as in the native test, then a new visit.
        const context = await browser.newContext();
        const page = await open(context, holdClock);
        pages.push(page);
        const result = await playRoute(page, ROUTES[0]);
        check(result.screen === WON && !result.failed, "the recorded route also wins in WebAssembly: " + JSON.stringify(result));
        const again = await open(context);
        pages.push(again);
        await until(again, TITLE);
        check(await again.evaluate(() => yuana.engine._yuana_finished(0) === 1 && yuana.engine._yuana_finished(1) === 0), "the next visit knows what was finished");

        // Two windows at once: what one saves, the other keeps.
        const late = await context.newPage();
        await late.addInitScript(holdClock);
        await late.goto(PAGE);
        await late.waitForFunction(() => window.yuana);
        await again.evaluate(() => { // As if this window finished level 2 with one flower.
            const bytes = [89, 85, 2, 135, 129, ...Array(11).fill(0)];
            bytes.push(bytes.reduce((sum, byte) => (sum * 31 + byte) & 255, 0));
            localStorage.setItem("yuana.save", JSON.stringify(bytes));
        });
        await late.waitForTimeout(300);
        const second = await playRoute(late, ROUTES[0]);
        const kept = await late.evaluate(() => JSON.parse(localStorage.getItem("yuana.save")));
        check(second.screen === WON && kept[3] === 135 && kept[4] === 129, "two windows do not wipe each other's progress: " + kept);
        await context.close();
    }

    {   // Somebody who played version 1.0: four levels, the first two finished.
        const context = await browser.newContext();
        const page = await open(context, () => {
            const bytes = [89, 85, 1, 135, 133, 0, 0];
            bytes.push(bytes.reduce((sum, byte) => (sum * 31 + byte) & 255, 0));
            localStorage.setItem("yuana.save", JSON.stringify(bytes));
        });
        pages.push(page);
        await until(page, TITLE);
        const done = await page.evaluate(() => Array.from({ length: 13 }, (_, n) => yuana.engine._yuana_finished(n)).join(""));
        check(done === "1001000000000", "progress of version 1.0 is still there: " + done);
        await page.keyboard.press("Space");
        await until(page, MAP);
        await page.waitForTimeout(200);
        await picture(page, "map");
        await context.close();
    }

    {   // A browser that keeps nothing.
        const context = await browser.newContext();
        const page = await open(context, () => {
            window.requestAnimationFrame = () => 0;
            Storage.prototype.setItem = () => { throw new Error("full"); };
            Storage.prototype.getItem = () => { throw new Error("closed"); };
        });
        pages.push(page);
        const result = await playRoute(page, ROUTES[0]);
        check(result.screen === WON && result.failed === 1, "without storage the game still works and says so");
        await context.close();
    }

    const wrong = pages.flatMap(page => page.wrong);
    check(!wrong.length, "no errors and no network" + (wrong.length ? ": " + wrong.join("; ") : ""));
    await browser.close();
}

main().catch(error => {
    console.error(error.message || error);
    process.exit(1);
});
