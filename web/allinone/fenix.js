// Engine-only adapters for the already published CPU/FENIX ports.
// Do not load either game's HTML, shell.js, silk.js or service worker.
(function(root) {
    "use strict";
    const scripts = new Map();
    const routes = {NEVERBALL:"neverball-fenix/", STK:"supertuxkart-fenix-race/"};
    function script(url) {
        if (scripts.has(url)) return scripts.get(url);
        const promise = new Promise((resolve,reject) => {
            const tag = document.createElement("script");
            tag.src = url;
            tag.onload = resolve;
            tag.onerror = () => {tag.remove();reject(Error("Engine script unavailable"));};
            document.head.appendChild(tag);
        }).catch(error => {scripts.delete(url);throw error;});
        scripts.set(url,promise);
        return promise;
    }
    function binary(url,progress) {
        return new Promise((resolve,reject) => {
            const req = new XMLHttpRequest();
            req.open("GET",url);req.responseType="arraybuffer";req.timeout=120000;
            req.onprogress = e => {if(e.lengthComputable) progress?.(e.loaded/e.total);};
            req.onload = () => req.status===200 && req.response?.byteLength
                ? resolve(req.response) : reject(Error("Engine asset unavailable (HTTP "+req.status+")"));
            req.onerror = () => reject(Error("Engine network error"));
            req.ontimeout = () => reject(Error("Engine download timed out"));
            req.send();
        });
    }
    function bounded(promise, message, ms=120000) {
        let timer;
        return Promise.race([promise,new Promise((_,reject) => {
            timer=setTimeout(()=>reject(Error(message)),ms);
        })]).finally(()=>clearTimeout(timer));
    }
    const keyCodes = {ArrowUp:38,ArrowDown:40,ArrowLeft:37,ArrowRight:39,Space:32,Enter:13,Escape:27};
    function key(canvas,code,down) {
        const value = keyCodes[code] || 0;
        const event = new KeyboardEvent(down?"keydown":"keyup",
            {code,key:code==="Space"?" ":code,bubbles:true,cancelable:true,keyCode:value,which:value});
        if (!event.keyCode && value) {
            Object.defineProperty(event,"keyCode",{value});
            Object.defineProperty(event,"which",{value});
        }
        canvas.dispatchEvent(event);
    }
    function engine(module,canvas,initial,pause,resume) {
        let running=false,started=false,frame=-1,pixels=null,width=0,height=0;
        const pressed=new Set();
        return {
            canvas, get width(){return width;}, get height(){return height;},
            get frames(){return module.fenixStats?.frames || 0;},
            get running(){return running;},
            step(){},
            pixels() {
                const f=module.fenixStats?.frames, image=module.fenixImage;
                if(!image || f===frame) return null;
                if(!image.width || !image.height || image.width*image.height>1920*1080) return null;
                frame=f;width=image.width;height=image.height;
                if(!pixels||pixels.length!==width*height) pixels=new Uint16Array(width*height);
                const src=image.data;
                for(let i=0,j=0;i<pixels.length;i++,j+=4)
                    pixels[i]=((src[j]>>3)<<11)|((src[j+1]>>2)<<5)|(src[j+2]>>3);
                return pixels;
            },
            key(code,down) {
                if(down&&!pressed.has(code)){pressed.add(code);key(canvas,code,true);}
                else if(!down&&pressed.delete(code))key(canvas,code,false);
            },
            pause() {
                for(const code of [...pressed])this.key(code,false);
                if(running){pause();running=false;}
            },
            resume() {
                if(running)return;
                if(!started){initial();started=true;}
                else resume();
                running=true;
                canvas.focus({preventScroll:true});
            }
        };
    }
    async function create(id,{canvas,base,onStatus,onQuit}) {
        if(!routes[id])throw Error("Unknown FENIX engine");
        const dir=new URL(routes[id],base);
        // Bind all bytes to the last published release when available, rather
        // than accidentally combining cached JS and an updated data package.
        let release="";
        try {
            const response=await fetch(new URL("fastlane-releases.json",base),{cache:"no-store"});
            if(response.ok) {
                const meta=await response.json();
                release=meta.stable?.[id==="STK"?"stk-race":"neverball"]?.sha || "";
            }
        } catch(_) {}
        const url=file=>{
            const target=new URL(file,dir);
            if(/^[a-f0-9]{40}$/.test(release)) target.searchParams.set("v",release);
            return target.href;
        };
        onStatus("Downloading FENIX engine and licensed visual data…");
        const dataFile=id==="STK"?"game.data":"neverball.data";
        const wasmFile=id==="STK"?"supertuxkart.wasm":"neverball.wasm";
        const [data,wasm]=await Promise.all([
            binary(url(dataFile),p=>onStatus("Downloading game data · "+Math.round(p*100)+"%")),
            binary(url(wasmFile))
        ]);
        const config={
            canvas,noInitialRun:true,wasmBinary:new Uint8Array(wasm),
            locateFile:path=>url(path),
            getPreloadedPackage(name,size) {
                // Emscripten passes locateFile's versioned URL back here.
                // Compare the actual path and release, not a string suffix.
                const requested=new URL(name,dir),expected=new URL(url(dataFile));
                if(requested.origin!==expected.origin||requested.pathname!==expected.pathname||
                    (requested.search&&requested.search!==expected.search)||data.byteLength!==size)
                    throw Error("Unexpected data package");
                return data;
            },
            print:msg=>console.log(msg),printErr:msg=>console.warn(msg)
        };
        canvas.requestPointerLock=()=>Promise.resolve();
        canvas.webkitRequestPointerLock=()=>{};
        onStatus("Initializing FENIX…");
        if(id==="NEVERBALL") {
            // The upstream audio backend in this existing port is silent.
            // No upstream launcher or network package UI is needed.
            root.Neverball={refreshReplays(){},quit(){onQuit();}};
            await script(url("neverball.js"));
            const module=await bounded(root.Neverball_createEmscriptenModule(config),"Neverball initialization timed out");
            if(!module.FS.analyzePath("/neverball").exists)module.FS.mkdir("/neverball");
            return engine(module,canvas,()=>module.callMain([]),
                ()=>module.pauseMainLoop(),
                ()=>{module._nb_resume_clock();module.resumeMainLoop();});
        }
        // The existing STK binary is independent of its separate Silk module.
        const ready=new Promise((resolve,reject)=>{
            root.Module={...config,wgTrackReady:track=>track==="lighthouse",
                onRuntimeInitialized:()=>resolve(root.Module),
                onAbort:reason=>reject(Error("STK: "+reason))};
        });
        await script(url("assets.js"));
        await script(url("supertuxkart.js"));
        const module=await bounded(ready,"SuperTuxKart initialization timed out");
        return engine(module,canvas,()=>{
            module._stk_fenix_set_quality(1);
            try { module.callMain(["--race-now","--track=lighthouse","--kart=tux","--mode=1","--numkarts=1",
                "--laps=1","--screensize=800x600","--windowed","--no-sound","--disable-addon-karts",
                "--disable-addon-tracks","--log=0"]); }
            catch(error){if(error!=="unwind")throw error;}
        },()=>module._stk_pocketos_pause(),()=>module._stk_pocketos_resume());
    }
    root.AllInOneFenix=Object.freeze({create});
})(globalThis);
