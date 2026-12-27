// A genuine pinned PocketOS Silk host; keep the game and its filesystem alive.
(() => {
    // The upstream first-run click waits for navigator.storage.persist().
    // Safari can leave that permission promise pending. Persistence is not
    // required for gameplay: IDBFS still loads/saves normally without it.
    // Use one guarded launch path for clicks, keyboard activation and touch.
    const play = Neverball._runButton;
    let launching = false;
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
                status.textContent='';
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
