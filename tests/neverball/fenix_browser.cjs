// Test the real compiled upstream executable through a nested Labs URL.
const { chromium, webkit } = require('playwright');
const engine = process.env.BROWSER==='webkit'?'webkit':'chromium';
const assert = require('node:assert/strict');
const http = require('node:http');
const path = require('node:path');
const fs = require('node:fs');

(async () => {
    const dir = path.join(__dirname, '../../build/web');
    for (const file of ['neverball.js', 'neverball.wasm', 'neverball.data', 'neverball-source.zip'])
        assert(fs.statSync(path.join(dir, 'neverball-fenix', file)).size > 0, file);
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
        browser = await (process.env.BROWSER==='webkit'?webkit:chromium).launch();
        const context = await browser.newContext({ viewport: { width: 1194, height: 834 }, hasTouch: true, isMobile: true });
        const page = await context.newPage();
        const errors = [];
        await page.addInitScript(() => {
            const original=HTMLCanvasElement.prototype.getContext;
            window.gpuRequests=0;
            // Reproduce a browser that never resolves a persistent-storage
            // permission prompt. Play must not depend on that optional API.
            window.persistRequests=0;
            if(navigator.storage)Object.defineProperty(navigator.storage,'persist',{
                configurable:true,value:()=>{window.persistRequests++;return new Promise(()=>{});}
            });
            HTMLCanvasElement.prototype.getContext=function(kind,...args){
                if(String(kind).toLowerCase().includes('webgl')){window.gpuRequests++;throw Error('GPU context forbidden');}
                return original.call(this,kind,...args);
            };
        });
        const logs = [];
        page.on('console', msg => { logs.push(msg.text()); console.log('Browser:',msg.text()); });
        const external = [];
        page.on('pageerror', err => { errors.push(err.message); console.error('Page error:',err.message); });
        page.on('request',req=>{
            if(!req.url().startsWith(base))external.push(req.url());
        });
        page.on('requestfailed',req=>console.error('Request failed:',req.url(),req.failure()?.errorText));
        // Do not intercept same-origin data/WASM responses: WebKit's
        // request interception can stall large downloads. Block only external.
        await page.route(url=>!url.href.startsWith(base),route=>route.abort());
        await page.goto(base + 'neverball-fenix/');
        await page.locator('#run-button').waitFor();
        await page.waitForFunction(() => !document.querySelector('#run-button').disabled);
        await page.evaluate(() => { Neverball.arguments = ['--level', 'map-easy/easy.sol']; });
        await page.locator('#run-button').tap();
        try {
            await page.waitForFunction(() => Neverball.isRunning && Neverball._module && document.body.classList.contains('in-game'), null, { timeout: 60000 });
        } catch(error) {
            console.error('Launch diagnostic',await page.evaluate(()=>({
                disabled:Neverball._runButton.disabled,status:Neverball._statusBar.textContent,
                running:Neverball.isRunning,module:!!Neverball._module,persistRequests:window.persistRequests
            })));
            throw error;
        }
        assert.equal(await page.evaluate(()=>window.persistRequests),0,'Startup does not request persistent storage permission');
        await page.waitForFunction(() => {
            const c = document.querySelector('#canvas');
            return c && c.width > 0 && c.height > 0 && Neverball._module.fenixStats?.frames>=3 && Neverball._module.fenixStats?.triangles>10;
        }, null, { timeout: 30000 });
        await page.waitForTimeout(1500);
        console.log('Initial diagnostics',await page.evaluate(()=>Neverball._module.fenixStats));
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
        await page.screenshot({path: 'build/web-neverball-fenix-'+engine+'-ipad.png'});
        console.log('Opening Silk');
        const home=await page.locator('#fenix-home').boundingBox();
        console.log('Home hit test',await page.evaluate(({x,y})=>({lock:document.pointerLockElement?.id,hit:document.elementFromPoint(x,y)?.id}),{x:home.x+home.width/2,y:home.y+home.height/2}));
        await page.touchscreen.tap(home.x+home.width/2,home.y+home.height/2);
        await page.waitForFunction(()=>window.neverballSilk?.visible&&window.neverballSilk.mode===1, null, {timeout:30000});
        const held=await page.evaluate(()=>Neverball._module.fenixStats.frames);
        await page.waitForTimeout(1000);
        assert.equal(await page.evaluate(()=>Neverball._module.fenixStats.frames),held,'Game loop paused in launcher');
        await page.screenshot({path: 'build/web-neverball-silk-'+engine+'-ipad.png'});
        const [x,y]=await page.evaluate(()=>window.neverballSilk.tile);
        const box=await page.locator('#fenix-shell').boundingBox();
        await page.touchscreen.tap(box.x+x*box.width/640,box.y+y*box.height/480);
        await page.waitForFunction(frame=>!window.neverballSilk.visible&&Neverball._module.fenixStats.frames>frame,held,{timeout:30000});
        assert.equal(await page.evaluate(()=>window.gpuRequests),0,'No GPU contexts');
        assert.equal(logs.filter(line=>line.includes('PocketOS Labs: level ready')).length,1,'No level reload');
        console.log('FENIX diagnostics',await page.evaluate(()=>Neverball._module.fenixStats));
        assert.deepEqual(errors, [], 'Browser errors');
        assert.deepEqual(external, [], 'Unexpected network requests');
        console.log('PASS Neverball FENIX '+engine+': RGB565, no WebGL, level, input, real Silk home/resume, same module');
    } finally {
        if (browser) await browser.close();
        server.close();
    }
})().catch(err => { console.error(err); process.exitCode = 1; });
