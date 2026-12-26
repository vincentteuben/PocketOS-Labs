// RIZZISTA in the engines of Safari and Firefox: a short route by WebDriver.
// The long route is web_test.cjs, in Chromium.
//
//     node tests/koper/browsers_test.cjs webkit|firefox [folder for screenshots]
//
// Needs a display (xvfb-run), and WebKitWebDriver with MiniBrowser of WebKitGTK, or
// geckodriver with Firefox. DRIVER and BROWSER name other places for them.
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const {spawn} = require("node:child_process");

const ROOT = path.resolve(__dirname, "../..");
const PAGE = "file://" + path.join(ROOT, "build/koper/web/index.html");
const EXAMPLE = path.join(ROOT, "examples/koper/blinking-lights.kicad_sch");
const [engine, shots] = process.argv.slice(2);
const PORT = {webkit: 4461, firefox: 4462}[engine];
const ELEMENT = "element-6066-11e4-a52e-4f735466cecf";
const wait = ms => new Promise(done => setTimeout(done, ms));

const folder = fs.mkdtempSync(path.join(os.tmpdir(), "koper-"));
const setups = {
    webkit: {
        driver: ["WebKitWebDriver", "--port=" + PORT],
        wishes: {"webkitgtk:browserOptions": {binary: process.env.BROWSER || "/usr/lib/x86_64-linux-gnu/webkit2gtk-4.1/MiniBrowser", args: ["--automation"]}}
    },
    firefox: {
        driver: ["geckodriver", "--port", String(PORT)],
        wishes: {"moz:firefoxOptions": {...(process.env.BROWSER && {binary: process.env.BROWSER}), prefs: {
            "browser.download.folderList": 2, "browser.download.dir": folder, "browser.helperApps.neverAsk.saveToDisk": "application/octet-stream",
            "browser.download.always_ask_before_handling_new_types": false, "dom.w3c_touch_events.enabled": 1}}}
    }
};

async function main() {
    const [name, ...options] = setups[engine].driver;
    const driver = spawn(process.env.DRIVER || name, options, {stdio: "ignore"});
    let session = "";
    async function ask(method, where, body) {
        const answer = await fetch(`http://127.0.0.1:${PORT}/session${session}${where}`, {method, body: body && JSON.stringify(body), headers: {"Content-Type": "application/json"}});
        const {value} = await answer.json();
        if (!answer.ok) throw Error(where + ": " + value.error + ", " + value.message);
        return value;
    }
    try {
        await wait(1500);
        const {sessionId, capabilities} = await ask("POST", "", {capabilities: {alwaysMatch: setups[engine].wishes}});
        session = "/" + sessionId;
        console.log(capabilities.browserName, capabilities.browserVersion);

        const run = (script, ...args) => ask("POST", "/execute/sync", {script, args});
        const said = () => run("return document.querySelector('canvas').getAttribute('aria-label')");
        let step = 0;
        async function check(name, words) {
            // Another engine can be slower, but what the screen says has to come.
            let now = "";
            for (let i = 0; i < 40 && !(now = await said()).includes(words); ++i) await wait(250);
            assert(now.includes(words), name + ": the screen says " + now);
            assert.equal(await run("return window.problems.join()"), "", name);
            if (shots) fs.writeFileSync(path.join(shots, `${engine}-${String(++step).padStart(2, "0")}-${name}.png`), Buffer.from(await ask("GET", "/screenshot"), "base64"));
            console.log("PASS", engine, name);
        }

        // The same room for the page as in web_test.cjs, whatever the window has around it.
        await ask("POST", "/window/rect", {width: 1280, height: 860});
        await wait(500);
        const [across, down] = await run("return [innerWidth, innerHeight]");
        await ask("POST", "/window/rect", {width: 2560 - across, height: 1620 - down});
        await wait(500);
        await ask("POST", "/url", {url: PAGE});
        await run("window.problems = []; addEventListener('error', e => window.problems.push(e.message)); addEventListener('unhandledrejection', e => window.problems.push(String(e.reason)))");
        await wait(5000); // The boot picture of PocketOS.
        await check("start", "Start");
        const [w, h] = await run("const c = document.querySelector('canvas'); return [c.width, c.height]");
        const at = async (x, y) => {
            const box = await run("const b = document.querySelector('canvas').getBoundingClientRect(); return [b.x, b.y, b.width, b.height]");
            return {x: Math.round(box[0] + x * box[2] / w), y: Math.round(box[1] + y * box[3] / h)};
        };
        // One path for each finger: places in PocketOS pixels.
        async function move(kind, ...paths) {
            const actions = [];
            for (const [i, places] of paths.entries()) {
                const list = [];
                for (const place of places) {
                    list.push({type: "pointerMove", duration: list.length ? 40 : 0, ...await at(...place)});
                    if (list.length === 1) list.push({type: "pointerDown", button: 0}, {type: "pause", duration: 70});
                }
                list.push({type: "pause", duration: 60}, {type: "pointerUp", button: 0});
                actions.push({type: "pointer", id: kind + i, parameters: {pointerType: kind}, actions: list});
            }
            await ask("POST", "/actions", {actions});
            await wait(700);
        }
        const tap = (x, y, kind = "mouse") => move(kind, [[x, y]]);
        const open = async (...files) => {
            await run("document.querySelector('#files').hidden = false");
            const input = await ask("POST", "/element", {using: "css selector", value: "#files"});
            await ask("POST", `/element/${input[ELEMENT]}/value`, {text: files.join("\n")});
            await run("document.querySelector('#files').hidden = true");
        };
        const button = (i, total) => [w - 68, 72 + 8 + i * Math.floor((h - 90) / total) + Math.floor((h - 90) / total) / 2 - 5];
        assert(w > h, "a wide window");

        await tap(w / 2, h / 2 + 163);
        await check("example", "blinking lights, 11 parts");
        await tap(...button(4, 7));
        await check("check", "nothing wrong");
        await tap(70, 34);

        // An own file: a new value, saved to the disk, with only that changed.
        await open(EXAMPLE);
        await check("own-file", "blinking-lights.kicad_sch, 11 parts");
        const picture = "return document.querySelector('canvas').toDataURL().length + document.querySelector('canvas').toDataURL().slice(5000, 9000)";
        const before = await run(picture);
        await move("mouse", [[w * 0.4, h * 0.6], [w * 0.45, h * 0.5], [w * 0.5, h * 0.45]]);
        assert.notEqual(await run(picture), before, "the picture moves along");
        await tap(...button(2, 7)); // Fit.
        await tap(451, 247);
        await check("part", "chosen R1 330");
        await tap(w - 136 - 18 - 2 * 204 + 95, h - 68);
        await check("typing", "typing a value");
        const canvas = (await ask("POST", "/element", {using: "css selector", value: "#screen"}))[ELEMENT];
        await ask("POST", `/element/${canvas}/value`, {text: "\uE003\uE003\uE0034k7\uE007"});
        await check("value", "chosen R1 4k7, not saved");
        await run(`window.kept = null;
            const make = URL.createObjectURL;
            URL.createObjectURL = blob => { blob.text().then(text => window.kept = text); return make.call(URL, blob); };`);
        await tap(w - 74, 34);
        await check("saved", "Saved: blinking-lights.kicad_sch");
        const expected = fs.readFileSync(EXAMPLE, "utf8").replace('"Value" "330"', '"Value" "4k7"');
        assert.equal(await run("return window.kept"), expected, "only the value differs");
        if (engine === "firefox") {
            for (let i = 0; i < 20 && !fs.readdirSync(folder).some(name => name.endsWith(".kicad_sch")); ++i) await wait(250);
            assert.equal(fs.readFileSync(path.join(folder, "blinking-lights.kicad_sch"), "utf8"), expected, "the file on the disk");
        }
        console.log("PASS", engine, "file");

        // A board from the schematic, and Auto draws it.
        await tap(...button(6, 7));
        await check("board", "drawing on the Front: 16 connections open");
        await tap(...button(2, 8)); // The panel with the layers goes.
        await tap(w - 136 - 76, 102);
        await check("auto", "All 16 connections drawn");
        await tap(...button(3, 8));
        await check("board-check", "nothing wrong");
        await tap(100, 300);

        // Real fingers, where the driver can: a tap, and two that zoom.
        const unzoomed = await run(picture);
        const touched = await run("window.kinds = new Set(); document.querySelector('canvas').addEventListener('pointerdown', e => window.kinds.add(e.pointerType)); return true")
            && await move("touch", [[w * 0.3, h * 0.5], [w * 0.25, h * 0.5], [w * 0.2, h * 0.5]], [[w * 0.4, h * 0.5], [w * 0.45, h * 0.5], [w * 0.5, h * 0.5]]).then(() => run("return [...window.kinds].join()"), () => "");
        if (touched === "touch") {
            assert.notEqual(await run(picture), unzoomed, "two fingers zoom");
            console.log("PASS", engine, "two-fingers");
        } else console.log("NOT TESTED", engine, "two-fingers: this driver has none");

        console.log("RIZZISTA in", engine, "PASS");
    } finally {
        if (session) await ask("DELETE", "").catch(() => {});
        driver.kill();
        fs.rmSync(folder, {recursive: true, force: true});
    }
}
if (!PORT) console.error("webkit or firefox?"), process.exit(2);
main().catch(error => { console.error(error); process.exit(1); });
