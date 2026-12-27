// The shipped WASM, not a second implementation. Run with Safari-like WebKit.
"use strict";
const assert = require("node:assert/strict");
const path = require("node:path");
const fs = require("node:fs");
const {webkit} = require("playwright");

(async () => {
    const browser = await webkit.launch();
    try {
        for (const portrait of [false,true]) {
        const page = await browser.newPage({viewport: portrait ? {width: 392,height: 800} : {width: 1366,height: 900}, hasTouch: true});
        const errors = [];
        page.on("pageerror", e => errors.push(e.message));
        const source = process.env.RIZZISTA_URL || "file://" + path.resolve("build/koper/web/studio.html");
        await page.goto(source);
        const canvas = page.locator("canvas");
        const words = () => canvas.getAttribute("aria-label");
        const image = () => canvas.evaluate(c => c.toDataURL());
        const wait = async str => {
            try {
                await page.waitForFunction(s => document.querySelector("canvas").getAttribute("aria-label").includes(s), str, {timeout: 30000});
                console.log("PASS", str, await words());
            } catch (e) {
                console.error("Expected", str, "but saw", await words(), "errors:", errors);
                await page.screenshot({path:"build/rizzista-shots/failure.png"});
                throw e;
            }
        };
        const tap = async (x,y) => {
            const box = await canvas.boundingBox();
            const [w,h] = await canvas.evaluate(c => [c.width,c.height]);
            await page.mouse.move(box.x+x*box.width/w, box.y+y*box.height/h);
            await page.mouse.down();
            await page.waitForTimeout(100);
            await page.mouse.up();
            await page.waitForTimeout(500);
        };
        fs.mkdirSync("build/rizzista-shots", {recursive:true});
        const shot = name => page.screenshot({path:"build/rizzista-shots/"+(portrait?"portrait-":"")+name+".png"});
        await wait("Start");
        const [w,h] = await canvas.evaluate(c => [c.width,c.height]);
        await page.waitForTimeout(5000);
        await tap(w/2,h/2+163);
        await wait("555 Blinker");
        let before = await image();
        await shot("schema-light");
        if (portrait) await tap(w*.9,156); else await page.locator("#theme").click();
        await page.waitForTimeout(600);
        assert.notEqual(await image(),before);
        await shot("schema-dark");
        if (portrait) await tap(w*.9,156); else await page.locator("#theme").click();
        const step = Math.floor((w-230)/7);
        if (portrait) await tap(w*.3,156); else await tap(8+6*step+step/2,100);
        await wait(", board");
        await shot("pcb-light");
        before = await image();
        if (portrait) await tap(w*.9,156); else await page.locator("#theme").click();
        await page.waitForTimeout(600);
        assert.notEqual(await image(),before);
        await shot("pcb-dark");
        if (portrait) { await tap(w*.9,156); await tap(w*.7,156); }
        else { await page.locator("#theme").click(); await page.locator("#model").click(); }
        await wait("FENIX 3D");
        await shot("fenix-light");
        before = await image();
        const b = await canvas.boundingBox();
        await page.mouse.move(b.x+b.width*.4,b.y+b.height*.5);
        await page.mouse.down();
        await page.waitForTimeout(100);
        await page.mouse.move(b.x+b.width*.52,b.y+b.height*.6,{steps:10});
        await page.waitForTimeout(100);
        await page.mouse.up();
        await page.waitForTimeout(500);
        assert.notEqual(await image(),before);
        await page.locator("#theme").click();
        await page.waitForTimeout(500);
        await shot("fenix-dark");
        await page.locator("#board").click();
        await page.waitForTimeout(600);
        assert(!(await words()).includes("FENIX 3D"));
        assert.deepEqual(errors,[]);
        console.log("PASS: RIZZISTA WASM schema/PCB/FENIX, light/dark, orbit and return", portrait ? "portrait" : "landscape");
        await page.close();
        }
    } finally { await browser.close(); }
})().catch(err => { console.error(err); process.exitCode = 1; });
