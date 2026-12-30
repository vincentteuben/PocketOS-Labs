"use strict";
// One native Core under real iPad-like WebKit input. External game data is
// deliberately never fabricated; the normal gate verifies real Silk handoff
// and pause/resume. A staged licensed engine candidate can be tested too.
const assert = require("node:assert/strict");
const fs = require("node:fs"), http = require("node:http"), path = require("node:path");
const { webkit, chromium } = require("playwright");
const root = path.resolve(__dirname, "../../build/allinone/web");
const extraRoot = path.resolve(process.env.ALLINONE_GUEST_ROOT || path.join(__dirname, "../../build/web"));
const types = { ".html": "text/html", ".js": "application/javascript", ".mjs": "application/javascript", ".css": "text/css", ".wasm": "application/wasm", ".json": "application/json", ".webmanifest": "application/manifest+json" };
const allowed = [root, extraRoot];
const server = http.createServer((req, res) => {
    let name;
    try { name = decodeURIComponent(new URL(req.url, "http://localhost").pathname); }
    catch (_) { res.writeHead(400).end(); return; }
    if (name.endsWith("/")) name += "index.html";
    const candidates = allowed.map(dir => [dir, path.resolve(dir, "." + name)]);
    // Native build writes a flat `web` directory; published candidate nests
    // those bytes under /allinone/. Test both without copying or mocking it.
    if (name.startsWith("/allinone/")) candidates.unshift([root, path.resolve(root, "." + name.slice(9))]);
    const file = candidates.find(([dir, file]) => file.startsWith(dir + path.sep) && fs.existsSync(file) && fs.statSync(file).isFile())?.[1];
    if (!file) { res.writeHead(404).end(); return; }
    res.setHeader("Content-Type", types[path.extname(file)] || "application/octet-stream");
    fs.createReadStream(file).pipe(res);
});
const native = new Set(["RIDDIM", "HEKTA", "RIZZISTA", "GRAVITOM", "CASIBARI", "YUANA", "HELLYARD", "DOEKIE", "NINJACHESS"]);
const guests = new Map([["DOOM", 1], ["WOLF3D", 2], ["NEVERBALL", 3], ["STK", 4]]);
const counter = (s, id) => s.guestFrameCounts?.[guests.get(id)] ?? s.guestFrameCounts?.[id];
const copied = (s, id) => s.guestCopiedFrameCounts?.[guests.get(id)] ?? s.guestCopiedFrameCounts?.[id];
const requiredGuests = process.env.ALLINONE_REQUIRE_GUESTS === "1" ? [...guests.keys()]
    : (process.env.ALLINONE_REQUIRE_GUESTS || "").split(",").map(x => x.trim()).filter(Boolean);
assert.ok(requiredGuests.every(id => guests.has(id)), "unknown required guest ID");
function haveAsset(name) {
    return allowed.some(dir => fs.existsSync(path.join(dir, name))) ||
        (name.startsWith("allinone/") && fs.existsSync(path.join(root, name.slice(9))));
}
const existingDoom = path.resolve(__dirname, "../../assets/doom-shareware/DOOM1.WAD");
const guestFiles = new Map([
    ["DOOM", process.env.ALLINONE_DOOM_WAD || (fs.existsSync(existingDoom) && haveAsset("allinone/engines/doom.js") ? existingDoom : null)],
    ["WOLF3D", process.env.ALLINONE_WOLF_ZIP]
]);
const staged = {
    NEVERBALL: ["neverball-fenix/neverball.js", "neverball-fenix/neverball.wasm", "neverball-fenix/neverball.data"].every(haveAsset),
    STK: ["supertuxkart-fenix-race/supertuxkart.js", "supertuxkart-fenix-race/supertuxkart.wasm", "supertuxkart-fenix-race/game.data", "supertuxkart-fenix-race/assets.js"].every(haveAsset)
};

(async () => {
    await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
    let browser;
    try {
        browser = await (process.env.BROWSER === "chromium" ? chromium : webkit).launch(process.env.BROWSER_EXECUTABLE ? {executablePath:process.env.BROWSER_EXECUTABLE} : {});
        const page = await browser.newPage({ viewport: { width: 1194, height: 834 }, hasTouch: true });
        const errors = [], requests = [], topNavigations = [], websockets = [];
        page.on("pageerror", error => errors.push(error.message));
        page.on("request", request => requests.push(request.url()));
        page.on("websocket", socket => websockets.push(socket.url()));
        page.on("framenavigated", frame => { if (frame === page.mainFrame()) topNavigations.push(frame.url()); });
        const url = `http://127.0.0.1:${server.address().port}/allinone/`;
        await page.goto(url);
        assert.equal(await page.locator("#screen").count(), 1);
        // A genuine touchscreen activation unlocks audio on iPad/WebKit.
        await page.locator("#start").tap();
        const wait = (fn, arg) => page.waitForFunction(fn, arg, { timeout: 90000 });
        const read = () => page.evaluate(() => {
            const s = allInOne;
            return { active: s.active, booted: s.booted, bootCount: s.bootCount, euid: s.euid, frames: s.frames,
                externalId: s.externalId, engineCount: s.engineCount, guestState: s.guestState,
                width: s.width, height: s.height, pulse: s.pulse, appCount: s.appCount, appIds: s.appIds, guestFrames: s.guestFrames, guestFrameCounts: s.guestFrameCounts, guestCopiedFrameCounts: s.guestCopiedFrameCounts };
        });
        await wait(() => window.allInOne?.booted && allInOne.active === "LAUNCHER" && allInOne.frames > 0);
        await page.waitForTimeout(1000);
        const boot = await read();
        assert.equal(boot.bootCount, 1);
        assert.equal(boot.width, 1280); assert.equal(boot.height, 720);
        assert.ok(typeof boot.euid === "string" && boot.euid.length > 0);
        assert.equal(boot.engineCount, 0, "external engines are lazy at startup");
        assert.equal(boot.appCount, 14, "Core has launcher plus all thirteen registered experiments");
        assert.deepEqual([...boot.appIds].sort(), ["LAUNCHER", ...native, ...guests.keys()].sort());
        assert.ok(!requests.some(u => /\/(?:engines\/|neverball-fenix\/|supertuxkart-fenix-race\/)/.test(u)), "heavy engine bytes fetched before app launch");
        await page.evaluate(() => { window.fastCoreCanvas = document.querySelector("#screen"); });
        async function sameCore() {
            const s = await read();
            assert.equal(s.euid, boot.euid, "registry EUID changed on app switch");
            assert.equal(s.bootCount, 1, "exactly one real PocketOS boot");
            assert.equal(page.url(), url, "top document navigated away from common shell");
            assert.ok(await page.evaluate(() => fastCoreCanvas === document.querySelector("#screen")), "Core screen was replaced");
            return s;
        }
        async function tap(x, y) {
            const box = await page.locator("#screen").boundingBox();
            assert.ok(box && box.width > 0 && box.height > 0, "visible Core canvas");
            assert.ok(box.x >= -1 && box.x + box.width <= 1195, "iPad view stays within viewport");
            const px = box.x + x * box.width / boot.width, py = box.y + y * box.height / boot.height;
            await page.mouse.move(px, py); await page.mouse.down();
            await page.waitForTimeout(140); await page.mouse.up(); await page.waitForTimeout(180);
        }
        async function touch(x, y) {
            const box = await page.locator("#screen").boundingBox();
            assert.ok(box && box.width > 0 && box.height > 0, "visible touch surface");
            await page.touchscreen.tap(box.x + x * box.width / boot.width, box.y + y * box.height / boot.height);
            await page.waitForTimeout(220);
        }
        async function home() {
            await page.locator("#home").tap();
            await wait(() => allInOne.active === "LAUNCHER" && allInOne.externalId === 0);
            await page.waitForTimeout(850);
            await sameCore();
        }
        async function pulseGuest(id, realEngine) {
            const number = guests.get(id);
            await page.locator("#pulse").tap();
            await wait(() => allInOne.externalId === 0 && allInOne.pulse);
            await page.waitForTimeout(600); // allow a previously started slice to return
            const paused = await sameCore();
            assert.equal(paused.active, id, "PULSE displaced current guest app");
            if (realEngine) {
                assert.ok(Number.isInteger(counter(paused, id)), `${id} must expose actual engine frame counter`);
                await page.waitForTimeout(350);
                const still = await sameCore();
                assert.equal(counter(still, id), counter(paused, id), `${id} continued running behind PULSE`);
                assert.equal(copied(still, id), copied(paused, id), `${id} continued submitting frames behind PULSE`);
            }
            await page.locator("#pulse").tap();
            await wait(n => allInOne.externalId === n && !allInOne.pulse, number);
            assert.equal((await sameCore()).active, id);
            if (realEngine) await wait(previous => allInOne.guestFrames > previous, counter(paused, id));
        }
        function capture() {
            // Digital evidence from actual RGB565->Canvas presentation, not a
            // string or decorative app badge. The native gate tests internals.
            return page.evaluate(() => {
                const c = document.querySelector("#screen"), ctx = c.getContext("2d");
                const p = ctx.getImageData(0, 0, c.width, c.height).data;
                let hash = 2166136261;
                const colors = new Set();
                for (let i = 0; i < p.length; i += 52) {
                    const value = (p[i] << 16) | (p[i + 1] << 8) | p[i + 2];
                    hash = Math.imul(hash ^ value, 16777619) >>> 0; colors.add(value);
                }
                return { hash, colors: colors.size };
            });
        }
        async function holdControl(label, callback) {
            const button = page.locator("#guestControls:not([hidden]), #touchDeckControls:not([hidden])").getByRole("button", { name: label, exact: true });
            await button.waitFor({state:"visible", timeout:10000});
            const b = await button.boundingBox();
            assert.ok(b, `real ${label} control visible`);
            await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2);
            await page.mouse.down();
            try { await callback(); } finally { await page.mouse.up(); }
        }
        async function waitGamePixels(id, before) {
            // Engine stats can advance one RAF before the guest copy reaches
            // the central Core surface. Wait for a genuinely nonblank frame,
            // not just a successful engine initialization or placeholder.
            const first = (await read()).guestFrames;
            await wait(n => allInOne.guestFrames > n, first);
            let game;
            for (let i = 0; i < 200; ++i) {
                await page.waitForTimeout(100);
                game = await capture();
                if (game.colors > 3 && game.hash !== before.hash && copied(await read(), id) > 0) return game;
            }
            const target = path.join(__dirname, `../../build/allinone/failed-${id}.png`);
            await page.screenshot({path:target});
            throw Error(`${id} real engine did not render into Core: ${JSON.stringify({game, state:await read(), status:await page.locator("#status").textContent(), errors})}`);
        }
        const observed = new Set(), executed = new Set(), addresses = new Map();
        // Discover the actual Core tile geometry and select its Silk page.
        const points = await page.evaluate(() => Array.from({length:allInOne.appCount-1}, (_,i)=>allInOne.tile(i+1)));
        assert.ok(points.every(p=>p && p.x>=0 && p.y>=0 && p.page>=0), "all real tile positions exposed");
        async function selectTilePage(point) {
            const selector=await page.evaluate(n=>allInOne.pageSelector(n),point.page);
            assert.ok(selector && selector.x>=0);
            await tap(selector.x,selector.y); await page.waitForTimeout(600);
        }
        for (const point of points) {
            if (observed.size === native.size + guests.size) break;
            await selectTilePage(point);
            const before = await capture();
            await tap(point.x, point.y);
            try { await page.waitForFunction(() => allInOne.active !== "LAUNCHER", null, { timeout: 4000 }); }
            catch (_) { continue; } // an unused tile, never a successful app
            await page.waitForTimeout(750);
            const s = await sameCore(), id = s.active;
            if (native.has(id)) {
                assert.equal(s.externalId, 0, `native ${id} delegated to an external runtime`);
                assert.ok(s.frames >= boot.frames, "Core presentation stopped");
                const shown = await capture();
                assert.notEqual(shown.hash, before.hash, `${id} did not render a new real Core surface`);
                assert.ok(shown.colors > 2, `${id} returned blank pixels`);
                // Actual screen interaction on the real native RIDDIM and
                // HEKTA touch coordinates, also covered in native FAST.
                if (id === "RIDDIM") {
                    const riddim = (x, y) => tap(Math.floor(x * 4 / 3), Math.floor(y * 4 / 3));
                    await riddim(365, 30); await page.waitForTimeout(300); await riddim(365, 30);
                    await riddim(350, 510); await riddim(596, 332); await riddim(245, 402);
                    await wait(() => !!localStorage.getItem("pocketos.allinone.file.apps/riddim-v2.project"));
                    assert.equal(await page.evaluate(() => atob(localStorage.getItem("pocketos.allinone.file.apps/riddim-v2.project")).slice(0, 4)), "RV2P",
                        "actual native Save Project reached browser storage via common device");
                }
                if (id === "DOEKIE") {
                    const arcade=(x,y)=>tap(40+x*1.5,y*1.5);
                    await arcade(180,240); await arcade(532,240);
                    assert.notEqual((await capture()).hash,shown.hash,"touch edits original rail");
                    await arcade(675,428); await page.waitForTimeout(3000);
                    assert.notEqual((await capture()).hash,shown.hash,"original coaster animates");
                }
                if (id === "NINJACHESS") {
                    const arcade=(x,y)=>tap(40+x*1.5,y*1.5);
                    await arcade(122,219);
                    await arcade(470,370); await arcade(470,266);
                    assert.notEqual((await capture()).hash,shown.hash,"chess position updates through Core touch");
                }
                if (id === "HEKTA") { await tap(158, 89); await tap(340, 200); }
                if (id === "HELLYARD") {
                    const TITLE=0, LEVEL=1, INVITE=2, FIGHT=3, PAUSED=4, HERO=8, FIELD=9;
                    const screenIs = wanted => wait(n => allInOne.hellyardScreen === n, wanted);
                    await screenIs(TITLE);
                    // Show and cancel the peer invitation without creating a
                    // connection or contacting any signaling/STUN provider.
                    const inviteRequests = requests.length, inviteSockets = websockets.length;
                    await touch(640, 481); await screenIs(HERO);
                    await touch(268, 557); await screenIs(FIELD);
                    await touch(268, 577); await screenIs(INVITE);
                    await page.locator("#invite").waitFor({state:"visible"});
                    await page.waitForTimeout(600); // Native modal ignores the opening tap for 500 ms.
                    await page.locator("#link-back").tap(); await screenIs(FIELD);
                    await page.locator("#invite").waitFor({state:"hidden"});
                    await touch(268, 657); await screenIs(HERO);
                    await touch(268, 651); await screenIs(TITLE);
                    assert.ok(requests.slice(inviteRequests).every(u => !/^https?:/.test(u) || new URL(u).origin === new URL(url).origin),
                        "opening/canceling HELLYARD invitation must not contact external servers");
                    assert.equal(websockets.length, inviteSockets, "opening/canceling invitation must not connect signaling socket");
                    await sameCore();
                    // Real iPad-like touchscreen events over the native compositor.
                    await touch(640, 388); await screenIs(HERO);
                    await touch(268, 557); await screenIs(FIELD);
                    await touch(268, 577); await screenIs(LEVEL);
                    await touch(640, 348); await screenIs(FIGHT);
                    const first = await page.evaluate(() => allInOne.hellyardSteps);
                    await wait(n => allInOne.hellyardSteps > n + 20, first);
                    const fight = await capture();
                    assert.ok(fight.colors > 3 && fight.hash !== shown.hash, "HELLYARD actual fight pixels on shared Core canvas");
                    await touch(1225, 55); await screenIs(PAUSED);
                    const stopped = await page.evaluate(() => allInOne.hellyardSteps);
                    await page.waitForTimeout(400);
                    assert.equal(await page.evaluate(() => allInOne.hellyardSteps), stopped, "native touch pause stops solo simulation");
                    await touch(640, 334); await screenIs(FIGHT);
                    await wait(n => allInOne.hellyardSteps > n, stopped);
                    await page.locator("#pulse").tap();
                    await wait(() => allInOne.pulse); await screenIs(PAUSED);
                    const pulseSteps = await page.evaluate(() => allInOne.hellyardSteps);
                    await page.waitForTimeout(400);
                    assert.equal(await page.evaluate(() => allInOne.hellyardSteps), pulseSteps, "HELLYARD solo simulation frozen by PULSE");
                    await page.locator("#pulse").tap();
                    await wait(() => !allInOne.pulse); await screenIs(PAUSED);
                    await sameCore();
                    await touch(640, 334); await screenIs(FIGHT);
                    await wait(n => allInOne.hellyardSteps > n, pulseSteps);
                    await home();
                    const homeSteps = await page.evaluate(() => allInOne.hellyardSteps);
                    await page.waitForTimeout(400);
                    assert.equal(await page.evaluate(() => allInOne.hellyardSteps), homeSteps, "HELLYARD solo simulation frozen by HOME");
                    await tap(point.x, point.y);
                    await wait(() => allInOne.active === "HELLYARD"); await screenIs(PAUSED);
                    assert.equal(await page.evaluate(() => allInOne.hellyardSteps), homeSteps, "relaunch retains paused fight, not a second Core");
                    await sameCore();
                }
                if (["CASIBARI","GRAVITOM","YUANA"].includes(id)){
                    await page.locator("#touchDeckControls").waitFor({state:"visible"});
                    assert.equal(await page.locator("#touchDeck").getAttribute("data-profile"),id);
                    const label=id==="CASIBARI"?"Bomb / OK":id==="GRAVITOM"?"Next":"Jump / OK";
                    await holdControl(label,async()=>{await wait(()=>allInOne.gamepad.buttons===1);});
                    await wait(()=>allInOne.gamepad.buttons===0);
                    await page.locator("#deckToggle").tap();
                    assert.ok(await page.locator("#touchDeckControls").isHidden());
                    await page.locator("#deckToggle").tap();
                    assert.ok(await page.locator("#touchDeckControls").isVisible());
                }
            } else if (guests.has(id)) {
                await wait(n => allInOne.externalId === n, guests.get(id));
                // Real licensed data and engine bytes may be staged by the
                // release runner. Never replace missing data with a fixture.
                const localFile = guestFiles.get(id);
                if (localFile) {
                    assert.ok(fs.existsSync(localFile), `${id} user-owned data path missing`);
                    await page.locator("#gameFile").waitFor({ state: "visible", timeout: 10000 });
                    if(id==="DOOM"){
                        // Files on iPad may return a change event with the page
                        // hidden, or before the next animation frame restores
                        // the foreground. Test a retry and that exact ordering.
                        const input=page.locator("#gameFile");
                        assert.equal(await input.getAttribute("accept"),null,"unknown MIME WAD remains selectable");
                        const invalid={name:"bad.wad",mimeType:"application/octet-stream",buffer:Buffer.from("invalid IWAD")};
                        for(let attempt=0;attempt<2;attempt++){
                            await input.setInputFiles(invalid);
                            await wait(()=>!document.querySelector("#gamePicker").hidden &&
                                document.querySelector("#guestPrompt").textContent.includes("IWAD, geen patch"));
                            assert.equal(await input.inputValue(),"","same file must be selectable again");
                        }
                        await page.evaluate(()=>{
                            Object.defineProperty(document,"hidden",{configurable:true,value:true});
                            document.dispatchEvent(new Event("visibilitychange"));
                        });
                        await wait(()=>allInOne.externalId===0&&allInOne.active==="DOOM");
                        await input.setInputFiles(localFile);
                        await page.evaluate(()=>{
                            delete document.hidden;
                            document.dispatchEvent(new Event("visibilitychange"));
                        });
                        console.log("PASS iPad Files selection survives visibility change, same-file retries and untyped WAD");
                    }else await page.locator("#gameFile").setInputFiles(localFile);
                    await wait(() => allInOne.guestState === "active" && allInOne.guestFrames > 0);
                    await waitGamePixels(id, before);
                    executed.add(id);
                } else if (staged[id]) {
                    // Fail with the actual adapter error, not a 90-second blind wait.
                    await wait(() => (allInOne.guestState === "active" && allInOne.guestFrames > 0) ||
                        !document.querySelector("#guestRetry").hidden);
                    assert.ok(await page.locator("#guestRetry").isHidden(), `${id}: ${await page.locator("#guestPrompt").textContent()}`);
                    await waitGamePixels(id, before);
                    executed.add(id);
                } else if (id === "DOOM" || id === "WOLF3D") {
                    await page.locator("#gameFile").waitFor({ state: "visible", timeout: 10000 });
                    const accept = await page.locator("#gameFile").getAttribute("accept");
                    assert.ok(id==="DOOM"?accept===null:accept?.includes(".zip"), "correct user-file route");
                    if (id === "WOLF3D" && requiredGuests.length) {
                        assert.ok(haveAsset("allinone/engines/wolf.js") && haveAsset("allinone/engines/wolf.wasm"),
                            "Wolf engine binary must be built even when authorized game archive is unavailable");
                    }
                }
                if(executed.has(id)){
                    await page.locator("#touchDeckControls").waitFor({state:"visible"});
                    assert.equal(await page.locator("#touchDeck").getAttribute("data-profile"),id);
                }
                if(executed.has(id)&&id==="NEVERBALL"){
                    await holdControl("Forward",async()=>{await wait(()=>allInOne.gamepad.left_y===32767&&(allInOne.guestInputMask&1));});
                    await wait(()=>allInOne.guestInputMask===0);
                    await holdControl("Camera left",async()=>{await wait(()=>allInOne.guestInputMask===256);});
                    await wait(()=>allInOne.guestInputMask===0);
                    console.log("PASS Neverball real engine SDL input");
                }
                if(executed.has(id)&&id==="WOLF3D"){
                    await holdControl("Forward",async()=>{await wait(()=>allInOne.guestInputMask&1);});
                    await wait(()=>allInOne.guestInputMask===0);
                }
                if (executed.has(id) && id === "STK") {
                    await page.waitForFunction(() => window.Module?.stkRaceProof?.active && Module.stkRaceProof.track === "lighthouse" && Module.fenixStats?.frames > 5,
                        null, {timeout:180000});
                    const quality=page.locator("#quality");
                    for(const value of ["0","2","1"]){
                        await quality.selectOption(value);
                        await wait(n=>Module.fenixStats?.profile===n,Number(value));
                    }
                    console.log("PASS STK all three actual FENIX quality profiles");
                    const prior = await page.evaluate(() => ({...Module.stkRaceProof}));
                    await holdControl("Accelerate", async () => {
                        await page.waitForFunction(before => {
                            const p = Module.stkRaceProof;
                            return p.active && p.ticks > before.ticks && Math.hypot(p.x - before.x, p.z - before.z) > 1.5 && p.speed > .5;
                        }, prior, {timeout:60000});
                    });
                    const moved = await page.evaluate(() => ({...Module.stkRaceProof}));
                    console.log("PASS STK real touch control and physics", {track:moved.track, displacement:Math.hypot(moved.x-prior.x,moved.z-prior.z), speed:moved.speed});
                }
                if (executed.has(id) && id === "DOOM") {
                    const beforeInput = (await read()).guestFrames;
                    const input = (code, down) => page.locator(`[data-pad="${code}"]`).dispatchEvent(down?"pointerdown":"pointerup",{pointerId:code==="forward"?41:42,pointerType:"touch",button:0,bubbles:true});
                    assert.equal(await page.locator("#touchDeckControls button").count(),10);
                    assert.equal(await page.locator("#touchDeck").getAttribute("data-theme"),await page.evaluate(()=>allInOne.theme?"dark":"light"));
                    await holdControl("OK", async()=>{await wait(()=>allInOne.doomInputMask&64);});
                    await holdControl("Fire", async()=>{await wait(()=>allInOne.doomInputMask&16);});
                    await input("forward",true);await input("fire",true);
                    await wait(()=>allInOne.gamepad.left_y===32767 && allInOne.gamepad.buttons===512 && (allInOne.doomInputMask&17)===17);
                    await input("forward",false);
                    await wait(()=>allInOne.gamepad.left_y===0 && (allInOne.doomInputMask&17)===16);
                    await page.locator('[data-pad="fire"]').dispatchEvent("pointercancel",{pointerId:42,pointerType:"touch",bubbles:true});
                    await wait(()=>allInOne.doomInputMask===0);
                    const size=await page.locator("#screen").boundingBox();
                    await input("forward",true);
                    await page.locator("#deckToggle").tap();
                    assert.ok(await page.locator("#touchDeckControls").isHidden());
                    assert.deepEqual(await page.locator("#screen").boundingBox(),size,"hiding the deck does not shrink the framebuffer");
                    await wait(()=>allInOne.doomInputMask===0);
                    await page.keyboard.down("Space");await wait(()=>allInOne.doomInputMask&16);
                    await page.keyboard.up("Space");await wait(()=>allInOne.doomInputMask===0);
                    await page.locator("#deckToggle").tap();
                    assert.ok(await page.locator("#touchDeckControls").isVisible());
                    await input("forward",true);await wait(()=>allInOne.doomInputMask&1);
                    // PULSE and HOME lifecycle tests below must release this held button.
                    await wait(n => allInOne.guestFrames > n, beforeInput);
                    console.log("PASS DOOM real guest controls and frames");
                }
                const prePulse = await sameCore();
                await pulseGuest(id, executed.has(id));
                if(id==="DOOM"&&executed.has(id)){
                    assert.equal(await page.evaluate(()=>allInOne.doomInputMask),0,"no held DOOM input after PULSE");
                    assert.ok(await page.locator("#touchDeckControls").isVisible());
                } else if(executed.has(id)){
                    assert.ok(await page.locator("#touchDeckControls").isVisible());
                    assert.equal(await page.evaluate(()=>allInOne.guestInputMask),0,"PULSE releases game controller");
                } else assert.ok(await page.locator("#touchDeck").isHidden(),"deck only available after engine loaded");
                if (executed.has(id)) {
                    const resumed = await sameCore();
                    assert.equal(resumed.engineCount, prePulse.engineCount, `${id} restarted instead of resumed`);
                    if (staged[id]) assert.ok(resumed.guestFrames >= prePulse.guestFrames, `${id} frame counter reset on PULSE`);
                }
                console.log(`Guest ${id} ${executed.has(id) ? "real licensed engine" : "descriptor"}/PULSE/HOME handoff exercised.`);
            }
            if (native.has(id) || guests.has(id)) { observed.add(id); addresses.set(id, point); console.log("PASS WebKit Silk tile", id); }
            await home();
            if (executed.has(id)) {
                const number = guests.get(id), paused = counter(await sameCore(), id);
                await page.waitForTimeout(350);
                assert.equal(counter(await sameCore(), id), paused, `${id} continued running behind HOME`);
            }
        }
        assert.deepEqual([...observed].sort(), [...native, ...guests.keys()].sort(), "all thirteen Labs app tiles reachable via real Silk input");
        // Enter each loaded guest after leaving it at HOME and visiting other
        // real apps. Its existing instance must continue and never download a
        // fresh module or start another PocketOS node.
        for (const id of executed) {
            const old = await sameCore(), number = guests.get(id), point = addresses.get(id);
            await selectTilePage(point);
            await tap(point.x, point.y);
            await wait(n => allInOne.externalId === n, number);
            await wait(previous => allInOne.guestFrames > previous, counter(old, id));
            assert.equal((await sameCore()).engineCount, old.engineCount, `${id} reloaded on HOME resume`);
            await home();
        }
        const last = await sameCore();
        assert.equal(last.externalId, 0);
        assert.equal(topNavigations.length, 1, "one top-level document for all switches");
        const coreLoads = requests.filter(u => /\/allinone\/(?:core|engine)\.js(?:[?#]|$)/i.test(u));
        assert.equal(coreLoads.length, 1, "central Core binary requested once");
        assert.ok(!requests.some(u => /\/(?:silk\.js|neverball-silk\.js)(?:[?#]|$)/i.test(u)), "an external engine loaded a second independent Silk Core");
        for (const id of requiredGuests) assert.ok(executed.has(id), `${id} real engine/data run required`);
        const engines = {
            DOOM: ["doom.js", "doom.wasm"], WOLF3D: ["wolf.js", "wolf.wasm"],
            NEVERBALL: ["neverball.js", "neverball.wasm"], STK: ["supertuxkart.js", "supertuxkart.wasm"]
        };
        for (const id of executed) for (const name of engines[id]) {
            assert.equal(requests.filter(url => new URL(url).pathname.endsWith("/" + name)).length, 1,
                `${id} ${name} requested on demand exactly once, not again on PULSE/HOME`);
        }
        assert.deepEqual(errors, [], "uncaught browser errors");
        console.log(`ALL IN ONE ${process.env.BROWSER || "webkit"} PASS: thirteen real Silk tiles, nine native apps, one boot EUID ${boot.euid}, shared HOME/PULSE. Actual guest engine runs: ${executed.size}/4. Not physical iPad acceptance.`);
    } finally { if (browser) await browser.close(); server.close(); }
})().catch(err => { console.error(err); server.close(); process.exitCode = 1; });
