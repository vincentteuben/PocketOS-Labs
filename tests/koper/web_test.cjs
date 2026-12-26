// RIZZISTA in a real browser: the route a person takes, with a finger.
// Usage: node tests/koper/web_test.cjs [folder for screenshots]
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const {execFileSync} = require("node:child_process");
const {chromium} = require("playwright");

const ROOT = path.resolve(__dirname, "../..");
const PAGE = "file://" + path.join(ROOT, "build/koper/web/index.html");
const EXAMPLE = path.join(ROOT, "examples/koper/blinking-lights.kicad_sch");
const shots = process.argv[2];

(async () => {
    const browser = await chromium.launch();
    let step = 0;

    async function open(viewport, claude) {
        const context = await browser.newContext({viewport, deviceScaleFactor: 2, hasTouch: true});
        const page = await context.newPage();
        // Stands in for the download window of claude.ai.
        if (claude) await page.addInitScript(answer => {
            globalThis.claude = {use: async () => ({save: async ({filename, data}) => {
                globalThis.offered = {name: filename, bytes: [...new Uint8Array(await data.arrayBuffer())]};
                if (answer !== "saved") throw Object.assign(Error(answer), {code: answer});
                return {status: "saved"};
            }})};
        }, claude);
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

    // A part of a board that this app made, and where its pads are.
    function pads(text) {
        const all = {};
        for (const part of text.split(/\n\s*\(footprint /).slice(1)) {
            const [, x, y] = part.match(/\(at ([-\d.]+) ([-\d.]+)/), name = part.match(/reference "([^"]+)"/i)?.[1] || part.match(/"Reference" "([^"]+)"/)[1];
            for (const [, number, dx, dy] of part.matchAll(/\(pad "([^"]+)" \w+ \w+ \(at ([-\d.]+) ([-\d.]+)/g)) all[name + "." + number] = [+x + +dx, +y + +dy];
        }
        return all;
    }

    async function route(shape, viewport) {
        const page = await open(viewport);
        const [w, h] = page.size;
        const wide = w > h;
        // More than six buttons stand in two rows below a tall screen.
        const button_of = total => i => {
            if (wide) return [w - 68, 72 + 8 + i * Math.floor((h - 90) / total) + Math.floor((h - 90) / total) / 2 - 5];
            const row = total > 6 ? Math.ceil(total / 2) : total, step = Math.floor((w - 26) / row);
            return [18 + i % row * step + step / 2 - 5, h - (total > 6 && i < row ? 120 : 46)];
        };
        const drawing_tool = button_of(6), tool = button_of(7), board_tool = button_of(8);

        let seen = await check(page, shape + "-welcome", null, "Start");
        await tap(page, w / 2, h / 2 + 163);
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
        seen = await check(page, shape + "-check", fitted, "nothing wrong");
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
        seen = await check(page, shape + "-other-file", null, "Choose a file that ends in .kicad_sch or .kicad_pcb");
        await tap(page, w / 2, h / 2);
        await send([{name: "a.kicad_sch", mimeType: "", buffer: schematic}, {name: "b.kicad_sch", mimeType: "", buffer: schematic}]);
        seen = await check(page, shape + "-two-files", seen, "2 files");
        await tap(page, w / 2, 118);
        seen = await check(page, shape + "-chosen-from-list", seen, "a.kicad_sch, 11 parts");
        await tap(page, 70, 34);
        seen = await check(page, shape + "-back-to-list", seen, "2 files");
        await tap(page, w - 70, 34);
        seen = await check(page, shape + "-back-to-start", seen, "Start");

        // A drawing of one's own: two parts, a line, and a part that moves.
        const [cx, cy] = wide ? [(w - 136) / 2, 72 + (h - 72) / 2] : [w / 2, 72 + (h - 164) / 2];
        await tap(page, w / 2, h / 2 + 79);
        await page.keyboard.press("Enter");
        await page.waitForTimeout(600);
        seen = await check(page, shape + "-new-drawing", seen, "drawing.kicad_sch, 0 parts, drawing");
        await tap(page, ...drawing_tool(0));
        seen = await check(page, shape + "-part-list", seen, "Choose a part");
        await tap(page, 200, 118);
        await tap(page, cx - 100, cy - 100);
        seen = await check(page, shape + "-first-part", seen, "1 part, chosen R1");
        await tap(page, ...drawing_tool(0));
        await tap(page, 200, 118);
        await tap(page, cx + 100, cy);
        await tap(page, ...drawing_tool(1));
        await tap(page, cx - 100, cy - 54);
        seen = await check(page, shape + "-line-begun", seen, "Tap the next pin");
        await tap(page, cx + 100, cy - 46);
        seen = await check(page, shape + "-line-drawn", seen, "2 parts, drawing");
        await tap(page, ...drawing_tool(1));
        const grip = await at(page, cx + 100, cy), goal = await at(page, cx + 180, cy + 60);
        await page.mouse.move(...grip);
        await page.mouse.down();
        await page.mouse.move(...goal, {steps: 10});
        await page.waitForTimeout(100);
        seen = await check(page, shape + "-part-dragged", seen);
        await page.mouse.up();
        await page.waitForTimeout(500);
        seen = await check(page, shape + "-part-moved", seen, "chosen R2");
        const drawing = page.waitForEvent("download", {timeout: 5000});
        await tap(page, w - 74, 34);
        const drawn = fs.readFileSync(await (await drawing).path(), "utf8");
        assert(drawn.includes('(reference "R2")') && drawn.includes("(wire (pts"), "the saved drawing");
        console.log("PASS", shape + "-drawing-saved");
        await tap(page, w / 2, h / 2);
        await tap(page, 70, 34);
        await tap(page, 70, 34);
        seen = await check(page, shape + "-start-again", null, "Start");

        // Change a value and a name, save, and compare the file byte for byte.
        await send([{name: "lights.kicad_sch", mimeType: "", buffer: schematic}]);
        const part = wide ? [451, 247] : [229, h / 2 - 206];
        const button = i => wide ? [w - 136 - 18 - (2 - i) * 204 + 95, h - 68] : [w * (0.28 + 0.45 * i), h - 166 - 50];
        await tap(page, ...part);
        seen = await check(page, shape + "-choose", seen, "chosen R1 330");
        await tap(page, ...button(0));
        seen = await check(page, shape + "-type-value", seen, "typing a value");
        for (const key of ["Backspace", "Backspace", "Backspace", "4", "k", "7", "Enter"]) await page.keyboard.press(key);
        await page.waitForTimeout(500);
        seen = await check(page, shape + "-value", seen, "chosen R1 4k7, not saved");

        // With a finger the keys are on the screen: erase, then 9, then Enter.
        const finger = async (x, y) => {
            const [px, py] = await at(page, x, y);
            await page.touchscreen.tap(px, py);
            await page.waitForTimeout(500);
        };
        const key = (column, row) => [w * column / 20, 56 + (h - 56) * (row + 0.5) / 6];
        await finger(...button(1));
        seen = await check(page, shape + "-type-name", seen, "typing a name");
        await finger(...key(18.5, 0));
        await finger(...key(1.5, 5));
        await finger(...key(17, 2));
        await finger(...key(18.5, 5));
        seen = await check(page, shape + "-name", seen, "chosen R9 4k7, not saved");

        await page.locator("#files").setInputFiles([EXAMPLE]);
        await page.waitForTimeout(500);
        assert(!(await page.locator("#status").isHidden()), "new files do not push out changes");
        assert((await page.locator("canvas").getAttribute("aria-label")).includes("lights.kicad_sch"));

        await tap(page, 300, h * 0.4);
        assert(await page.locator("#status").isHidden(), "the message goes away with a tap");

        const download = page.waitForEvent("download", {timeout: 5000});
        await tap(page, w - 74, 34);
        const file = await download;
        assert.equal(file.suggestedFilename(), "lights.kicad_sch");
        const expected = schematic.toString("latin1").replace('"Value" "330"', '"Value" "4k7"').replaceAll('"R1"', '"R9"');
        assert.equal(fs.readFileSync(await file.path(), "latin1"), expected, "only the changed texts differ");
        seen = await check(page, shape + "-saved", seen, "Saved: lights.kicad_sch");
        await tap(page, w - 74 - 122, 34);
        seen = await check(page, shape + "-undo", seen, "R9 is called R1 again");
        await tap(page, 70, 34);
        seen = await check(page, shape + "-question", seen, "question: Save your changes?");
        await tap(page, w / 2, h / 2 - 210 + 150 + 84 + 35);
        seen = await check(page, shape + "-leave", seen, "Start");

        // A board: its layers, the back, a choice and two fingers.
        await tap(page, w / 2, h / 2 + 247);
        seen = await check(page, shape + "-board", seen, "board of 56 x 42 mm, 11 parts, from the front, 4 of 7 layers on");
        const front = seen;
        await tap(page, ...board_tool(5));
        seen = await check(page, shape + "-board-back", seen, "from the back");
        await tap(page, ...board_tool(5));
        if (!wide) await tap(page, ...board_tool(4));
        await page.waitForTimeout(600);
        await tap(page, wide ? w - 300 : 200, wide ? 146 : h - 166 - 7 * 50 - 16 - 48 + 48 + 25);
        seen = await check(page, shape + "-board-layer", front, "3 of 7 layers on");
        await tap(page, wide ? w - 300 : 200, wide ? 146 : h - 166 - 7 * 50 - 16 - 48 + 48 + 25);
        if (!wide) await tap(page, ...board_tool(4));
        await tap(page, ...board_tool(2));
        await page.waitForTimeout(600);
        assert.equal(await picture(page), front, "the board looks as before");
        await tap(page, wide ? (w - 436) / 2 : w / 2, wide ? h * 0.55 : 72 + (h - 238) / 2);
        seen = await check(page, shape + "-board-net", front, "chosen Net GND");
        const [bx, by] = await at(page, w * 0.3, h * 0.5);
        await touch("touchStart", [{x: bx - 20, y: by, id: 1}, {x: bx + 20, y: by, id: 2}]);
        for (let i = 1; i <= 8; ++i)
            await touch("touchMove", [{x: bx - 20 - i * 4, y: by, id: 1}, {x: bx + 20 + i * 4, y: by, id: 2}]);
        await touch("touchEnd", []);
        await page.waitForTimeout(900);
        seen = await check(page, shape + "-board-pinch", seen, "chosen Net GND");
        const board = fs.readFileSync(EXAMPLE.replace("_sch", "_pcb"));
        await send([{name: "own.kicad_pcb", mimeType: "", buffer: board}]);
        seen = await check(page, shape + "-own-board", seen, "own.kicad_pcb, board of");
        await send([{name: "a.kicad_pcb", mimeType: "", buffer: board}, {name: "b.kicad_sch", mimeType: "", buffer: schematic}, {name: "huge.kicad_pcb", mimeType: "", buffer: Buffer.alloc(17 * 1024 * 1024, 32)}]);
        seen = await check(page, shape + "-too-large", seen, "2 files");
        assert((await page.locator("body").innerText()).includes("huge.kicad_pcb is larger than 16 MB and was left out"));

        assert.deepEqual(page.requests.filter(url => !url.startsWith("file:") && !url.startsWith("data:")), [],
            "nothing goes over the network");
        console.log("PASS", shape + "-no-network");

        // From a schematic to its board: every part is there, one is moved, and tracks are
        // drawn on both sides.
        await send([{name: "lights.kicad_sch", mimeType: "", buffer: schematic}]);
        await tap(page, ...tool(6));
        seen = await check(page, shape + "-new-board", null, "drawing on the Front: 16 connections open");
        const save_board = async () => {
            const download = page.waitForEvent("download", {timeout: 5000});
            await tap(page, w - 74, 34);
            const file = await download;
            assert.equal(file.suggestedFilename(), "lights.kicad_pcb");
            return fs.readFileSync(await file.path(), "utf8");
        };
        const first = await save_board(), places = pads(first);
        assert.equal(Object.keys(places).length, 24);
        await tap(page, ...board_tool(2)); // The panel with the layers, closed on both shapes.
        if (!wide) await tap(page, ...board_tool(2));
        await tap(page, ...board_tool(6));
        await page.waitForTimeout(600);
        const edge = first.match(/\(gr_rect \(start ([-\d.]+) ([-\d.]+)\) \(end ([-\d.]+) ([-\d.]+)\)/).slice(1).map(Number);
        const room = [w - (wide ? 136 : 0), h - 132 - 128 - (wide ? 0 : 166)]; // Without the tools, and the room for a card.
        const scale = Math.min(room[0] / (edge[2] - edge[0] + 4), room[1] / (edge[3] - edge[1] + 4));
        const spot = ([x, y]) => [room[0] / 2 + (x - (edge[0] + edge[2]) / 2) * scale, 132 + room[1] / 2 + (y - (edge[1] + edge[3]) / 2) * scale];
        const pull = async (a, b) => {
            const from = await at(page, ...a), to = await at(page, ...b);
            await page.mouse.move(...from);
            await page.mouse.down();
            await page.mouse.move(...to, {steps: 10});
            await page.waitForTimeout(100);
            await check(page, shape + "-board-part-dragged");
            await page.mouse.up();
            await page.waitForTimeout(700);
        };
        const middle = [(places["R1.1"][0] + places["R1.2"][0]) / 2, places["R1.1"][1]];
        await pull(spot(middle), spot([middle[0], middle[1] - 1.5]));
        seen = await check(page, shape + "-board-part-moved", null, "chosen Name R1");
        await tap(page, w - 74 - 122, 34);
        seen = await check(page, shape + "-board-undo", null, "Undone: R1 is back where it was");
        await tap(page, ...board_tool(0));
        await tap(page, ...spot(places["R1.1"]));
        seen = await check(page, shape + "-track-begun", null, "drawing on the Front: tap the next pad");
        await tap(page, ...spot(places["R2.1"]));
        seen = await check(page, shape + "-track-drawn", null, "tap the pad or track where it starts");
        await tap(page, ...spot(places["R1.2"]));
        await tap(page, ...spot([places["R1.2"][0] + 2, places["R1.2"][1] + 4]));
        await tap(page, ...board_tool(1));
        seen = await check(page, shape + "-via", null, "drawing on the Back: tap the next pad");
        await tap(page, ...spot(places["D1.2"]));
        seen = await check(page, shape + "-track-back", null, "drawing on the Back: tap the pad or track where it starts");
        await tap(page, ...board_tool(0));
        await tap(page, ...spot([places["R1.1"][0], places["R1.1"][1] + 3]));
        seen = await check(page, shape + "-track-chosen", null, "chosen track");
        await tap(page, ...board_tool(3));
        seen = await check(page, shape + "-board-check", null, "Check found: 0 errors, 0 warnings, 14 open");
        await tap(page, 200, 118);
        seen = await check(page, shape + "-board-fault", null, "Open: Not connected yet, ");
        await tap(page, 70, 34);
        await tap(page, w - 74, 34);
        const second = await save_board();
        assert.equal((second.match(/\(via /g) || []).length, 1);
        assert(second.includes('(layer "B.Cu") (net ') && second.length > first.length, "the tracks are in the file");
        if (shots) fs.writeFileSync(path.join(shots, shape + ".kicad_pcb"), second);
        console.log("PASS", shape + "-board-saved");

        // All that is still open at once.
        const auto = await at(page, room[0] - 76, 102);
        await page.mouse.click(...auto, {delay: 70});
        await page.waitForTimeout(250);
        seen = await check(page, shape + "-auto-busy", null, "Drawing, ");
        await page.waitForTimeout(3000);
        seen = await check(page, shape + "-auto-done", null, "All 14 connections drawn");
        await tap(page, ...board_tool(3));
        seen = await check(page, shape + "-auto-checked", null, "nothing wrong");
        const third = await save_board();
        if (shots) fs.writeFileSync(path.join(shots, shape + "-auto.kicad_pcb"), third);

        // Once more is another drawing, also after a part moved. Undo has the last one back.
        const drawings = [await picture(page)];
        for (const step of ["again", "third"]) {
            await page.mouse.click(...auto, {delay: 70});
            await page.waitForTimeout(3000);
            seen = await check(page, shape + "-auto-" + step, drawings.at(-1), "Another drawing: Every connection is made");
            drawings.push(seen);
        }
        const fourth = await save_board();
        assert.equal(fourth.split('(net ').length > 20 && fourth.includes("-8a07-"), true, "the file knows what Auto drew");
        await tap(page, 100, 118);
        await pull(spot(middle), spot([middle[0], middle[1] - 1.5]));
        await check(page, shape + "-auto-moved", seen, "R1");
        await page.mouse.click(...auto, {delay: 70});
        await page.waitForTimeout(3000);
        seen = await check(page, shape + "-auto-after-move", null, "Another drawing: Every connection is made");
        await tap(page, w - 74 - 122, 34);
        await check(page, shape + "-auto-undo", null, "Undone: The drawing before this one is back");
        await tap(page, w - 74 - 122, 34);
        await check(page, shape + "-auto-undo-move", null, "Undone: R1 is back where it was");
        // That is the board as it was saved.
        assert(!(await page.locator("canvas").getAttribute("aria-label")).includes("not saved"), shape + ": nothing to save");

        // The other side is told, and seen: its tracks come forward.
        const unswapped = await picture(page);
        await tap(page, ...board_tool(1));
        seen = await check(page, shape + "-side", unswapped, "You draw on the ");
        await tap(page, ...board_tool(1));

        // The settings of a project come along, and tell how wide a track has to be.
        await send([{name: "lights.kicad_pcb", mimeType: "", buffer: Buffer.from(second)}, {name: "lights.kicad_pro", mimeType: "",
            buffer: Buffer.from('{"board":{"design_settings":{"rules":{"min_track_width":0.7}}}}')}]);
        await tap(page, ...board_tool(6));
        seen = await check(page, shape + "-board-rules", null, "error");

        // A longer job goes on while nobody touches the screen.
        const pad = (n, x, y, net) => `(footprint "T:P" (layer "F.Cu") (tstamp 11111111-0000-4000-8000-${String(n).padStart(12, "0")}) (at ${x} ${y})
            (fp_text reference "P${n}" (at 0 0) (layer "F.Fab")) (pad "1" thru_hole circle (at 0 0) (size 1.6 1.6) (drill 0.8) (layers "*.Cu") (net ${net} "N${net}")))`;
        const count = 240, wires = count / 2, columns = 20;
        await send([{name: "crowd.kicad_pcb", mimeType: "", buffer: Buffer.from(`(kicad_pcb (version 20221018) (generator test) (general (thickness 1.6)) (paper "A4")
            (layers (0 "F.Cu" signal) (31 "B.Cu" signal) (44 "Edge.Cuts" user) (49 "F.Fab" user)) (net 0 "")
            ${Array.from({length: wires}, (_, i) => `(net ${i + 1} "N${i + 1}")`).join(" ")}
            ${Array.from({length: count}, (_, i) => pad(i, 5 + i % columns * 5, 5 + Math.floor(i / columns) * 5, (i * 37 % count >> 1) + 1)).join("\n")}
            (gr_rect (start 0 0) (end 105 65) (stroke (width 0.1) (type solid)) (fill none) (layer "Edge.Cuts")))`)}]);
        await tap(page, ...board_tool(7));
        if (wide) await tap(page, ...board_tool(2)); // The panel with the layers opens by itself there.
        await page.mouse.click(...auto, {delay: 70});
        await page.waitForTimeout(3000);
        const said = new Set();
        for (let i = 0; i < 6; ++i) {
            said.add(await page.locator("canvas").getAttribute("aria-label"));
            await page.waitForTimeout(1000);
        }
        assert([...said][0].includes("Drawing, "), shape + ": " + [...said][0]);
        assert(said.size > 1, shape + ": it stopped by itself");
        await check(page, shape + "-auto-hands-off", null, "");

        assert.deepEqual(page.requests.filter(url => !url.startsWith("file:") && !url.startsWith("data:")), [], "nothing goes over the network");
        await page.context().close();
    }
    await Promise.all([route("wide", {width: 1280, height: 760}), route("phone", {width: 412, height: 860})]);

    // On claude.ai the page may only offer some kinds of files: a zip there.
    for (const answer of ["saved", "declined"]) {
        const page = await open({width: 1280, height: 760}, answer);
        await page.locator("#files").setInputFiles(EXAMPLE);
        await page.waitForTimeout(1200);
        await tap(page, 451, 247);
        await tap(page, page.size[0] - 467, page.size[1] - 68);
        await page.keyboard.press("0");
        await page.keyboard.press("Enter");
        await page.waitForTimeout(400);
        await tap(page, page.size[0] - 74, 34);
        await check(page, "claude-" + answer, null, answer === "saved" ? "Saved: blinking-lights.kicad_sch"
            : "not saved, message: Not saved: You did not allow the download");
        const {name, bytes} = await page.evaluate(() => globalThis.offered);
        assert.equal(name, "blinking-lights.zip");
        const folder = fs.mkdtempSync(path.join(os.tmpdir(), "koper-"));
        fs.writeFileSync(path.join(folder, name), Buffer.from(bytes));
        execFileSync("unzip", ["-q", name], {cwd: folder});
        assert.equal(fs.readFileSync(path.join(folder, "blinking-lights.kicad_sch"), "latin1"),
            fs.readFileSync(EXAMPLE, "latin1").replace('"Value" "330"', '"Value" "3300"'));

        // What was saved opens again as it is, and so does a packed zip with other files in it.
        if (answer === "saved") {
            execFileSync("mkdir", ["-p", "more/__MACOSX"], {cwd: folder});
            fs.copyFileSync(path.join(folder, "blinking-lights.kicad_sch"), path.join(folder, "more", "packed.kicad_sch"));
            fs.writeFileSync(path.join(folder, "more", "__MACOSX", "._packed.kicad_sch"), "x");
            fs.writeFileSync(path.join(folder, "more", "read me.txt"), "hello");
            execFileSync("zip", ["-qr9", "packed.zip", "more"], {cwd: folder});
            execFileSync("zip", ["-q", "text.zip", "more/read me.txt"], {cwd: folder});
            const packed = fs.readFileSync(path.join(folder, "packed.zip"));
            fs.writeFileSync(path.join(folder, "half.zip"), packed.subarray(0, packed.length / 2));
            const broken = Buffer.from(packed);
            broken.fill(0xff, broken.indexOf("packed.kicad_sch") + 40, broken.indexOf("packed.kicad_sch") + 400);
            fs.writeFileSync(path.join(folder, "broken.zip"), broken);
            // One letter changed in a zip that is not packed: only its checksum tells.
            const other = fs.readFileSync(path.join(folder, name));
            other[other.indexOf('"3300"') + 1] = 0x39;
            fs.writeFileSync(path.join(folder, "sum.zip"), other);
            const give = async file => {
                await page.locator("#files").setInputFiles(path.join(folder, file));
                await page.waitForTimeout(1200);
            };
            for (const [file, words] of [["text.zip", "no KiCad schematic"], ["half.zip", "damaged"], ["broken.zip", "damaged"], ["sum.zip", "damaged"]]) {
                await give(file);
                assert((await page.locator("#status").textContent()).includes(words), file);
            }
            await give("packed.zip");
            await check(page, "claude-packed-zip", null, "packed.kicad_sch, 11 parts");
            await give(name);
            await check(page, "claude-zip-again", null, "blinking-lights.kicad_sch, 11 parts");
        }
        fs.rmSync(folder, {recursive: true});
        await page.context().close();
    }

    await browser.close();
    console.log("RIZZISTA browser route PASS");
})().catch(error => { console.error(error); process.exit(1); });
