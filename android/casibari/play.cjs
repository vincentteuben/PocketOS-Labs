"use strict";
const assert = require("node:assert/strict"), path = require("node:path");

// Fingers, sound, the back button and progress, as on a phone.
module.exports = async ({page, touch, at, tap, back, until, out}) => {
    await until(() => casibari.state()?.ready, "starts");
    await page.waitForTimeout(500);
    assert.equal(await back(), false, "back in the menu leaves");
    await tap(620, 200);
    await until(() => casibari.state().view === 1, "a tap opens the field");
    const from = await page.evaluate(() => casibari.state());
    await touch("touchStart", [await at(600, 300, 0)]);
    await page.waitForTimeout(80);
    await touch("touchMove", [await at(600, 380, 0)]);
    await page.waitForTimeout(700);
    await page.screenshot({path: path.join(out, "casibari-phone.png")});
    await touch("touchEnd", []);
    const to = await page.evaluate(() => casibari.state());
    assert.ok(to.y > from.y + 1, "dragging walks");
    assert.equal(to.audio, "running", "sound runs");
    // One thumb holds Hap, the other drags: it eats and stays.
    await tap(1104, 20);
    await page.waitForTimeout(400);
    const still = await page.evaluate(() => casibari.state());
    const hap = await at(92, 608, 0), start = await at(700, 300, 1), pulled = await at(770, 300, 1);
    await touch("touchStart", [hap]);
    await page.waitForTimeout(80);
    await touch("touchStart", [hap, start]);
    await page.waitForTimeout(80);
    await touch("touchMove", [hap, pulled]);
    await page.waitForTimeout(500);
    assert.equal(still.gold, 0, "Opnieuw starts the field again");
    assert.ok(await page.evaluate(() => casibari.state().biting), "the thumb is on Hap");
    await page.screenshot({path: path.join(out, "casibari-hap.png")});
    await touch("touchEnd", []);
    await page.waitForTimeout(300);
    const bitten = await page.evaluate(() => casibari.state());
    assert.deepEqual([bitten.x, bitten.y, bitten.biting], [still.x, still.y, false], "Hap does not walk");
    assert.equal(await back(), true, "back in a field is handled");
    await until(() => casibari.state().view === 0, "back opens the menu");
    await page.evaluate(() => { const b = new Uint8Array(100); b.set([67, 83, 66, 49, 77]); localStorage.setItem("pocketos.casibari.save.v1", btoa(String.fromCharCode(...b))); });
    await page.reload();
    await until(() => casibari.state()?.ready && casibari.state().best === 77, "progress stays");
};
