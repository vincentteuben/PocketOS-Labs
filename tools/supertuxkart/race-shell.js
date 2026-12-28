/* PocketOS Labs: real STK engine and genuine pinned Silk app switch. */
(() => {
    const canvas=document.querySelector("#canvas"), screen=document.querySelector("#silk-screen");
    const start=document.querySelector("#start"), home=document.querySelector("#home");
    const controls=document.querySelector("#controls"), status=document.querySelector("#status");
    const quality=document.querySelector("#quality"),qualityControls=document.querySelector("#quality-controls");
    const fps=document.querySelector("#fps");
    let running=false, visible=false, pending=false, shell=null, armed=false, paused=false;
    let lastFrames=0,lastTime=performance.now();
    const Module=window.Module={
        canvas, noInitialRun:true,
        print: msg=>console.log(msg),
        printErr: msg=>console.error(msg),
        onAbort: reason=>{status.textContent="Game failed: "+reason;},
        onRuntimeInitialized: ()=>{start.disabled=false;quality.disabled=false;start.textContent="Start race";status.textContent="FENIX RGB565 · Session only";},
        wgTrackReady: track=>track==="lighthouse"
    };
    const keys=new Map();
    const codes={ArrowUp:38,ArrowDown:40,ArrowLeft:37,ArrowRight:39};
    function key(code,down) {
        if(keys.get(code)===down)return;
        keys.set(code,down);
        const e=new KeyboardEvent(down?"keydown":"keyup",{code,key:code,keyCode:codes[code],which:codes[code],bubbles:true,cancelable:true});
        if(!e.keyCode){Object.defineProperty(e,"keyCode",{value:codes[code]});Object.defineProperty(e,"which",{value:codes[code]});}
        canvas.dispatchEvent(e);
    }
    function release(){for(const code of Object.keys(codes))if(keys.get(code))key(code,false);}
    for(const [id,code] of Object.entries({left:"ArrowLeft",right:"ArrowRight",accelerate:"ArrowUp",brake:"ArrowDown"})) {
        const b=document.getElementById(id);
        b.addEventListener("pointerdown",e=>{e.preventDefault();if(!running||visible)return;try{b.setPointerCapture(e.pointerId);}catch{}key(code,true);});
        for(const ev of ["pointerup","pointercancel","lostpointercapture"])b.addEventListener(ev,e=>{e.preventDefault();key(code,false);});
    }
    window.addEventListener("blur",release);
    // Every deployment gets its own URL for the shell, WASM and data.
    // Avoid mixing this release with a cached, already accepted FAST binary.
    const releaseId=document.documentElement.dataset.release;
    const versioned=file=>releaseId?file+"?v="+encodeURIComponent(releaseId):file;
    function binary(file) {
        return new Promise((resolve,reject)=>{
            const xhr=new XMLHttpRequest();
            xhr.open("GET",versioned(file));
            xhr.responseType="arraybuffer";
            xhr.timeout=120000;
            xhr.onload=()=>xhr.status===200&&xhr.response?.byteLength?resolve(xhr.response):reject(Error(file+" HTTP "+xhr.status));
            xhr.onerror=()=>reject(Error("Network error: "+file));
            xhr.ontimeout=()=>reject(Error("Timed out: "+file));
            xhr.send();
        });
    }
    function script(file) {
        return new Promise((resolve,reject)=>{
            const s=document.createElement("script");s.src=versioned(file);s.onload=resolve;s.onerror=()=>reject(Error("Script unavailable: "+file));document.body.appendChild(s);
        });
    }
    async function boot() {
        try {
            const [data,wasm]=await Promise.all([binary("game.data"),binary("supertuxkart.wasm")]);
            Module.wasmBinary=new Uint8Array(wasm);
            Module.getPreloadedPackage=(name,size)=>{
                if(!name.endsWith("game.data")||data.byteLength!==size)throw Error("Unexpected data package");
                return data;
            };
            await script("assets.js");await script("supertuxkart.js");
        } catch(e){status.textContent="Unable to load: "+e.message;console.error(e);}
    }
    quality.addEventListener("change",()=>{if(Module._stk_fenix_set_quality)Module._stk_fenix_set_quality(Number(quality.value));});
    setInterval(()=>{
        const frames=Module.fenixStats?.frames||0, now=performance.now();
        fps.textContent=running&&!visible&&frames>lastFrames?((frames-lastFrames)*1000/(now-lastTime)).toFixed(1)+" FPS":"— FPS";
        lastFrames=frames;lastTime=now;
    },1200);
    start.addEventListener("click",()=>{
        if(running||start.disabled)return;
        running=true;start.hidden=true;controls.hidden=false;home.hidden=false;
        canvas.focus();
        try {Module._stk_fenix_set_quality(Number(quality.value));Module.callMain(["--race-now","--track=lighthouse","--kart=tux","--mode=1","--numkarts=1","--laps=1","--screensize=800x600","--windowed","--no-sound","--disable-addon-karts","--disable-addon-tracks","--log=0"]);}
        catch(e){if(e!=="unwind"){status.textContent="Startup failed: "+e.message;console.error(e);}}
    });
    const ctx=screen.getContext("2d",{alpha:false}), image=ctx.createImageData(640,480);
    function restoreGame(message) {
        visible=false;screen.hidden=true;canvas.style.visibility="";
        controls.hidden=false;qualityControls.hidden=false;
        if(paused){Module._stk_pocketos_resume();paused=false;}
        canvas.focus();
        status.textContent=message||"FENIX RGB565 · Session only";
    }
    function silkError(e) {
        console.error(e);shell=null;restoreGame("Silk unavailable: "+e.message);
    }
    function draw() {
        if(!visible||!shell)return;
        try {
            shell._nb_shell_step();
            const mode=shell._nb_shell_mode();
            if(mode===1)armed=true;
            if(armed&&mode===2){restoreGame();return;}
            const src=shell.HEAPU16, offset=shell._nb_shell_pixels()>>>1, dst=image.data;
            if(offset+640*480>src.length)throw Error("Silk framebuffer outside RGB565 heap");
            for(let i=0,j=0;i<640*480;i++,j+=4){const p=src[offset+i];dst[j]=(p>>>11)*255/31;dst[j+1]=((p>>>5)&63)*255/63;dst[j+2]=(p&31)*255/31;dst[j+3]=255;}
            ctx.putImageData(image,0,0);requestAnimationFrame(draw);
        }catch(e){silkError(e);}
    }
    home.addEventListener("click",async()=>{
        if(!running||pending||!Module.stkRaceProof)return;
        if(visible){try{shell._nb_shell_home();}catch(e){silkError(e);}return;}
        pending=true;
        try {
            if(!shell){
                shell=await createNeverballSilk();
                if(!shell._nb_shell_start())throw Error("Silk boot failed");
                if(!(shell.HEAPU16 instanceof Uint16Array))throw Error("Silk RGB565 heap unavailable");
            }
            release();Module._stk_pocketos_pause();paused=true;
            visible=true;armed=false;controls.hidden=true;qualityControls.hidden=true;canvas.style.visibility="hidden";screen.hidden=false;
            shell._nb_shell_home();draw();
        }catch(e){silkError(e);}
        finally{pending=false;}
    });
    function touch(e,down) {
        if(!visible||!shell)return;
        e.preventDefault();
        const r=screen.getBoundingClientRect();
        shell._nb_shell_touch(Math.max(0,Math.min(639,Math.floor((e.clientX-r.left)*640/r.width))),
            Math.max(0,Math.min(479,Math.floor((e.clientY-r.top)*480/r.height))),down?1:0);
    }
    screen.addEventListener("pointerdown",e=>{try{screen.setPointerCapture(e.pointerId);}catch{}touch(e,true);});
    screen.addEventListener("pointermove",e=>{if(e.buttons)touch(e,true);});
    screen.addEventListener("pointerup",e=>touch(e,false));screen.addEventListener("pointercancel",e=>touch(e,false));
    window.stkSilk={get visible(){return visible;},get mode(){return shell?shell._nb_shell_mode():0;},get tile(){return shell?[shell._nb_shell_tile_x(),shell._nb_shell_tile_y()]:null;}};
    boot();
})();
