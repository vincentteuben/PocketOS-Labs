// Test the real compiled upstream executable through a nested Labs URL.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const http = require('node:http');
const path = require('node:path');
const fs = require('node:fs');

(async () => {
    const dir = path.join(__dirname, '../../build/web');
    for (const file of ['neverball.js', 'neverball.wasm', 'neverball.data', 'neverball-source.zip'])
        assert(fs.statSync(path.join(dir, 'neverball', file)).size > 0, file);
    const types = {'.html':'text/html', '.js':'application/javascript', '.wasm':'application/wasm',
        '.jpg':'image/jpeg', '.svg':'image/svg+xml', '.png':'image/png', '.webmanifest':'application/manifest+json'};
    const server = http.createServer((req, res) => {
        let name = new URL(req.url, 'http://localhost').pathname;
        if (name.endsWith('/')) name += 'index.html';
        const file = path.resolve(dir, '.' + name);
        if (!file.startsWith(dir + path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) {
            res.writeHead(404).end(); return;
        }
        res.writeHead(200, {'Content-Type': types[path.extname(file)] || 'application/octet-stream',
            'Content-Length': fs.statSync(file).size});
        fs.createReadStream(file).pipe(res);
    });
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    const base = 'http://127.0.0.1:' + server.address().port + '/';
    let browser;
    try {
        browser = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
        const context = await browser.newContext({ viewport: { width: 1194, height: 834 }, hasTouch: true, isMobile: true });
        const page = await context.newPage();
        const errors = [];
        const logs = [];
        page.on('console', msg => logs.push(msg.text()));
        const external = [];
        page.on('pageerror', err => errors.push(err.message));
        await page.route('**/*', route => {
            if (!route.request().url().startsWith(base)) {
                external.push(route.request().url());
                return route.abort();
            }
            return route.continue();
        });
        await page.goto(base + 'neverball/');
        await page.locator('#run-button').waitFor();
        await page.waitForFunction(() => !document.querySelector('#run-button').disabled);
        await page.evaluate(() => { Neverball.arguments = ['--level', 'map-easy/easy.sol']; });
        await page.locator('#run-button').tap();
        await page.waitForFunction(() => Neverball.isRunning && Neverball._module && document.body.classList.contains('in-game'), null, { timeout: 120000 });
        await page.waitForFunction(() => {
            const c = document.querySelector('#canvas');
            return c && c.width > 0 && c.height > 0 &&
                (c.getContext('webgl') || c.getContext('webgl2') || c.getContext('experimental-webgl'));
        }, null, { timeout: 30000 });
        await page.waitForTimeout(1500);
        assert(logs.some(line => line.includes('PocketOS Labs: level ready')), 'Selected level must load');
        const first = await page.locator('#canvas').screenshot();
        await page.keyboard.press('Enter');
        await page.keyboard.down('ArrowLeft');
        await page.waitForTimeout(900);
        await page.keyboard.up('ArrowLeft');
        await page.touchscreen.tap(420, 390);
        await page.waitForTimeout(600);
        const second = await page.locator('#canvas').screenshot();
        assert(first.length > 2000, 'Rendered canvas screenshot must contain image detail');
        assert(second.length > 2000 && !first.equals(second), 'Frame changes after input');
        await page.screenshot({path: 'build/web-neverball-ipad.png'});
        assert.deepEqual(errors, [], 'Browser errors');
        assert.deepEqual(external, [], 'Unexpected network requests');
        console.log('PASS Neverball WASM: bundled level, WebGL canvas, iPad viewport, keyboard/touch, no external requests');
    } finally {
        if (browser) await browser.close();
        server.close();
    }
})().catch(err => { console.error(err); process.exitCode = 1; });
