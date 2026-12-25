// Koper in a real browser: the route a person takes, with a finger.
// Usage: node tests/koper/web_test.cjs [folder for screenshots]
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const {chromium} = require("playwright");

const ROOT = path.resolve(__dirname, "../..");
const PAGE = "file://" + path.join(ROOT, "build/koper/web/index.html");
const EXAMPLE = path.join(ROOT, "examples/koper/blinking-lights.kicad_sch");
const shots = process.argv[2];

(async () => {
    const browser = await chromium.launch();
    let step = 0;

    async function open(viewport, deviceScaleFactor = 2) {
        const context = await browser.newContext({viewport, deviceScaleFactor, hasTouch: true});
        const page = await context.newPage();
        page.problems = [];
        page.requests = [];
        page.on("pageerror", error => page.problems.push(error.message));
        page.on("request", request => page.requests.push(request.url()));
        await page.goto(PAGE);
        await page.waitForTimeout(5000);
        page.size = await page.evaluate(() => [document.querySelector("canvas").width, document.querySelector("canvas").height]);
        return page;
    }

    // Taps a place in PocketOS pixels, like a finger on the glass.
    async function at(page, x, y) {
        const box = await page.locator("canvas").boundingBox();
        return [box.x + x * box.width / page.size[0], box.y + y * box.height / page.size[1]];
    }
    async function tap(page, x, y) {
        const [px, py] = await at(page, x, y);
        await page.mouse.move(px, py);
        await page.mouse.down();
        await page.waitForTimeout(70);
        await page.mouse.up();
        await page.waitForTimeout(900);
    }
    const picture = page => page.evaluate(() => document.querySelector("canvas").toDataURL());
    // The page tells in words what the PocketOS screen shows.
    async function check(page, name, before, words) {
        const now = await picture(page);
        const said = await page.locator("canvas").getAttribute("aria-label");
        if (words) assert(said.includes(words), name + ": the screen says " + said);
        if (before) assert.notEqual(now, before, name + ": the screen did not change");
        assert.deepEqual(page.problems, [], name);
        if (shots) await page.screenshot({path: path.join(shots, String(++step).padStart(2, "0") + "-" + name + ".png")});
        console.log("PASS", name);
        return now;
    }

    for (const [shape, viewport] of [["wide", {width: 1280, height: 760}], ["phone", {width: 412, height: 860}]]) {
        const page = await open(viewport);
        const [w, h] = page.size;
        const wide = w > h;
        const tool = i => wide ? [w - 68, 72 + 8 + i * Math.floor((h - 90) / 5) + 50]
            : [18 + i * Math.floor((w - 26) / 5) + 50, h - 46];

        let seen = await check(page, shape + "-welcome", null, "Start");
        await tap(page, w / 2, h / 2 + 134);
        seen = await check(page, shape + "-example", seen, "blinking lights, 11 parts");
        const fitted = seen;
        await tap(page, ...tool(3));
        seen = await check(page, shape + "-zoom-in", seen);

        const from = await at(page, w * 0.5, h * 0.6), to = await at(page, w * 0.6, h * 0.45);
        await page.mouse.move(...from);
        await page.mouse.down();
        await page.mouse.move(...to, {steps: 12});
        await page.mouse.up();
        await page.waitForTimeout(500);
        seen = await check(page, shape + "-drag", seen);

        await tap(page, ...tool(2));
        await page.waitForTimeout(600);
        assert.equal(await picture(page), fitted, "Fit returns to the first picture");
        console.log("PASS", shape + "-fit");

        await tap(page, ...tool(4));
        seen = await check(page, shape + "-check", fitted, "tidy");
        await tap(page, w / 2, 30);
        seen = await check(page, shape + "-information", seen);

        // Two fingers must zoom and never press a button.
        const client = await page.context().newCDPSession(page);
        const touch = async (type, points) => client.send("Input.dispatchTouchEvent", {type, touchPoints: points});
        const [mx, my] = await at(page, w * 0.4, h * 0.5);
        await tap(page, w / 2, 30);
        seen = await picture(page);
        await touch("touchStart", [{x: mx - 20, y: my, id: 1}]);
        await touch("touchStart", [{x: mx - 20, y: my, id: 1}, {x: mx + 20, y: my, id: 2}]);
        for (let i = 1; i <= 8; ++i)
            await touch("touchMove", [{x: mx - 20 - i * 6, y: my, id: 1}, {x: mx + 20 + i * 6, y: my, id: 2}]);
        await touch("touchEnd", []);
        await page.waitForTimeout(900);
        seen = await check(page, shape + "-pinch", seen);

        // The Open button brings the file picker of the browser.
        const chooser = page.waitForEvent("filechooser", {timeout: 5000});
        await tap(page, ...tool(0));
        await (await chooser).setFiles(EXAMPLE);
        await page.waitForTimeout(1200);
        seen = await check(page, shape + "-own-file", seen, "blinking-lights.kicad_sch, 11 parts");

        const send = async files => {
            await page.locator("#files").setInputFiles(files);
            await page.waitForTimeout(1200);
        };
        const schematic = fs.readFileSync(EXAMPLE);
        await send([{name: "broken.kicad_sch", mimeType: "", buffer: schematic.subarray(0, 9000)}]);
        seen = await check(page, shape + "-broken-file", seen, "broken.kicad_sch: File is cut off");
        await tap(page, w / 2, h / 2);
        await send([{name: "photo.png", mimeType: "image/png", buffer: Buffer.from([1, 2, 3, 0, 255])}]);
        seen = await check(page, shape + "-other-file", null, "Choose a file that ends in .kicad_sch");
        await tap(page, w / 2, h / 2);
        await send([{name: "a.kicad_sch", mimeType: "", buffer: schematic}, {name: "b.kicad_sch", mimeType: "", buffer: schematic}]);
        seen = await check(page, shape + "-two-files", seen, "2 files");
        await tap(page, w / 2, 118);
        seen = await check(page, shape + "-chosen-from-list", seen, "a.kicad_sch, 11 parts");
        await tap(page, 70, 34);
        seen = await check(page, shape + "-back-to-list", seen, "2 files");
        await tap(page, w - 70, 34);
        seen = await check(page, shape + "-back-to-start", seen, "Start");

        assert.deepEqual(page.requests.filter(url => !url.startsWith("file:") && !url.startsWith("data:")), [],
            "nothing goes over the network");
        console.log("PASS", shape + "-no-network");
        await page.context().close();
    }

    await browser.close();
    console.log("Koper browser route PASS");
})().catch(error => { console.error(error); process.exit(1); });
