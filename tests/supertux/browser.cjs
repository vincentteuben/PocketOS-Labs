// Contract acceptance of the compiled SuperTux in a real browser.
// Each check starts with its rule number from doc/SUPERTUX.md.
const playwright = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');

const engine = process.env.BROWSER === 'webkit' ? 'webkit' : 'chromium';
const site = path.join(__dirname, '../../build/web');
const shots = path.join(__dirname, '../../build/supertux-screens');
const LEVEL = 'levels/world1/welcome_antarctica.stl';
const TYPES = {'.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json'};

// Set by a test to serve a damaged data file.
let damage = false;

function serve(request, response) {
    let name = new URL(request.url, 'http://localhost').pathname;
    if (name.endsWith('/')) name += 'index.html';
    const file = path.resolve(site, '.' + name);
    if (!file.startsWith(site + path.sep) || !fs.existsSync(file)) return response.writeHead(404).end();
    const data = fs.readFileSync(file);
    if (damage && name.endsWith('.zip')) data[data.length >> 1] ^= 1;
    response.writeHead(200, {'Content-Type': TYPES[path.extname(file)] || 'application/octet-stream', 'Content-Length': data.length});
    response.end(data);
}

(async () => {
    fs.mkdirSync(shots, {recursive: true});
    const server = http.createServer(serve);
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    const base = `http://127.0.0.1:${server.address().port}/`;
    const browser = await playwright[engine].launch();
    const began = Date.now();
    const log = text => console.log(`${((Date.now() - began) / 1000).toFixed(1)} s ${text}`);
    const pass = text => log(`PASS ${engine} ${text}`);
    const notes = [];
    let current;

    async function open({level, storage = true, context} = {}) {
        context ||= await browser.newContext({viewport: {width: 1194, height: 834}, hasTouch: true, isMobile: true});
        const page = await context.newPage();
        const seen = {errors: [], external: [], logs: []};
        page.on('pageerror', error => seen.errors.push(error.message));
        page.on('console', message => {
            seen.logs.push(message.text());
            if (message.text().startsWith('HOME')) notes.push(message.text());
        });
        page.on('request', request => { if (!/^(blob|data):/.test(request.url()) && !request.url().startsWith(base)) seen.external.push(request.url()); });
        await page.addInitScript(blocked => {
            window.gpuRequests = 0;
            for (const type of [HTMLCanvasElement, window.OffscreenCanvas]) {
                if (!type) continue;
                const original = type.prototype.getContext;
                type.prototype.getContext = function(kind, ...rest) {
                    if (/webgl|webgpu/i.test(kind)) { window.gpuRequests++; return null; }
                    return original.call(this, kind, ...rest);
                };
            }
            if (blocked) Storage.prototype.setItem = () => { throw new DOMException('blocked', 'QuotaExceededError'); };
        }, !storage);
        await page.goto(base + 'supertux/');
        if (level) await page.evaluate(name => { superTuxLabs.arguments = [name]; }, level);
        current = page;
        return {page, context, seen};
    }

    const state = page => page.evaluate(() => superTuxLabs.state);
    const until = (page, test, argument, timeout = 30000) => page.waitForFunction(test, argument, {timeout});
    /** A level opens with its name; any jump key starts it. */
    async function begin(page) {
        await until(page, () => superTuxLabs.state?.level);
        while (!(await state(page)).active) {
            await page.keyboard.press('Space', {delay: 80});
            await page.waitForTimeout(500);
        }
        await playing(page);
    }
    /** From the start page through the title menu to the world map. */
    async function openMap(page) {
        await page.locator('#play').tap();
        await until(page, () => superTuxLabs.state?.frames > 30);
        await page.screenshot({path: path.join(shots, `title-${engine}.png`)});
        await page.keyboard.press('Enter', {delay: 80});
        await until(page, () => superTuxLabs.state.map);
    }
    const playing = page => until(page, () => superTuxLabs.state?.active && superTuxLabs.state.ground);

    /** Touch a point of the 640x480 game screen with one finger. */
    async function finger(page, type, x, y) {
        await page.evaluate(([type, x, y]) => {
            const canvas = document.getElementById('canvas'), box = canvas.getBoundingClientRect();
            const at = {identifier: 1, target: canvas, clientX: box.left + x * box.width / 640, clientY: box.top + y * box.height / 480};
            const event = new Event(type, {bubbles: true, cancelable: true});
            let list = [];
            try { list = [new Touch(at)]; } catch { list = [{...at, pageX: at.clientX, pageY: at.clientY, screenX: 0, screenY: 0}]; }
            const held = type === 'touchend' ? [] : list;
            Object.defineProperties(event, {touches: {value: held}, targetTouches: {value: held}, changedTouches: {value: list}});
            canvas.dispatchEvent(event);
        }, [type, x, y]);
    }

    try {
        { // Rule 5 first: it needs no running game.
            damage = true;
            const {page, context} = await open();
            await page.locator('#play').tap();
            await until(page, () => document.getElementById('play').textContent === 'Opnieuw proberen');
            assert.match(await page.locator('#status').textContent(), /beschadigd/);
            assert.equal(await page.evaluate(() => superTuxLabs.game), null, 'Engine must not start');
            damage = false;
            await page.locator('#play').tap();
            await until(page, () => superTuxLabs.state?.frames > 5);
            pass('rule 5: damaged data is refused with a message; retry works');
            await context.close();
        }

        const {page, context, seen} = await open({level: LEVEL});
        await page.locator('#play').tap();
        await begin(page);
        const start = await state(page);
        assert.equal(start.level.split('/').pop(), 'welcome_antarctica.stl');

        await page.keyboard.down('ArrowRight');
        await until(page, x => superTuxLabs.state.x > x + 60, start.x);
        await page.keyboard.up('ArrowRight');
        await playing(page);
        const beforeJump = await state(page);
        await page.keyboard.down('Space');
        await until(page, y => superTuxLabs.state.y < y - 40 && !superTuxLabs.state.ground, beforeJump.y);
        await page.keyboard.up('Space');
        await playing(page);
        pass('rule 1: keyboard walks and jumps in the original level');

        const speed = await page.evaluate(() => new Promise(done => {
            const from = performance.now(), frames = superTuxLabs.state.frames;
            setTimeout(() => {
                const passed = performance.now() - from;
                done(((superTuxLabs.state.frames - frames) * 1000 / passed).toFixed(1));
            }, 2000);
        }));
        log(`${engine} draws ${speed} frames per second`);

        const beforeTouch = await state(page);
        await finger(page, 'touchstart', 50, 400);
        // In time, because after ten seconds a snowball sends Tux back to the start.
        await until(page, x => superTuxLabs.state.x < x - 20, beforeTouch.x, 4000);
        await finger(page, 'touchend', 50, 400);
        log('walked by touch');
        await playing(page);
        const touchJump = await state(page);
        await finger(page, 'touchstart', 512, 432);
        await until(page, y => superTuxLabs.state.y < y - 40, touchJump.y, 4000);
        await finger(page, 'touchend', 512, 432);
        await playing(page);
        log('jumped by touch');
        await page.screenshot({path: path.join(shots, `level-${engine}.png`)});
        pass('rule 1: on-screen buttons walk and jump');

        const colours = await page.evaluate(() => {
            const canvas = document.getElementById('canvas');
            const pixels = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
            const found = new Set();
            let outside = 0;
            for (let i = 0; i < pixels.length; i += 4) {
                found.add(pixels[i] << 16 | pixels[i + 1] << 8 | pixels[i + 2]);
                for (const [value, steps] of [[pixels[i], 31], [pixels[i + 1], 63], [pixels[i + 2], 31]])
                    if (Math.round(Math.round(value * steps / 255) * 255 / steps) !== value) outside++;
            }
            return {size: [canvas.width, canvas.height], colours: found.size, outside};
        });
        assert.deepEqual(colours.size, [640, 480]);
        assert(colours.colours > 200, 'A real picture has many colours');
        assert.equal(colours.outside, 0, 'Every pixel is an RGB565 colour');
        assert.equal(await page.evaluate(() => gpuRequests), 0);
        pass('rule 2: RGB565 picture, no GPU context');

        assert.equal((await state(page)).sound, 'running', 'Sound runs after the tap');
        await page.evaluate(() => dispatchEvent(new Event('blur')));
        const away = await state(page);
        await page.waitForTimeout(500);
        assert.equal((await state(page)).frames, away.frames, 'Nothing moves after a click elsewhere');
        assert.equal((await state(page)).sound, 'suspended');
        await page.evaluate(() => dispatchEvent(new Event('focus')));
        await until(page, frames => superTuxLabs.state.frames > frames && superTuxLabs.state.sound === 'running', away.frames);
        pass('rule 3: a click outside the game freezes game and sound');

        await page.evaluate(() => {
            const note = text => console.log(`HOME ${performance.now().toFixed()} ms: ${text}`);
            for (const type of ['touchstart', 'pointerdown', 'pointerup', 'click']) window.addEventListener(type, () => note(type), true);
            const pause = superTuxLabs.game._labs_pause;
            superTuxLabs.game._labs_pause = on => { note(`pause ${on}`); pause(on); note('pause done'); };
        });
        const tapped = Date.now();
        await page.locator('#home').tap();
        log('HOME tapped');
        await until(page, () => superTuxLabs.silkOpen && superTuxLabs.silkMode === 1);
        log('HOME opened');
        assert(Date.now() - tapped < 15000, 'HOME answers in time');
        const held = await state(page);
        await page.waitForTimeout(1000);
        const still = await state(page);
        assert.deepEqual(still, held, 'Nothing moves while the launcher is open');
        assert.equal(still.sound, 'suspended');
        await page.screenshot({path: path.join(shots, `silk-${engine}.png`)});
        const [tileX, tileY] = await page.evaluate(() => superTuxLabs.tile);
        const box = await page.locator('#silk').boundingBox();
        await page.touchscreen.tap(box.x + tileX * box.width / 640, box.y + tileY * box.height / 480);
        await until(page, frames => !superTuxLabs.silkOpen && superTuxLabs.state.frames > frames, held.frames);
        const back = await state(page);
        assert.equal(back.level, held.level);
        assert(Math.abs(back.x - held.x) < 8 && back.time - held.time < 0.5, 'Continues at the same point');
        await until(page, () => superTuxLabs.state.sound === 'running');
        pass('rule 3: HOME freezes game and sound, the tile continues at the same point');
        assert.deepEqual(seen.errors, []);
        assert.deepEqual(seen.external, []);
        assert.deepEqual(seen.logs.filter(line => /Couldn't|not found/i.test(line)), [], 'Every needed file is in the box');
        await context.close();

        { // Rule 4: from the world map through a finished level to a reload.
            const first = await open();
            await openMap(first.page);
            // The original intro story plays by itself; Escape skips it.
            await until(first.page, () => superTuxLabs.state.level?.endsWith('intro.stl'));
            while ((await state(first.page)).level) {
                await first.page.keyboard.press('Escape', {delay: 80});
                await first.page.waitForTimeout(500);
            }
            const map = (await state(first.page)).map;
            assert(map.levels > 20);
            assert.equal(map.solved, 1, 'Only the intro is done');
            await first.page.screenshot({path: path.join(shots, `map-${engine}.png`)});
            await first.page.keyboard.press('ArrowDown', {delay: 80});
            await until(first.page, y => superTuxLabs.state.map.y > y, map.y);
            while (!(await state(first.page)).level) {
                await first.page.keyboard.press('Space', {delay: 80});
                await first.page.waitForTimeout(500);
            }
            await begin(first.page);
            await first.page.evaluate(() => superTuxLabs.game._labs_finish_level());
            await until(first.page, () => !superTuxLabs.state.level && superTuxLabs.state.map.solved === 2);
            await until(first.page, () => localStorage.getItem('pocketos-labs-supertux').includes('(2/'));
            await first.page.close();

            const second = await open({context: first.context});
            await openMap(second.page);
            await until(second.page, () => superTuxLabs.state.map.solved === 2);
            pass('rule 4: a finished level is still finished after a reload');
            await first.context.close();

            const blocked = await open({storage: false, level: LEVEL});
            await blocked.page.locator('#play').tap();
            await begin(blocked.page);
            assert.match(await blocked.page.locator('#note').textContent(), /Session only/);
            pass('rule 4: without storage the game works and says so');
            await blocked.context.close();
        }

        { // Rule 6: the list matches the box, and source and licences are present.
            for (const name of ['LICENSE.txt', 'NOTICE.txt', 'AUTHORS.txt', 'ACKNOWLEDGEMENTS.txt', 'supertux-source.zip'])
                assert(fs.statSync(path.join(site, 'supertux', name)).size > 500, name);
            const list = JSON.parse(fs.readFileSync(path.join(site, 'supertux/ASSETS.json')));
            assert(list.files.length > 1000 && list.files.every(file => file.sha256 && file.licence));
            pass('rule 6: licences, file list and source are next to the game');
        }
    } catch (error) {
        // Say what the page was doing, because a build server shows no screen.
        for (let i = 0; i < 2; i++) {
            const report = current?.evaluate(() => JSON.stringify({state: superTuxLabs.state, silk: superTuxLabs.silkOpen,
                mode: superTuxLabs.silkMode, note: document.getElementById('note').textContent}));
            log(await Promise.race([report, new Promise(done => setTimeout(done, 5000, 'The page does not answer'))]).catch(String));
        }
        for (const line of notes) log(line);
        throw error;
    } finally {
        await browser.close();
        server.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; });
