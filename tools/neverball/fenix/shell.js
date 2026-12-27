// A genuine pinned PocketOS Silk host; keep the game and its filesystem alive.
(() => {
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
            if (!Neverball.isRunning || !finger || home.contains(event.target)) return;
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
    function touch(e,down) {
        if (!visible||!shell)return;
        const r=screen.getBoundingClientRect();
        shell._nb_shell_touch(Math.max(0,Math.min(639,Math.floor((e.clientX-r.left)*640/r.width))),
            Math.max(0,Math.min(479,Math.floor((e.clientY-r.top)*480/r.height))),down?1:0);
        e.preventDefault();
    }
    screen.addEventListener('pointerdown',e=>{screen.setPointerCapture(e.pointerId);touch(e,true);});
    screen.addEventListener('pointermove',e=>{if(e.buttons)touch(e,true);});
    screen.addEventListener('pointerup',e=>touch(e,false));
    screen.addEventListener('pointercancel',e=>touch(e,false));
    // Read-only browser acceptance diagnostics.
    window.neverballSilk={get visible(){return visible;},get mode(){return shell?shell._nb_shell_mode():0;},get tile(){return shell?[shell._nb_shell_tile_x(),shell._nb_shell_tile_y()]:null;}};
})();
