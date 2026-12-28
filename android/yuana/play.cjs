"use strict";
const assert = require("node:assert/strict"), path = require("node:path");

// Fingers, sound and the back button, as on a phone.
module.exports = async ({page, touch, at, tap, back, until, out}) => {
    const screen = () => page.evaluate(() => yuana.engine._yuana_screen());
    await until(() => window.yuana?.engine._yuana_screen() === 1, "title");
    assert.equal(await back(), false, "back in the title leaves");
    await page.waitForTimeout(500);
    await tap(640, 500);
    await until(() => yuana.engine._yuana_screen() === 2, "map");
    await page.waitForTimeout(500);
    await tap(165, 205);
    await until(() => yuana.engine._yuana_screen() === 3, "a tap opens the level");
    await page.waitForTimeout(800);
    await page.screenshot({path: path.join(out, "yuana-phone.png")});
    // Walk with one thumb, jump with the other.
    const x0 = await page.evaluate(() => yuana.engine._yuana_x()), y0 = await page.evaluate(() => yuana.engine._yuana_y());
    const right = await at(290, 620, 0), jump = await at(1170, 620, 1);
    await touch("touchStart", [right]);
    await page.waitForTimeout(300);
    await touch("touchStart", [right, jump]);
    await page.waitForTimeout(250);
    const x1 = await page.evaluate(() => yuana.engine._yuana_x()), y1 = await page.evaluate(() => yuana.engine._yuana_y());
    await touch("touchEnd", []);
    assert.ok(x1 > x0 && y1 < y0, `two thumbs walk and jump: ${x0},${y0} to ${x1},${y1}`);
    assert.equal(await page.evaluate(() => yuana.audio.state), "running", "sound runs");
    assert.equal(await back(), true);
    await until(() => yuana.engine._yuana_screen() === 4, "back pauses");
    assert.equal(await screen(), 4);
};
