// The page around SuperTux: honest download, saving, and the real Silk HOME.
(() => {
    'use strict';
    const byId = id => document.getElementById(id);
    const canvas = byId('canvas'), silkCanvas = byId('silk'), home = byId('home');
    const play = byId('play'), status = byId('status'), progress = byId('progress'), note = byId('note');
    const SAVE_KEY = 'pocketos-labs-supertux';
    const USER_FOLDER = '/home/web_user/.local/share/supertux2';
    const expected = document.body.dataset;

    let game = null, silk = null, silkOpen = false, launcherSeen = false, busy = false, resting = false, saveMode = 'persistent';

    // Contract rule 5: only the exact expected data file reaches the engine.
    async function download() {
        const response = await fetch('supertux.zip');
        if (!response.ok) throw Error(`Het spelbestand is niet gevonden (${response.status}).`);
        const total = Number(expected.bytes), parts = [];
        let received = 0;
        const reader = response.body.getReader();
        for (;;) {
            const {done, value} = await reader.read();
            if (done) break;
            parts.push(value);
            received += value.length;
            progress.value = Math.min(1, received / total);
        }
        const data = new Uint8Array(await new Blob(parts).arrayBuffer());
        const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', data));
        const hash = Array.from(digest, byte => byte.toString(16).padStart(2, '0')).join('');
        if (hash !== expected.sha256) throw Error('Het spelbestand is beschadigd of onvolledig.');
        return data;
    }

    // Contract rule 4: small text files in localStorage, which Safari writes at once.
    function restore(fs) {
        fs.mkdirTree(USER_FOLDER);
        let files = {};
        try {
            files = JSON.parse(localStorage.getItem(SAVE_KEY)) || {};
        } catch (error) {
            console.warn('SuperTux: saved progress is not readable', error);
        }
        for (const [name, text] of Object.entries(files)) {
            if (typeof text !== 'string' || name.split('/').includes('..')) continue;
            const path = `${USER_FOLDER}/${name}`;
            fs.mkdirTree(path.slice(0, path.lastIndexOf('/')));
            fs.writeFile(path, text);
        }
    }

    function collect(fs, folder = '', files = {}) {
        for (const name of fs.readdir(`${USER_FOLDER}/${folder}`)) {
            if (name === '.' || name === '..') continue;
            const path = folder + name;
            if (fs.isDir(fs.stat(`${USER_FOLDER}/${path}`).mode)) collect(fs, path + '/', files);
            else if (name === 'config' || name.endsWith('.stsg')) files[path] = fs.readFile(`${USER_FOLDER}/${path}`, {encoding: 'utf8'});
        }
        return files;
    }

    function save() {
        try {
            localStorage.setItem(SAVE_KEY, JSON.stringify(collect(game.FS)));
            saveMode = 'persistent';
        } catch (error) {
            saveMode = 'session';
            console.warn('SuperTux: storage unavailable', error);
        }
        showSaveMode();
    }

    function showSaveMode() {
        note.textContent = resting ? 'Pauze: tik op het spel' : saveMode === 'session' ? 'Session only: voortgang wordt niet bewaard' : '';
    }

    function fail(error) {
        console.error(error);
        byId('start').hidden = false;
        byId('bar').hidden = true;
        progress.hidden = true;
        status.textContent = `${error.message || error} Probeer het opnieuw.`;
        play.textContent = 'Opnieuw proberen';
        play.disabled = false;
    }

    async function start() {
        if (play.disabled) return;
        play.disabled = true;
        progress.hidden = false;
        progress.value = 0;
        status.textContent = 'Het spel wordt opgehaald…';
        try {
            // Play through the normal media channel, also with the iPad's silent switch on.
            if (navigator.audioSession) navigator.audioSession.type = 'playback';
        } catch { /* Not every browser lets a page choose. */ }
        try {
            const data = await download();
            status.textContent = 'Tux wordt wakker…';
            const module = await createSuperTux({
                canvas,
                print: text => console.log(text),
                printErr: text => console.warn(text),
                labsSaved: save,
                onAbort: reason => fail(Error(`SuperTux is gestopt (${reason}).`)),
            });
            module.FS.writeFile('/supertux.zip', data);
            restore(module.FS);
            // HOME must open at once, so prepare the launcher before the game runs.
            await prepareSilk().catch(error => console.error(error));
            game = module;
            const code = module.callMain(window.superTuxLabs.arguments);
            if (code) throw Error('SuperTux kon niet starten.');
            byId('start').hidden = true;
            byId('bar').hidden = false;
            save();
            canvas.focus();
        } catch (error) {
            game = null;
            fail(error);
        }
    }

    async function prepareSilk() {
        if (silk) return;
        const module = await createSuperTuxSilk();
        if (!module._nb_shell_start()) throw Error('Silk did not start');
        silk = module;
    }

    // Contract rule 3: HOME freezes the game and opens the pinned launcher.
    async function openHome() {
        if (!game || busy) return;
        if (silkOpen) {
            silk._nb_shell_home();
            return;
        }
        busy = true;
        game._labs_pause(1);
        try {
            await prepareSilk();
            save();
            silkOpen = true;
            launcherSeen = false;
            silk._nb_shell_home();
            canvas.hidden = true;
            silkCanvas.hidden = false;
            requestAnimationFrame(drawSilk);
        } catch (error) {
            console.error(error);
            note.textContent = 'Silk unavailable';
            game._labs_pause(0);
        } finally {
            busy = false;
        }
    }

    const silkContext = silkCanvas.getContext('2d', {alpha: false});
    const silkImage = silkContext.createImageData(640, 480);

    function drawSilk() {
        if (!silkOpen) return;
        silk._nb_shell_step();
        const mode = silk._nb_shell_mode();
        if (mode === 1) launcherSeen = true;
        if (launcherSeen && mode === 2) {
            silkOpen = false;
            silkCanvas.hidden = true;
            canvas.hidden = false;
            canvas.focus();
            game._labs_pause(0);
            return;
        }
        const pixels = silk.HEAPU16, first = silk._nb_shell_pixels() >>> 1, out = silkImage.data;
        for (let i = 0, j = 0; i < 640 * 480; i++, j += 4) {
            const pixel = pixels[first + i];
            out[j] = (pixel >>> 11) * 255 / 31;
            out[j + 1] = (pixel >>> 5 & 63) * 255 / 63;
            out[j + 2] = (pixel & 31) * 255 / 31;
            out[j + 3] = 255;
        }
        silkContext.putImageData(silkImage, 0, 0);
        requestAnimationFrame(drawSilk);
    }

    function silkTouch(event, down) {
        event.preventDefault();
        const box = silkCanvas.getBoundingClientRect();
        const clamp = (value, size) => Math.max(0, Math.min(size - 1, Math.floor(value * size)));
        silk._nb_shell_touch(clamp((event.clientX - box.left) / box.width, 640),
            clamp((event.clientY - box.top) / box.height, 480), down ? 1 : 0);
    }

    silkCanvas.addEventListener('pointerdown', event => {
        silkCanvas.setPointerCapture(event.pointerId);
        silkTouch(event, true);
    });
    silkCanvas.addEventListener('pointermove', event => { if (event.buttons) silkTouch(event, true); });
    for (const name of ['pointerup', 'pointercancel']) silkCanvas.addEventListener(name, event => silkTouch(event, false));

    /** The game and its sound stand still while the player is somewhere else. */
    function rest(on) {
        if (!game || silkOpen || busy) return;
        resting = on;
        game._labs_pause(on ? 1 : 0);
        showSaveMode();
    }

    window.addEventListener('blur', () => rest(true));
    window.addEventListener('focus', () => rest(false));
    document.addEventListener('visibilitychange', () => rest(document.hidden || !document.hasFocus()));
    // iOS can stop the sound after a call or a lock; any touch brings it back.
    for (const name of ['pointerdown', 'keydown']) window.addEventListener(name, () => rest(false), true);
    window.addEventListener('keydown', event => {
        if (event.code !== 'Home' || !game) return;
        event.preventDefault();
        event.stopImmediatePropagation();
        openHome();
    }, true);
    canvas.addEventListener('contextmenu', event => event.preventDefault());
    home.addEventListener('click', openHome);
    play.addEventListener('click', start);

    // Read-only for the acceptance test, except the start arguments.
    window.superTuxLabs = {
        arguments: [],
        get game() { return game; },
        get state() { return game ? JSON.parse(game.UTF8ToString(game._labs_state())) : null; },
        get saveMode() { return saveMode; },
        get silkOpen() { return silkOpen; },
        get silkMode() { return silk ? silk._nb_shell_mode() : 0; },
        get tile() { return silk ? [silk._nb_shell_tile_x(), silk._nb_shell_tile_y()] : null; },
    };
})();
