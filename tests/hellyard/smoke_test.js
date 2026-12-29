//
//  PocketOS Labs - HELLYARD - a short walk through the page, also in WebKit
//
//  BROWSER=webkit node tests/hellyard/smoke_test.js
//

"use strict";
const path = require("path"), { pathToFileURL } = require("url"), assert = require("assert");
const kind = process.env.BROWSER || "chromium", browserType = require("playwright")[kind];
const PAGE = pathToFileURL(path.join(__dirname, "../../build/hellyard/web/index.html")).href;
const TITLE = 0, LEVEL = 1, FIGHT = 3, HERO = 8, FIELD = 9;

(async () => {
    const browser = await browserType.launch();
    try {
        const page = await browser.newPage({ viewport: { width: 1024, height: 768 } }), wrong = [];
        page.on("pageerror", error => wrong.push(String(error)));
        await page.goto(PAGE);
        const until = wanted => page.waitForFunction(wanted => window.hellyard && hellyard.engine._hellyard_home_state() === 0 && hellyard.engine._hellyard_screen() === wanted, wanted, { timeout: 60000 });
        const press = async key => { await page.keyboard.press(key, { delay: 120 }); await page.waitForTimeout(250); };
        await until(TITLE);
        await page.waitForTimeout(1200);
        await press("Enter"), await until(HERO);
        await press("Enter"), await until(FIELD);
        await press("ArrowDown");
        await page.waitForFunction(() => hellyard.engine._hellyard_field_here() === 1, null, { timeout: 60000 });
        assert(await page.evaluate(() => hellyard.yardGiven && hellyard.fieldGiven), "both fields come with their pictures");
        await press("Enter"), await until(LEVEL);
        await press("Enter"), await until(FIGHT);
        const steps = await page.evaluate(() => hellyard.engine._hellyard_steps());
        await page.waitForFunction(from => hellyard.engine._hellyard_steps() > from + 60, steps, { timeout: 60000 });
        assert(!wrong.length, wrong.join("\n"));
        console.log("PASS " + kind + ": from the title to a fight in GOLD MILL");
    } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exit(1); });
