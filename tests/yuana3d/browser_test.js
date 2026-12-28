//
//  PocketOS Labs - YUANA 3D - the finished page in a real browser
//
//  node tests/yuana3d/browser_test.js [picture folder]
//

"use strict";
const fs = require("fs"), path = require("path"), { pathToFileURL } = require("url");
const { chromium } = require("playwright");

const ROOT = path.join(__dirname, "../..");
const PAGE = pathToFileURL(path.join(ROOT, "build/yuana3d/web/index.html")).href;
const PICTURES = process.argv[2] || path.join(ROOT, "build/yuana3d/browser");
const TITLE = 0, RUN = 1, PAUSED = 2, CHOICE = 5, WALK = 6;

const check = (good, text) => {
    if (!good) throw new Error("FAILED: " + text);
    console.log("PASS " + text);
};

// A page that keeps a list of everything that went wrong in it.
async function open(context) {
    const page = await context.newPage();
    page.wrong = [];
    page.on("pageerror", error => page.wrong.push(String(error)));
    page.on("console", message => { if (message.type() === "error") page.wrong.push(message.text()); });
    page.on("request", request => { if (!/^(file|data|blob):/.test(request.url())) page.wrong.push("asks the network: " + request.url()); });
    await page.goto(PAGE);
    await page.waitForFunction(() => window.yuana3d);
    // PocketOS starts first and then opens the game.
    await page.waitForFunction(() => yuana3d.engine._yuana3d_home_state() === 0);
    await until(page, TITLE);
    await page.waitForTimeout(300);
    return page;
}

const ask = (page, name, ...given) => page.evaluate(([name, given]) => yuana3d.engine["_yuana3d_" + name](...given), [name, given]);
const until = (page, wanted) => page.waitForFunction(wanted => yuana3d.engine._yuana3d_screen() === wanted, wanted);
const place = async page => [await ask(page, "walk", 0), await ask(page, "walk", 2)];
const far = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
// How far the camera turned, the short way round.
const turn = (from, to) => Math.atan2(Math.sin(to - from), Math.cos(to - from));

async function main() {
    fs.mkdirSync(PICTURES, { recursive: true });
    const browser = await chromium.launch({ channel: process.env.CHANNEL, args: ["--autoplay-policy=user-gesture-required"] });
    const picture = (page, name) => page.screenshot({ path: path.join(PICTURES, name + ".png") });
    const pages = [];

    {   // Keys, sound and a gamepad.
        const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
        const page = await open(context);
        pages.push(page);
        await picture(page, "title");
        await page.keyboard.press("Space", { delay: 80 });
        await until(page, CHOICE);
        await page.waitForTimeout(200);
        await page.keyboard.press("Enter", { delay: 80 });
        await until(page, WALK);
        const start = await place(page);
        await page.keyboard.down("ArrowUp");
        await page.waitForTimeout(700);
        await page.keyboard.up("ArrowUp");
        check(far(start, await place(page)) > 1000, "the arrow key walks");

        const looked = await ask(page, "turned");
        await page.keyboard.down("KeyE");
        await page.waitForTimeout(500);
        await page.keyboard.up("KeyE");
        check(turn(looked, await ask(page, "turned")) > 0.3, "a key turns the camera");
        await picture(page, "level");

        const sound = await page.evaluate(async () => {
            const ear = yuana3d.audio.createAnalyser(), heard = new Float32Array(ear.fftSize);
            yuana3d.speaker.bus = ear;
            let most = 0;
            for (let i = 0; i < 30; ++i) {
                await new Promise(done => setTimeout(done, 30));
                ear.getFloatTimeDomainData(heard);
                for (const value of heard) most = Math.max(most, Math.abs(value));
            }
            return { state: yuana3d.audio.state, most };
        });
        check(sound.state === "running" && sound.most > 0.02 && sound.most <= 1, "music reaches the speaker: " + sound.most.toFixed(2));

        const pad = (axes, pressed) => page.evaluate(([axes, pressed]) => {
            const buttons = Array.from({ length: 17 }, (_, i) => ({ pressed: i === pressed }));
            navigator.getGamepads = () => [null, { connected: true, mapping: "standard", axes, buttons }];
        }, [axes, pressed]);
        const before = await ask(page, "turned");
        await pad([0, 0, -1, 0], -1);
        await page.waitForTimeout(400);
        await pad([0, 0, 0, 0], -1);
        check(turn(before, await ask(page, "turned")) < -0.3, "the right stick turns the camera");
        await pad([0, 0, 0, 0], 9);
        await until(page, PAUSED);
        check(true, "a gamepad pauses");
        await context.close();
    }

    {   // Leaving the page.
        const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
        const page = await open(context);
        pages.push(page);
        await page.keyboard.press("Space", { delay: 80 });
        await until(page, CHOICE);
        await page.waitForTimeout(200);
        await page.keyboard.press("Enter", { delay: 80 });
        await until(page, WALK);
        await page.evaluate(() => window.dispatchEvent(new Event("blur")));
        await until(page, PAUSED);
        check(true, "leaving the page pauses");
        await context.close();
    }

    // Fingers on a phone: every card, two thumbs, and the camera.
    for (let card = 0; card < 4; ++card) {
        const context = await browser.newContext({ viewport: { width: 844, height: 390 }, hasTouch: true, isMobile: true, deviceScaleFactor: 2 });
        const page = await open(context);
        pages.push(page);
        const touch = await context.newCDPSession(page);
        const box = await page.locator("#screen").boundingBox();
        const unit = Math.min(box.width, box.height) / 540, wide = box.width / unit, high = box.height / unit;
        const at = (id, x, y) => ({ id, x: box.x + x * unit, y: box.y + y * unit });
        const send = (type, ...touchPoints) => touch.send("Input.dispatchTouchEvent", { type, touchPoints });
        const tap = async (x, y) => {
            await send("touchStart", at(9, x, y));
            await page.waitForTimeout(80);
            await send("touchEnd");
        };
        await tap(wide / 2, high / 2);
        await until(page, CHOICE);
        await page.waitForTimeout(200);
        await tap(wide / 2 + (card % 2 ? 120 : -120), Math.max(130, high / 2 - 120) + (card >> 1) * 126 + 52);
        await until(page, card < 3 ? WALK : RUN);
        check(card === 3 || await ask(page, "level") === card, "a finger opens level " + (card + 1));
        await page.waitForTimeout(300);
        await picture(page, "phone-" + (card + 1));

        if (card === 0) {
            const start = await place(page), ground = await ask(page, "walk", 1);
            await send("touchStart", at(1, 150, high - 130));
            await page.waitForTimeout(100);
            await send("touchMove", at(1, 150, high - 230));
            await page.waitForTimeout(400);
            await send("touchStart", at(1, 150, high - 230), at(2, wide - 76, high - 98));
            await page.waitForTimeout(200);
            const up = await ask(page, "walk", 1);
            await send("touchEnd");
            check(far(start, await place(page)) > 800 && up > ground + 300, "one thumb walks while the other jumps");

            await page.waitForTimeout(1000);
            const looked = await ask(page, "turned"), x = wide * 0.75, y = high * 0.4;
            await send("touchStart", at(3, x, y));
            for (let i = 1; i <= 10; ++i) {
                await send("touchMove", at(3, x - 20 * i, y));
                await page.waitForTimeout(16);
            }
            await page.waitForTimeout(100);
            check(turn(looked, await ask(page, "turned")) > 0.5, "a finger on the right turns the camera");
            await send("touchEnd");
            const inside = await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth && document.documentElement.scrollHeight <= innerHeight);
            check(inside, "the page does not scroll on a phone");
        }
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
