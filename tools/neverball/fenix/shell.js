// A genuine pinned PocketOS Silk host; keep the game and its filesystem alive.
(() => {
    // The upstream first-run click waits for navigator.storage.persist().
    // Safari can leave that permission promise pending. Persistence is not
    // required for gameplay: IDBFS still loads/saves normally without it.
    // Use one guarded launch path for clicks, keyboard activation and touch.
    const play = Neverball._runButton;
    let launching = false;
    let preparing = null;
    // Safari/WebKit can stall the generated Emscripten fetch/streaming
    // loader. Supply its documented preloaded package and wasmBinary hooks
    // using ordinary ArrayBuffer downloads, with explicit network errors.
    function binary(file,progress) {
        return new Promise((resolve,reject) => {
            const req=new XMLHttpRequest();
            req.open('GET',new URL(file,document.baseURI).href);
            req.responseType='arraybuffer';
            req.timeout=90000;
            req.onprogress=e=>{if(progress&&e.lengthComputable)progress(e.loaded/e.total);};
            req.onload=()=>{
                if(req.status===200&&req.response?.byteLength)resolve(req.response);
                else reject(Error(file+' HTTP '+req.status));
            };
            req.onerror=()=>reject(Error('Network error: '+file));
            req.ontimeout=()=>reject(Error('Download timed out: '+file));
            req.onabort=()=>reject(Error('Download cancelled: '+file));
            req.send();
        });
    }
    const originalFilesystem=Neverball.initFilesystem;
    Neverball.initFilesystem=async function() {
        console.log('PocketOS FENIX: mounting saved data');
        const fs=this._module.FS, idb=this._module.IDBFS;
        // WebKit can leave both IndexedDB callbacks and timer callbacks
        // pending indefinitely. The iPad target prioritizes a playable
        // session; do not touch or overwrite the user's existing IDB saves.
        const ua=navigator.userAgent;
        const webkit=/AppleWebKit\//.test(ua)&&!/(Chrome|Chromium|Edg|OPR)\//.test(ua);
        if(webkit) {
            fs.mkdir('/neverball');
            window.neverballSaveMode='session';
            console.log('PocketOS FENIX: WebKit session filesystem ready');
            return;
        }
        const remote=idb.getRemoteSet;
        // An IndexedDB open/cursor may never call back (WebKit private mode
        // or blocked storage). Bound the remote read before reconciliation.
        // Ignore late callbacks, so no restore can overwrite session data.
        if(typeof remote==='function')idb.getRemoteSet=(mount,callback)=>{
            let settled=false;
            const finish=(...result)=>{
                if(settled)return;
                settled=true;clearTimeout(timer);callback(...result);
            };
            const timer=setTimeout(()=>finish(Error('Save storage timed out')),4000);
            try{remote.call(idb,mount,finish);}catch(error){finish(error);}
        };
        try {
            await originalFilesystem.call(this);
            window.neverballSaveMode='persistent';
            console.log('PocketOS FENIX: saved data ready');
        } catch(error) {
            // The underlying /neverball directory is MEMFS. Never delete or
            // write the blocked database; continue with a session-only mount.
            if(!fs.analyzePath('/neverball').exists)fs.mkdir('/neverball');
            else if(fs.lookupPath('/neverball',{follow_mount:false}).node.mounted)fs.unmount('/neverball');
            window.neverballSaveMode='session';
            console.warn('PocketOS FENIX: save storage unavailable; session only',error);
        } finally {
            idb.getRemoteSet=remote;
        }
    };
    Neverball.prepareApp=function() {
        if(preparing)return preparing;
        preparing=(async()=>{
            this.setProgress(0);
            this.setStatusText('Downloading FENIX and level data…');
            let [data,wasm]=await Promise.all([
                binary('neverball.data',p=>this.setProgress(p*.9)),
                binary('neverball.wasm')
            ]);
            console.log('PocketOS FENIX: binary downloads ready',data.byteLength,wasm.byteLength);
            this.setStatusText('Initializing FENIX…');
            await this.initRuntime(config=>Neverball_createEmscriptenModule({
                ...config,
                // Downloads already have their own status/progress. Do not
                // defer Emscripten runtime initialization to nested timers.
                setStatus:undefined,
                monitorRunDependencies:n=>console.log('PocketOS FENIX: runtime dependencies',n),
                wasmBinary:new Uint8Array(wasm),
                getPreloadedPackage:(name,size)=>{
                    if(!name.endsWith('neverball.data')||data.byteLength!==size)
                        throw Error('Unexpected game data package');
                    return data;
                }
            }));
            if(!this._module)throw Error('FENIX initialization failed');
            this.setProgress(1);
            this.setStatusText('Ready to play.');
        })().catch(error=>{preparing=null;throw error;});
        return preparing;
    };
    // neverball.js is deferred until this host has installed its replacement
    // loader. No persistent permission or automatic first-run prompt.
    Neverball.prepareLauncher=function() {
        if(!launching&&!Neverball.isRunning)play.disabled=false;
    };
    async function launch(event) {
        if (play.disabled || launching || Neverball.isRunning) return;
        event.preventDefault();
        launching = true;
        play.disabled = true;
        Neverball.setStatusText('Starting FENIX…');
        console.log('PocketOS FENIX: Play activated');
        try {
            if (!Neverball._module) {
                console.log('PocketOS FENIX: preparing runtime');
                await Neverball.prepareApp();
            }
            if (!Neverball._module) throw Error('Game runtime did not load');
            console.log('PocketOS FENIX: entering game');
            Neverball.run();
            if(window.neverballSaveMode==='session')status.textContent='Session only · saves unavailable';
        } catch (error) {
            Neverball.setStatusText('Unable to start: ' + error.message);
            console.error(error);
        } finally {
            launching = false;
            if (!Neverball.isRunning) play.disabled = false;
        }
    }
    play.removeEventListener('click', Neverball.events.runButtonClick);
    play.addEventListener('click', launch);
    play.addEventListener('touchend', launch, {passive:false});

    const home = document.getElementById('fenix-home');
    const screen = document.getElementById('fenix-shell');
    const game = document.getElementById('canvas');
    // SDL can change the canvas stacking order when starting its window.
    // The host navigation must stay above either software framebuffer.
    const overlay = document.getElementById('overlay');
    overlay.style.zIndex='100';
    overlay.style.pointerEvents='auto';
    home.style.pointerEvents='auto';
    screen.style.zIndex='10';
    // SDL requests relative mouse mode at the start of a level. On a
    // touchscreen there is no reason to lock the mouse pointer to the game:
    // Chrome's lock retargets the HOME tap to the canvas.
    const touchDevice = navigator.maxTouchPoints > 0;
    if (touchDevice) {
        game.requestPointerLock = () => Promise.resolve();
        game.webkitRequestPointerLock = () => {};
        Neverball.pauseOnPointerRelease = false;
        document.addEventListener('pointerlockchange', () => {
            if (document.pointerLockElement === game) document.exitPointerLock();
        });
        document.addEventListener('touchstart', event => {
            const finger=event.changedTouches[0], rect=home.getBoundingClientRect();
            if (!Neverball.isRunning || !finger) return;
            if (finger.clientX>=rect.left && finger.clientX<=rect.right &&
                finger.clientY>=rect.top && finger.clientY<=rect.bottom) {
                event.preventDefault();
                event.stopImmediatePropagation();
                home.click();
            }
        }, {capture:true, passive:false});
    }
    window.addEventListener('keydown',event=>{
        if(event.code==='Home'&&Neverball.isRunning){event.preventDefault();home.click();}
    },true);
    const ctx = screen.getContext('2d',{alpha:false});
    const image = ctx.createImageData(640,480);
    let shell, visible = false, armed = false;
    let generation = 0, pending = false;
    const status = document.getElementById('fenix-status');
    function draw() {
        if (!visible || !shell) return;
        shell._nb_shell_step();
        const mode = shell._nb_shell_mode();
        if (mode === 1) armed = true;
        if (armed && mode === 2) {
            visible = false;
            screen.hidden = true;
            game.style.visibility = '';
            home.textContent = 'HOME';
            Neverball._module._nb_resume_clock();
            Neverball.resumeEmscriptenLoop();
            game.focus();
            return;
        }
        const src = shell.HEAPU16, offset = shell._nb_shell_pixels() >>> 1, out = image.data;
        for (let i=0,j=0;i<640*480;i++,j+=4) {
            const p=src[offset+i];
            out[j]=(p>>>11)*255/31;out[j+1]=((p>>>5)&63)*255/63;out[j+2]=(p&31)*255/31;out[j+3]=255;
        }
        ctx.putImageData(image,0,0);
        requestAnimationFrame(draw);
    }
    home.addEventListener('click', async () => {
        if (!Neverball.isRunning || pending) return;
        if (visible) {shell._nb_shell_home();return;}
        pending=true;
        const id=++generation;
        try {
            if (!shell) {
                status.textContent='Starting Silk…';
                shell=await createNeverballSilk();
                if(!shell._nb_shell_start())throw Error('Silk boot failed');
                status.textContent=window.neverballSaveMode==='session'?'Session only · saves unavailable':'';
            }
            if(id!==generation||!Neverball.isRunning)return;
            Neverball.pauseOnPointerRelease=false;
            if (document.pointerLockElement===game) document.exitPointerLock();
            Neverball.pauseEmscriptenLoop();
            visible=true;armed=false;
            shell._nb_shell_home();
            game.style.visibility='hidden';
            screen.hidden=false;
            home.textContent='HOME';
            draw();
        } catch(e) {status.textContent='Silk unavailable';console.error(e);}
        finally {pending=false;}
    });
    function touch(x,y,down) {
        if (!visible||!shell)return;
        const r=screen.getBoundingClientRect();
        shell._nb_shell_touch(Math.max(0,Math.min(639,Math.floor((x-r.left)*640/r.width))),
            Math.max(0,Math.min(479,Math.floor((y-r.top)*480/r.height))),down?1:0);
    }
    // Real touch events are handled directly; do not double-submit their
    // compatibility pointer events. Mouse and pen still use pointer capture.
    const pointer = (e,down) => {
        if(e.pointerType==='touch')return;
        e.preventDefault();
        touch(e.clientX,e.clientY,down);
    };
    screen.addEventListener('pointerdown',e=>{
        if(e.pointerType!=='touch')screen.setPointerCapture(e.pointerId);
        pointer(e,true);
    });
    screen.addEventListener('pointermove',e=>{if(e.buttons)pointer(e,true);});
    screen.addEventListener('pointerup',e=>pointer(e,false));
    screen.addEventListener('pointercancel',e=>pointer(e,false));
    let fingerId = null;
    const finger = (e,down) => {
        if(!visible)return;
        if(e.type==='touchstart' && fingerId===null)
            fingerId=e.changedTouches[0]?.identifier;
        const p=Array.from(e.changedTouches).find(t=>t.identifier===fingerId);
        if(!p)return;
        e.preventDefault();
        e.stopPropagation();
        touch(p.clientX,p.clientY,down);
        if(!down)fingerId=null;
    };
    screen.addEventListener('touchstart',e=>finger(e,true),{passive:false});
    screen.addEventListener('touchmove',e=>finger(e,true),{passive:false});
    screen.addEventListener('touchend',e=>finger(e,false),{passive:false});
    screen.addEventListener('touchcancel',e=>finger(e,false),{passive:false});
    // Read-only browser acceptance diagnostics.
    window.neverballSilk={get visible(){return visible;},get mode(){return shell?shell._nb_shell_mode():0;},get tile(){return shell?[shell._nb_shell_tile_x(),shell._nb_shell_tile_y()]:null;}};
})();
