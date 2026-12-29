//
//  PocketOS Labs - HELLYARD - the finished page in a real browser
//
//  node tests/hellyard/browser_test.js [picture folder]
//

"use strict";
const fs = require("fs"), path = require("path"), { pathToFileURL } = require("url");
const { chromium } = require("playwright");

const ROOT = path.join(__dirname, "../..");
const PAGE = pathToFileURL(path.join(ROOT, "build/hellyard/web/index.html")).href;
const PICTURES = process.argv[2] || path.join(ROOT, "build/hellyard/browser");
const TITLE = 0, LEVEL = 1, INVITE = 2, FIGHT = 3, PAUSED = 4, ALONE = 6, HERO = 8, FIELD = 9;
const X = 0, Z = 2, BULLETS = 5, WEAPON = 7;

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
    await page.waitForFunction(() => window.hellyard);
    await page.waitForFunction(() => hellyard.engine._hellyard_home_state() === 0);
    await until(page, TITLE);
    await page.waitForTimeout(900);
    return page;
}

const ask = (page, name, ...given) => page.evaluate(([name, given]) => hellyard.engine["_hellyard_" + name](...given), [name, given]);
const until = (page, wanted) => page.waitForFunction(wanted => hellyard.engine._hellyard_screen() === wanted, wanted, { timeout: 20000 });
// A slow computer does the same, only later: wait for it, not for a fixed time.
const soon = async (page, good) => { for (let i = 0; i < 80; ++i) { if (await good()) return true; await page.waitForTimeout(100); } return false; };
const press = async (page, key) => { await page.keyboard.press(key, { delay: 80 }); await page.waitForTimeout(120); };
const place = async page => [await ask(page, "fighter", await ask(page, "me"), X), await ask(page, "fighter", await ask(page, "me"), Z)];
const far = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
const turned = (from, to) => ((to - from + 98304) & 65535) - 32768;

// From the heroes on, with the field that was chosen before.
const agree = async (page, wanted) => { await press(page, "Enter"); await until(page, FIELD); await press(page, "Enter"); await until(page, wanted); };
const field_here = (page, wanted) => page.waitForFunction(wanted => hellyard.engine._hellyard_field_here() === wanted && hellyard.engine._hellyard_wanted_field() < 0, wanted, { timeout: 20000 });

async function main() {
    fs.mkdirSync(PICTURES, { recursive: true });
    const browser = await chromium.launch({ channel: process.env.CHANNEL, args: ["--autoplay-policy=user-gesture-required"] });
    const picture = (page, name) => page.screenshot({ path: path.join(PICTURES, name + ".png") });
    const pages = [];

    {   // Mouse, keys and sound.
        const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
        const page = await open(context);
        pages.push(page);
        await picture(page, "title");
        check(await page.evaluate(() => hellyard.yardGiven), "the picture of the yard is that of this arena");
        await press(page, "Enter");
        await until(page, HERO);
        await press(page, "ArrowDown");
        await press(page, "ArrowDown");
        await page.waitForTimeout(400);
        await picture(page, "hero");
        await agree(page, LEVEL);
        await press(page, "ArrowUp");
        await press(page, "Enter");
        await until(page, FIGHT);
        const start = await place(page);
        await page.keyboard.down("KeyW");
        const walked = await soon(page, async () => far(start, await place(page)) > 800);
        await page.keyboard.up("KeyW");
        check(walked, "W walks");
        await page.mouse.move(640, 400);
        await page.mouse.down();
        await page.mouse.up();
        const yaw = await ask(page, "yaw");
        check(await page.evaluate(() => document.pointerLockElement === document.querySelector("canvas")), "the game holds the mouse");
        // Moves are sent as events: Chromium 131 without a screen makes a held mouse jump 700 pixels there and back at every move.
        await page.evaluate(() => {
            for (let i = 0; i < 6; ++i)
                document.querySelector("canvas").dispatchEvent(new PointerEvent("pointermove", { pointerType: "mouse", movementX: 20, bubbles: true }));
        });
        check(await soon(page, async () => turned(yaw, await ask(page, "yaw")) > 1000), "the mouse aims");
        await press(page, "Digit2");
        await soon(page, async () => await ask(page, "fighter", 0, WEAPON) === 1);
        const full = await ask(page, "fighter", 0, BULLETS);
        await page.mouse.down();
        const shot = await soon(page, async () => await ask(page, "fighter", 0, BULLETS) < full - 3);
        await picture(page, "shooting");
        await page.mouse.up();
        if (!shot) console.log("     " + JSON.stringify(await page.evaluate(() => [0, 1, 2, 3, 4, 5, 6, 7].map(n => hellyard.engine._hellyard_fighter(0, n)))) + " after " + await ask(page, "steps") + " steps, bullets were " + full);
        check(shot, "the mouse button shoots");

        const before = await ask(page, "fighter", 0, BULLETS), looked = await ask(page, "yaw");
        await page.keyboard.down("Enter");
        await page.keyboard.down("ArrowRight");
        const both = await soon(page, async () => await ask(page, "fighter", 0, BULLETS) < before - 3 && await ask(page, "yaw") !== looked);
        await page.keyboard.up("ArrowRight");
        await page.keyboard.up("Enter");
        check(both, "without a mouse: arrows aim, Enter shoots");

        const sound = await page.evaluate(async () => {
            const ear = hellyard.audio.createAnalyser(), heard = new Float32Array(ear.fftSize);
            hellyard.speaker.bus = ear;
            let most = 0;
            for (let i = 0; i < 40; ++i) {
                await new Promise(done => setTimeout(done, 30));
                ear.getFloatTimeDomainData(heard);
                for (const value of heard) most = Math.max(most, Math.abs(value));
            }
            return { state: hellyard.audio.state, most };
        });
        check(sound.state === "running" && sound.most > 0.02 && sound.most <= 1, "music reaches the speaker: " + sound.most.toFixed(2));

        const speed = await page.evaluate(() => new Promise(done => {
            const from = performance.now(), steps = hellyard.engine._hellyard_steps();
            let count = 0;
            const next = () => ++count < 120 ? requestAnimationFrame(next) : done({ pictures: count * 1000 / (performance.now() - from), steps: (hellyard.engine._hellyard_steps() - steps) * 1000 / (performance.now() - from), detail: hellyard.engine._hellyard_detail() });
            requestAnimationFrame(next);
        }));
        console.log(`     ${speed.pictures.toFixed(0)} pictures and ${speed.steps.toFixed(0)} steps a second, detail ${speed.detail}%`);
        await page.evaluate(() => window.dispatchEvent(new Event("blur")));
        await until(page, PAUSED);
        check(true, "leaving the window pauses");
        await picture(page, "pause");
        await context.close();
    }

    {   // Each field, with its own picture from the page.
        const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
        const page = await open(context);
        pages.push(page);
        await press(page, "Enter");
        await until(page, HERO);
        await press(page, "Enter");
        await until(page, FIELD);
        const times = [];
        for (let number = 1; number < 5; ++number) {
            const from = Date.now();
            await page.keyboard.press("ArrowDown", { delay: 60 });
            await field_here(page, number);
            times.push(((Date.now() - from) / 1000).toFixed(1));
            check(await page.evaluate(() => hellyard.fieldGiven), "the picture of field " + number + " is that of its arena");
            await page.waitForTimeout(900);
            await picture(page, "field" + number);
        }
        // And back to the refinery, which has its picture too.
        for (let number = 0; number < 4; ++number) await page.keyboard.press("ArrowUp", { delay: 40 });
        await field_here(page, 0);
        check(await page.evaluate(() => hellyard.fieldGiven), "back in the refinery, with its picture");
        await page.waitForTimeout(600);
        await picture(page, "field0");
        await page.keyboard.press("ArrowDown", { delay: 60 });
        console.log("     A field came after " + times.join(", ") + " seconds");
        await press(page, "Enter");
        await until(page, LEVEL);
        await press(page, "Enter");
        await until(page, FIGHT);
        await page.waitForTimeout(700);
        await picture(page, "field-fight");
        await context.close();
    }

    {   // Fingers on a phone.
        const context = await browser.newContext({ viewport: { width: 844, height: 390 }, hasTouch: true, isMobile: true, deviceScaleFactor: 2 });
        const page = await open(context);
        pages.push(page);
        let box, unit;
        const measure = async () => { box = await page.locator("#screen").boundingBox(), unit = box.height / 540; };
        await measure();
        const at = (x, y) => ({ x: box.x + (x < 0 ? box.width + x * unit : x * unit), y: box.y + (y < 0 ? box.height + y * unit : y * unit) });
        const devtools = await context.newCDPSession(page);
        const touch = (type, ...points) => devtools.send("Input.dispatchTouchEvent", { type, touchPoints: points.map(([id, x, y]) => ({ id, ...at(x, y) })) });
        const tap = async (x, y) => { await touch("touchStart", [9, x, y]); await page.waitForTimeout(80); await touch("touchEnd"); await page.waitForTimeout(150); };
        const middle = box.width / unit / 2;
        await tap(middle, 290);
        await until(page, HERO);
        await tap(180, 138 + 70 * 3); // The last hero, and then the button below.
        await picture(page, "phone-hero");
        await tap(180, 138 + 70 * 4);
        await until(page, FIELD);
        await tap(180, 133 + 60 * 3); // A field, and then the button below.
        await picture(page, "phone-field");
        await tap(180, 133 + 60 * 5);
        await until(page, LEVEL);
        await tap(middle, 260);
        await until(page, FIGHT);
        await page.waitForTimeout(200);
        await measure(); // The buttons above the game are gone now.
        const start = await place(page), yaw = await ask(page, "yaw");
        await touch("touchStart", [1, 120, -120]);
        await touch("touchMove", [1, 120, -180]);
        await touch("touchStart", [1, 120, -180], [2, middle + 100, 250]);
        await touch("touchMove", [1, 120, -180], [2, middle + 200, 250]);
        const moves = await soon(page, async () => far(start, await place(page)) > 800 && turned(yaw, await ask(page, "yaw")) > 1500);
        await picture(page, "phone");
        await touch("touchEnd");
        check(moves, "one thumb walks while the other aims");
        check(await page.locator("#arcade-controls").isHidden(), "a phone gets its whole screen in a fight");
        await tap(-41, 41);
        await until(page, PAUSED);
        await page.waitForTimeout(200);
        check(await page.locator("#arcade-controls").isVisible(), "and the buttons back in the pause");
        await context.close();
    }

    {   // Two people, on two pages, with the codes that they send each other.
        const context = await browser.newContext({ viewport: { width: 960, height: 600 } });
        const one = await open(context), other = await open(context);
        pages.push(one, other);
        for (const page of [one, other]) {
            await page.bringToFront();
            await press(page, "ArrowDown");
            await press(page, "Enter");
            await until(page, HERO);
            if (page === other) for (let i = 0; i < 3; ++i) await press(page, "ArrowDown");
            await agree(page, INVITE);
            await page.evaluate(() => document.getElementById("have").click());
            check(await page.locator("#step-paste").isHidden(), "the tap that opens the invitation presses nothing in it");
            await page.waitForTimeout(600);
            await page.click("#codes");
            await page.locator("input[value=near]").check();
        }
        await picture(other, "invite");
        await one.bringToFront();
        await one.click("#make");
        await one.waitForSelector("#mine", { state: "visible" });
        const code = await one.inputValue("#mine");
        check(/^HY1-[\w-]+-[a-z0-9]{5}-END$/.test(code), `an invitation of ${code.length} letters`);
        await picture(one, "code");
        await other.bringToFront();
        await other.click("#have");
        await other.fill("#given", code.slice(0, -9));
        await other.click("#accept");
        await other.waitForFunction(() => /not complete/.test(document.getElementById("link-note").textContent));
        check(true, "half a code is refused");
        await other.fill("#given", "Come and fight! " + code.slice(0, 40) + "\n" + code.slice(40) + " see you there");
        await other.click("#accept");
        await other.waitForSelector("#mine", { state: "visible" });
        const answer = await other.inputValue("#mine");
        // A person needs time to send it back.
        const patience = Number(process.env.PATIENCE || 3);
        await one.waitForTimeout(patience * 1000);
        await one.bringToFront();
        await one.fill("#theirs", answer);
        await one.click("#connect");
        await one.click("#connect", { timeout: 1000 }).catch(() => {}); // Impatient people press twice.
        await Promise.all([until(one, FIGHT), until(other, FIGHT)].map(p => p.catch(() => {})));
        for (const page of [one, other]) check(await ask(page, "together") === 1, `connected after ${patience} seconds of waiting`);
        // The page at the back pauses, but the fight goes on.
        await one.waitForFunction(() => hellyard.engine._hellyard_link_state() === 2, null, { timeout: 10000 });
        const steps = [await ask(one, "steps"), await ask(other, "steps")];
        await one.waitForTimeout(2000);
        const later = async () => [await ask(one, "steps") - steps[0], await ask(other, "steps") - steps[1]];
        console.log(`     Two seconds of fighting: ${(await later()).join(" and ")} steps`);
        check(await soon(one, async () => Math.min(...await later()) > 80), "both pages fight on");
        const start = await place(one);
        await one.keyboard.down("KeyW");
        const went = await soon(one, async () => far(start, await place(one)) > 800);
        await one.keyboard.up("KeyW");
        check(went && await soon(one, async () => Math.abs(await ask(other, "fighter", 0, X) - await ask(one, "fighter", 0, X)) < 50), "the other page sees the walk");
        await picture(one, "together");
        await other.close();
        await until(one, ALONE);
        check(true, "the one who stays is told");
        await context.close();
    }

    {   // Two people with a short ID. A stand-in plays PeerJS: this test does not use the network.
        const context = await browser.newContext({ viewport: { width: 960, height: 600 } });
        const there = new Map();
        let refuse = false;
        await context.routeWebSocket(/^wss:\/\/0\.peerjs\.com\//, socket => {
            const id = new URL(socket.url()).searchParams.get("id");
            if (refuse) return socket.close();
            there.set(id, socket);
            socket.onClose(() => there.delete(id));
            socket.onMessage(text => {
                const message = JSON.parse(text);
                if (message.type === "HEARTBEAT") return;
                const to = there.get(message.dst);
                if (to) to.send(JSON.stringify({ ...message, src: id }));
                else socket.send(JSON.stringify({ type: "EXPIRE", src: message.dst, dst: id }));
            });
            socket.send(JSON.stringify({ type: "OPEN" }));
        });
        const one = await open(context), other = await open(context);
        pages.push(one, other);
        for (const page of [one, other]) {
            await page.bringToFront();
            await press(page, "ArrowDown");
            await press(page, "Enter");
            await until(page, HERO);
            if (page === other) for (let i = 0; i < 3; ++i) await press(page, "ArrowDown");
            await press(page, "Enter");
            await until(page, FIELD);
            // The one who invites wants to fight in GOLD MILL, the other one in OLD TOWN.
            await press(page, page === one ? "ArrowDown" : "ArrowUp");
            await press(page, "Enter");
            await until(page, INVITE);
            await page.waitForTimeout(600);
        }
        const says = (page, what) => page.waitForFunction(what => new RegExp(what).test(document.getElementById("link-note").textContent), what, { timeout: 15000 });
        await picture(other, "friend");
        await other.fill("#id-given", "k7");
        await other.press("#id-given", "Enter");
        await says(other, "four letters");
        await other.fill("#id-given", "zzzz");
        await other.click("#id-join");
        await says(other, "Nobody with that ID");
        check(true, "an ID that nobody has is told");
        await one.bringToFront();
        await one.click("#id-make");
        await says(one, "Waiting");
        const id = await one.textContent("#id-mine");
        check(/^[2-9A-HJKMNP-Z]{4}$/.test(id), "a short ID: " + id);
        await picture(one, "id");
        // The phone of the first one lets the line go for a moment.
        for (const [name, socket] of there) if (name.endsWith(id)) there.delete(name), await socket.close();
        await other.bringToFront();
        await other.fill("#id-given", id.toLowerCase());
        await other.press("#id-given", "Enter");
        await Promise.all([until(one, FIGHT), until(other, FIGHT)]);
        await one.waitForFunction(() => hellyard.engine._hellyard_link_state() === 2, null, { timeout: 10000 });
        check(await ask(one, "me") === 0 && await ask(other, "me") === 1, "a short ID brings two players together, also after a lost line");
        await Promise.all([field_here(one, 1), field_here(other, 1)]);
        const begun = [await ask(one, "steps"), await ask(other, "steps")];
        await one.waitForTimeout(1500);
        check(await ask(one, "steps") > begun[0] + 60 && await ask(other, "steps") > begun[1] + 60, "both fight in the field of the one who invites");
        await picture(one, "together-field");
        check(!there.size, "after that the service is let go");
        await one.bringToFront();
        await other.close();
        await until(one, ALONE);
        await one.waitForTimeout(600);
        await press(one, "Enter");
        await until(one, TITLE);
        await one.waitForTimeout(600);
        refuse = true;
        await press(one, "ArrowDown");
        await press(one, "Enter");
        await until(one, HERO);
        await agree(one, INVITE);
        await one.waitForTimeout(600);
        await one.click("#id-make");
        await says(one, "can not be reached");
        check(await one.locator("#codes").isVisible(), "without the service there are still the long codes");
        await context.close();
    }

    for (const page of pages) check(!page.wrong.length, "no errors" + page.wrong.map(w => "\n  " + w).join(""));
    await browser.close();
}

main().catch(error => { console.error(error.message || error); process.exit(1); });
