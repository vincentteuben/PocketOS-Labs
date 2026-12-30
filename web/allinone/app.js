// One physical browser device; all native applications run in the same Core.
// External games are loaded as engines, never as separately booted PocketOS pages.
(async function() {
    "use strict";
    const $=id=>document.getElementById(id);
    const screen=$("screen"), stage=$("stage"), graphics=screen.getContext("2d",{alpha:false});
    const names=["","DOOM","WOLF3D","NEVERBALL","STK"];
    const titles=["","DOOM","Wolfenstein 3D","Neverball · FENIX","SuperTuxKart · FENIX"];
    const guests=new Map(), lifetime=new Map(), fingers=new Map(), held=new Set(), copied=new Map();
    const Store="pocketos.allinone.file.";
    const palette=new Uint32Array(65536);
    for(let i=0;i<palette.length;i++){
        const r=i>>11,g=i>>5&63,b=i&31;
        palette[i]=(0xff000000|(b<<3|b>>2)<<16|(g<<2|g>>4)<<8|r<<3|r>>2)>>>0;
    }
    let hellyard=null;
    let core=null,w=1280,h=720,epoch=0,image=null,rgba=null,last=-1,booting=false,foreground=0;
    let ctx=null,speaker=null,mic=null,micNode=null,micSink=null,micSource=null;
    let guestPointer=0, guestCapacity=0;
    const gameFiles=new AllInOneClassic.FileSelection();
    let selectedActive="", nativeFrames=0;
    const revisions=new Map();
    const deck=new PocketOSTouchDeck.State(), deckButtons=[];
    let deckProfile="", fpsFrames=0, fpsTime=0;
    let deckVisible=true, deckImmersive=false, deckState=PocketOSTouchDeck.zero();
    try{deckVisible=localStorage.getItem(Store+"touch-deck")!=="off";}catch(_){}
    function deckShowMenu(show) {
        $("deckMenu").hidden=!show;$("deckMore").setAttribute("aria-expanded",String(show));
    }
    function deckReset() {
        deck.clear();deckButtons.forEach(b=>b.classList.remove("pressed"));deckState=PocketOSTouchDeck.zero();
        core?._allinone_gamepad(0,0,0,0,0,0,0,0);for(const guest of guests.values())guest.gamepad?.(0);
    }
    function currentDeck() {
        if(!isBooted()||document.hidden||pulse()||!core._allinone_game_ready())return "";
        if(foreground)return guests.has(foreground)&&!guests.get(foreground).failed?.()?names[foreground]:"";
        return ["YUANA","CASIBARI","GRAVITOM"].includes(active())?active():"";
    }
    function bindDeckButton(b) {
        b.addEventListener("pointerdown",e=>{
            if(!deckProfile||!deckVisible||e.button>0)return;
            e.preventDefault();wakeAudio();try{b.setPointerCapture(e.pointerId);}catch(_){}
            deck.down(e.pointerId,b.dataset.pad,performance.now());deckUpdate(performance.now());
        });
        for(const name of ["pointerup","pointercancel","lostpointercapture"])b.addEventListener(name,e=>{
            const contact=deck.contacts.get(e.pointerId);
            if(name==="lostpointercapture"&&contact?.until!==Infinity)return;
            deck.up(e.pointerId,performance.now(),name!=="pointerup");deckUpdate(performance.now());
        });
    }
    function layoutDeck(profile) {
        deckReset();deckShowMenu(false);deckProfile=profile;
        $("touchDeck").dataset.profile=profile;
        const spec=PocketOSTouchDeck.profiles[profile];
        for(const [selector,entries] of [[".deck-move",spec?.move],[".deck-actions",spec?.actions]]){
            const parent=document.querySelector(selector);parent.replaceChildren();
            if(selector===".deck-move")parent.style.setProperty("--deck-columns",spec?.columns||3);
            for(const [action,label,name,primary] of entries||[]){
                const b=document.createElement(action?"button":"span");
                if(action){b.dataset.pad=action;b.textContent=label;b.setAttribute("aria-label",name);if(primary)b.classList.add("primary");bindDeckButton(b);}
                parent.append(b);
            }
        }
        deckButtons.splice(0,deckButtons.length,...document.querySelectorAll("[data-pad]"));
        $("stkQuality").hidden=profile!=="STK";
        if(profile==="STK"){
            $("quality").value=String(guests.get(4).quality());
            fpsTime=performance.now();fpsFrames=guests.get(4).frames;
        }
    }
    function deckPresentation() {
        const profile=currentDeck();
        if(profile!==deckProfile)layoutDeck(profile);
        $("touchDeck").hidden=!profile;
        $("touchDeckControls").hidden=!deckVisible;
        $("deckToggle").textContent=deckVisible?"Touch on":"Touch off";
        $("deckToggle").setAttribute("aria-pressed",String(deckVisible));
        document.body.classList.toggle("deck-immersive",!!profile&&deckImmersive);
        $("deckFullscreen").textContent=deckImmersive?"Exit fullscreen":"Fullscreen";
        if(core)$("touchDeck").dataset.theme=core._allinone_theme_dark()?"dark":"light";
    }
    function deckUpdate(now) {
        if(!deckProfile||$("touchDeck").hidden)return;
        let physical=null;
        if(document.hasFocus())try{physical=Array.from(navigator.getGamepads?.()||[]).find(p=>p?.connected&&p.mapping==="standard");}catch(_){}
        const state=deck.sample(now,PocketOSTouchDeck.physical(physical));deckState=state;
        for(const b of deckButtons)b.classList.toggle("pressed",deck.held(b.dataset.pad));
        core._allinone_gamepad(deckVisible||physical?1:0,state.buttons,state.left_x,state.left_y,state.right_x,state.right_y,state.left_trigger,state.right_trigger);
        guests.get(foreground)?.gamepad?.(core._allinone_guest_mask());
        if(deckProfile==="STK"&&now-fpsTime>=500){
            const frames=guests.get(4).frames;
            $("stkFps").textContent=((frames-fpsFrames)*1000/(now-fpsTime)).toFixed(1)+" FPS";
            fpsFrames=frames;fpsTime=now;
        }
    }
    $("quality").onchange=()=>{
        if(deckProfile==="STK")guests.get(4).quality(Number($("quality").value));
        guests.get(4)?.canvas?.focus({preventScroll:true});
    };
    $("deckToggle").onclick=()=>{
        deckVisible=!deckVisible;deckReset();deckPresentation();
        try{localStorage.setItem(Store+"touch-deck",deckVisible?"on":"off");}catch(_){}
    };
    $("deckMore").onclick=()=>deckShowMenu($("deckMenu").hidden);
    $("deckHome").onclick=()=>{deckShowMenu(false);home();};
    $("deckPulse").onclick=()=>{deckShowMenu(false);togglePulse();};
    $("deckFullscreen").onclick=()=>{$("fullscreen").click();deckShowMenu(false);};
    document.addEventListener("fullscreenchange",()=>{if(!document.fullscreenElement&&deckImmersive){deckImmersive=false;deckPresentation();}});
    const say=message=>{$("status").textContent=message;};
    const str=ptr=>ptr?core.UTF8ToString(ptr):"";
    const active=()=>core?str(core._allinone_active()):"";
    const pulse=()=>!!core?._allinone_pulse_open();
    const isBooted=()=>!!core?._allinone_booted();
    // Stable ports live at the Pages root, even if ALL IN ONE is a sprint preview.
    const allInOneURL=new URL("./",document.baseURI);
    const siteBase=allInOneURL.pathname.includes("/preview/")
        ?new URL(allInOneURL.pathname.split("/preview/")[0]+"/",allInOneURL)
        :new URL("../",allInOneURL);
    function bytes(data,fn) {
        const ptr=core._malloc(Math.max(1,data.length));
        if(!ptr)throw Error("Not enough memory");
        try{core.HEAPU8.set(data,ptr);return fn(ptr,data.length);}
        finally{core._free(ptr);}
    }
    function cstr(value,fn) {return bytes(new TextEncoder().encode(value+"\0"),fn);}
    function statusGuest(id,message) {
        if(core)cstr(message,p=>core._allinone_external_status(id,p));
        if(foreground===id){$("guestPrompt").textContent=message;say(message);}
    }
    function fit() {
        const r=stage.getBoundingClientRect(),scale=Math.min(r.width/w,r.height/h);
        screen.style.width=Math.floor(w*scale)+"px";screen.style.height=Math.floor(h*scale)+"px";
        fitGuest();
    }
    function fitGuest() {
        const engine=guests.get(foreground);
        if(!engine?.canvas)return;
        const r=screen.getBoundingClientRect(),s=stage.getBoundingClientRect();
        const gw=engine.width || engine.canvas.width || 640,gh=engine.height || engine.canvas.height || 480;
        const scale=Math.min(r.width/gw,r.height/gh);
        Object.assign(engine.canvas.style,{width:gw*scale+"px",height:gh*scale+"px",
            left:r.left-s.left+(r.width-gw*scale)/2+"px",top:r.top-s.top+(r.height-gh*scale)/2+"px"});
    }
    addEventListener("resize",fit);
    const watcher=new ResizeObserver(fit);watcher.observe(stage);
    fit();

    // Core-owned files are namespaced to this device; the independent preview
    // storage shim adds its own prefix when applicable.
    function base64(data) {
        let s="";
        for(let i=0;i<data.length;i+=8192)s+=String.fromCharCode(...data.subarray(i,i+8192));
        return btoa(s);
    }
    function restoreFiles() {
        for(let i=0;i<core._allinone_file_count();i++) {
            const path=str(core._allinone_file_path(i));
            try {
                const encoded=localStorage.getItem(Store+path);
                if(encoded!==null) {
                    const value=Uint8Array.from(atob(encoded),c=>c.charCodeAt(0));
                    cstr(path,p=>bytes(value,(d,n)=>core._allinone_file_write(p,d,n)));
                }
            }catch(_){say("Some local saves were unavailable.");}
            revisions.set(i,core._allinone_file_revision(i));
        }
    }
    function persistFiles() {
        for(let i=0;i<core._allinone_file_count();i++){
            const revision=core._allinone_file_revision(i);
            if(revisions.get(i)===revision)continue;
            revisions.set(i,revision);
            const path=str(core._allinone_file_path(i)),ptr=core._allinone_file_data(i),n=core._allinone_file_size(i);
            try {
                if(n)localStorage.setItem(Store+path,base64(core.HEAPU8.subarray(ptr,ptr+n)));
                else localStorage.removeItem(Store+path);
            }catch(_){say("Local storage full or blocked; current session is still available.");}
        }
    }
    function wakeAudio() {
        try {
            if(!ctx) {
                const Context=window.AudioContext||window.webkitAudioContext;
                if(!Context)return;
                ctx=new Context();
                const silence=new Int16Array(512);
                speaker=new PCMDirect(ctx,ctx.destination,()=>{
                    if(!core||!isBooted()||foreground)return silence;
                    const ptr=core._allinone_audio()>>>1;
                    return core.HEAP16.subarray(ptr,ptr+512);
                });
                speaker.prime();
            }
            if(ctx.state!=="running")void ctx.resume().catch(()=>{});
            const engine=guests.get(foreground);engine?.unlock?.();
            $("audio").setAttribute("aria-pressed","true");$("audio").textContent="Audio enabled";
        }catch(error){say("Audio unavailable: "+error.message);}
    }
    $("audio").onclick=wakeAudio;
    setInterval(()=>{if(speaker&&!document.hidden)try{speaker.pump();}catch(e){say("Audio: "+e.message);}},12);

    // Input stays on the virtual device. Transitions release every held input.
    function release() {
        const guest=guests.get(foreground);
        for(const code of held)guest?.key(code,false);
        held.clear();fingers.clear();deckReset();core?._allinone_cancel();
    }
    function home() {if(!isBooted())return;gameFiles.cancel();release();stopGuest();core._allinone_home();}
    function togglePulse() {if(!isBooted())return;gameFiles.cancel();release();stopGuest();core._allinone_pulse();}
    $("home").onclick=()=>{wakeAudio();home();};
    $("pulse").onclick=()=>{wakeAudio();togglePulse();};
    $("fullscreen").onclick=async()=>{
        if(currentDeck()){
            deckImmersive=!deckImmersive;deckPresentation();
            try{if(deckImmersive&&document.documentElement.requestFullscreen)await document.documentElement.requestFullscreen();
                else if(!deckImmersive&&document.fullscreenElement)await document.exitFullscreen();}catch(_){}
            return;
        }
        try {
            if(document.fullscreenElement)await document.exitFullscreen();
            else if(document.documentElement.requestFullscreen)await document.documentElement.requestFullscreen();
            else say("iPad: Share → Add to Home Screen for immersive fullscreen.");
        }catch(_){say("iPad: Share → Add to Home Screen for immersive fullscreen.");}
    };
    screen.addEventListener("contextmenu",e=>e.preventDefault());
    function point(e) {
        const r=screen.getBoundingClientRect();
        return [Math.max(0,Math.min(w-1,Math.floor((e.clientX-r.left)*w/r.width))),
            Math.max(0,Math.min(h-1,Math.floor((e.clientY-r.top)*h/r.height)))];
    }
    let nextFinger=2,pinch=null;
    function contacts(){return [...fingers.values()];}
    screen.addEventListener("pointerdown",e=>{
        if(!core||!isBooted())return;
        if(e.pointerType==="mouse"&&hellyard?.fights()){
            e.preventDefault();wakeAudio();screen.focus({preventScroll:true});hellyard.mouse(e);
            if(!document.pointerLockElement&&screen.requestPointerLock)try{Promise.resolve(screen.requestPointerLock()).catch(()=>{});}catch(_){}
            return;
        }
        if(e.button>0)return;
        e.preventDefault();wakeAudio();screen.focus({preventScroll:true});
        try{screen.setPointerCapture(e.pointerId);}catch(_){}
        const p=point(e),id=nextFinger++;
        fingers.set(e.pointerId,{id,p});
        core._allinone_keyboard(e.pointerType==="mouse"?1:0);
        if(active()==="RIZZISTA"&&contacts().length===2){
            const [a,b]=contacts();
            core._allinone_cancel();
            pinch={distance:Math.max(1,Math.hypot(a.p[0]-b.p[0],a.p[1]-b.p[1])),
                x:(a.p[0]+b.p[0])/2,y:(a.p[1]+b.p[1])/2};
        }else core._allinone_finger(id,...p,1);
    });
    screen.addEventListener("pointermove",e=>{
        if(e.pointerType==="mouse"&&hellyard?.mouse(e)&&!fingers.has(e.pointerId))return;
        const f=fingers.get(e.pointerId);if(!f||!core)return;
        f.p=point(e);
        if(pinch&&contacts().length===2){
            const [a,b]=contacts(),distance=Math.max(1,Math.hypot(a.p[0]-b.p[0],a.p[1]-b.p[1]));
            const x=(a.p[0]+b.p[0])/2,y=(a.p[1]+b.p[1])/2;
            core._allinone_koper_pinch(distance/pinch.distance,x,y);
            core._allinone_koper_pan(x-pinch.x,y-pinch.y);
            pinch={distance,x,y};
        }else if(!pinch)core._allinone_finger(f.id,...f.p,1);
    });
    for(const event of ["pointerup","pointercancel","lostpointercapture"])screen.addEventListener(event,e=>{
        if(e.pointerType==="mouse")hellyard?.mouse(e);
        const f=fingers.get(e.pointerId);if(!f||!core)return;
        fingers.delete(e.pointerId);
        if(!pinch)core._allinone_finger(f.id,...point(e),0);
        if(fingers.size===0)pinch=null;
        if(event==="pointerup")wakeAudio();
    });
    screen.addEventListener("wheel",e=>{
        if(hellyard?.mouse(e,Math.sign(e.deltaY))){e.preventDefault();return;}
        if(active()==="RIZZISTA"&&!pulse()){e.preventDefault();core._allinone_koper_pinch(e.deltaY<0?1.12:1/1.12,...point(e));}
    },{passive:false});
    const hid={ArrowRight:79,ArrowLeft:80,ArrowDown:81,ArrowUp:82,Space:44,Enter:40,Escape:41,KeyA:4,KeyD:7,
        KeyM:16,KeyP:19,KeyW:26,KeyZ:29,KeyS:22,KeyX:27,KeyC:6,KeyE:8,KeyF:9,KeyG:10,KeyQ:20,KeyR:21,
        Digit1:30,Digit2:31,Digit3:32,Digit4:33,ControlLeft:224,ControlRight:224,ShiftLeft:225,ShiftRight:229};
    const nav={ArrowLeft:8,ArrowRight:9,ArrowUp:10,ArrowDown:11,Enter:12,Space:12,PageDown:13,PageUp:14,Escape:15};
    const edit={Backspace:256,Enter:257,Escape:258,ArrowLeft:259,ArrowRight:260};
    function key(e,down) {
        if(!isBooted()||e.metaKey||e.altKey||(e.target instanceof HTMLInputElement||e.target instanceof HTMLSelectElement||e.target instanceof HTMLTextAreaElement||$("invite").contains(e.target)))return;
        // Guest SDL receives trusted keyboard events when active. Buttons
        // below use synthetic SDL events, not a second app launcher.
        if(e.code==="F1"||e.code==="Home"){e.preventDefault();e.stopImmediatePropagation();if(down)home();return;}
        if(e.code==="F10"){e.preventDefault();if(down)$("fullscreen").click();return;}
        if(e.code==="F2"){e.preventDefault();e.stopImmediatePropagation();if(down)togglePulse();return;}
        const guest=guests.get(foreground);
        if(guest?.canvas){
            if(!e.isTrusted)return; // translated SDL events must not recurse
            if(guest.acceptsKey(e.code)){
                e.preventDefault();e.stopImmediatePropagation();
                if(down)held.add(e.code);else held.delete(e.code);
                guest.key(e.code,down);
            }
            return;
        }
        if(guest){e.preventDefault();e.stopImmediatePropagation();guest.key(e.code,down);return;}
        if(active()==="HELLYARD"&&!pulse()&&hid[e.code]){
            e.preventDefault();e.stopImmediatePropagation();if(down)wakeAudio();
            if(!e.repeat)core._allinone_hid(hid[e.code],down);return;
        }
        if(e.ctrlKey)return;
        if(down)wakeAudio();
        if(core._allinone_editing()) {
            const code=edit[e.key]??(e.key.length===1?e.key.charCodeAt(0):0);
            if(code&&down){e.preventDefault();e.stopImmediatePropagation();core._allinone_key(code);}
            return;
        }
        if(active()==="YUANA"&&!pulse()&&hid[e.code]){
            e.preventDefault();e.stopImmediatePropagation();
            if(!e.repeat)core._allinone_hid(hid[e.code],down);return;
        }
        if(["CASIBARI","GRAVITOM"].includes(active())&&!pulse()) {
            const axes={ArrowLeft:1,ArrowRight:1,ArrowUp:1,ArrowDown:1,KeyA:1,KeyD:1,KeyW:1,KeyS:1};
            const grav=active()==="GRAVITOM";
            const force=["Minus","Equal","NumpadSubtract","NumpadAdd","KeyQ","KeyE","KeyI","KeyK"];
            if(axes[e.code]||(grav&&force.includes(e.code))){
                e.preventDefault();e.stopImmediatePropagation();
                if(down)held.add(e.code);else held.delete(e.code);
                const has=(...codes)=>Number(codes.some(c=>held.has(c)));
                core._allinone_axes(has("ArrowRight","KeyD")-has("ArrowLeft","KeyA"),
                    has("ArrowDown","KeyS")-has("ArrowUp","KeyW"),0,
                    grav?has("Equal","NumpadAdd","KeyE","KeyK")-has("Minus","NumpadSubtract","KeyQ","KeyI"):0);return;
            }
            if(down&&!e.repeat&&["Space","Enter",grav?"KeyT":"KeyE","KeyR"].includes(e.code)){
                e.preventDefault();e.stopImmediatePropagation();core._allinone_press(e.code==="KeyR"?2:e.code==="KeyE"||e.code==="KeyT"?1:0);return;
            }
        }
        if(nav[e.code]){e.preventDefault();e.stopImmediatePropagation();if(down&&!e.repeat)core._allinone_nav(nav[e.code]);}
    }
    addEventListener("keydown",e=>key(e,true),true);
    addEventListener("keyup",e=>key(e,false),true);
    addEventListener("blur",()=>{release();pauseActive();core?._allinone_hellyard_pause();});
    document.addEventListener("pointerlockchange",()=>{if(!document.pointerLockElement&&hellyard?.fights())core._allinone_hellyard_pause();});
    function edge(id,action,dir) {
        const el=$(id);let y=null;
        el.addEventListener("pointerdown",e=>{y=e.clientY;el.setPointerCapture(e.pointerId);});
        el.addEventListener("pointerup",e=>{if(y!==null&&(e.clientY-y)*dir>15)action();y=null;});
        el.addEventListener("pointercancel",()=>{y=null;});
    }
    edge("topEdge",togglePulse,1);edge("bottomEdge",home,-1);

    // All four heavyweight game modules are demand-loaded. The sole Core
    // descriptor is the lifecycle authority and receives their RGB565 pixels.
    function controls() { $("guestControls").hidden=true;deckPresentation(); }
    function pauseActive() {guests.get(foreground)?.pause();}
    function stopGuest() {
        if(!foreground)return;
        const e=guests.get(foreground);
        deckReset();deckShowMenu(false);
        e?.pause();
        if(e?.canvas){e.canvas.hidden=true;e.canvas.id="engine-"+foreground;}
        foreground=0;deckPresentation();
        $("guestPanel").hidden=true;$("guestControls").hidden=true;
        $("topEdge").hidden=$("bottomEdge").hidden=true;
        release();
    }
    function showFile(id,message) {
        gameFiles.request(id,message);
        if(foreground!==id||document.hidden)return;
        $("guestPanel").hidden=false;$("gamePicker").hidden=false;$("guestRetry").hidden=true;
        $("guestPrompt").textContent=message;
        gameFiles.open(id);
        // WADs often have an unknown MIME type in iPad Files. Validate
        // bytes in readDoom instead of disabling legitimate file choices.
        if(id===1)$("gameFile").removeAttribute("accept");
        else $("gameFile").accept=".zip,application/zip";
        $("gamePickerLabel").textContent=id===1?"Choose DOOM.WAD / DOOM1.WAD":"Choose 1wolf14.zip";
        statusGuest(id,message);
    }
    function showError(id,error) {
        if(id<=2){showFile(id,error.message||String(error));return;}
        if(foreground!==id)return;
        statusGuest(id,error.message||String(error));
        $("guestPanel").hidden=false;$("gamePicker").hidden=true;$("guestRetry").hidden=false;
    }
    function loadSelectedFile(id) {
        if(foreground!==id||document.hidden||lifetime.has(id)||!gameFiles.has(id))return false;
        const previous=guests.get(id);
        if(previous){previous.pause();guests.delete(id);}
        const file=gameFiles.take(id);
        void loadGuest(id,file);
        return true;
    }
    async function loadGuest(id,file=null) {
        if(lifetime.has(id))return lifetime.get(id);
        const task=(async()=>{
            let engine,canvas=null;
            try {
                $("guestPanel").hidden=foreground!==id;
                $("gamePicker").hidden=true;$("guestRetry").hidden=true;
                const onStatus=message=>statusGuest(id,message);
                if(id<=2)engine=await AllInOneClassic.create(names[id],file,{onStatus,audioContext:ctx});
                else {
                    canvas=document.createElement("canvas");
                    canvas.id="engine-"+id;canvas.width=640;canvas.height=480;canvas.hidden=true;canvas.tabIndex=0;
                    canvas.setAttribute("aria-label",titles[id]+" touch input");
                    canvas.addEventListener("contextmenu",e=>e.preventDefault());
                    $("guests").append(canvas);
                    engine=await AllInOneFenix.create(names[id],{canvas,base:siteBase,onStatus,onQuit:()=>home()});
                }
                guests.set(id,engine);
                if(foreground===id&&!document.hidden)resumeGuest(id);
                else engine.pause();
            }catch(error){
                canvas?.remove();
                if(id<=2&&!file){showFile(id,id===1?"Choose your authorized local DOOM IWAD.":"Choose your local 1wolf14.zip to start Wolfenstein.");}
                else showError(id,error);
            }finally{lifetime.delete(id);loadSelectedFile(id);}
        })();
        lifetime.set(id,task);
        return task;
    }
    function resumeGuest(id) {
        const e=guests.get(id);if(!e)return;
        try {
            if(e.failed?.())throw Error("Engine exited. Reload the page to restart this session.");
            e.resume();
            if(e.canvas){e.canvas.id="canvas";e.canvas.hidden=false;fitGuest();}
            $("guestPanel").hidden=true;
            statusGuest(id,titles[id]+" · session active");
            controls(id);
        }catch(error){showError(id,error);}
    }
    function enterGuest(id) {
        stopGuest();if(!id||document.hidden)return;
        foreground=id;
        $("topEdge").hidden=$("bottomEdge").hidden=false;
        if(lifetime.has(id)){$("guestPanel").hidden=false;return;}
        if(loadSelectedFile(id))return;
        if(guests.has(id)){resumeGuest(id);return;}
        const prompt=gameFiles.message(id);
        if(prompt){showFile(id,prompt);return;}
        $("guestPanel").hidden=false;$("gamePicker").hidden=true;
        void loadGuest(id);
    }
    $("gameFile").onchange=()=>{
        // The Core still owns DOOM while iPad Files temporarily hides Safari.
        // Capture first, even with no visible foreground, and start once active.
        const input=$("gameFile"),file=input.files[0];
        input.value=""; // also allow choosing the exact same file after an error
        const id=gameFiles.capture(file,core?core._allinone_external_id():0);
        if(id){wakeAudio();loadSelectedFile(id);}
    };
    $("guestRetry").onclick=()=>{if(foreground&&!guests.has(foreground))void loadGuest(foreground);};
    function pushFrame(id,engine) {
        const pixels=engine.pixels();
        if(!pixels||!engine.width||!engine.height||pixels.length!==engine.width*engine.height)return;
        const bytes=pixels.byteLength;
        if(bytes>1920*1080*2)return;
        if(guestCapacity<bytes){
            if(guestPointer)core._free(guestPointer);
            guestPointer=core._malloc(bytes);guestCapacity=guestPointer?bytes:0;
        }
        if(!guestPointer)throw Error("Guest framebuffer allocation failed");
        core.HEAPU16.set(pixels,guestPointer>>>1);
        if(core._allinone_external_frame(id,guestPointer,engine.width,engine.height))copied.set(id,(copied.get(id)||0)+1);
        if(engine.canvas)fitGuest();
    }
    document.addEventListener("visibilitychange",()=>{
        release();
        if(document.hidden){stopGuest();speaker?.close();stopMic();core?._allinone_hellyard_pause();}
        else if(ctx){speaker?.prime();wakeAudio();}
    });
    addEventListener("focus",()=>{if(foreground&&!document.hidden)resumeGuest(foreground);});

    function download(blob,name) {
        const url=URL.createObjectURL(blob),a=document.createElement("a");
        a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),2000);
    }
    function projectPath() {
        const slot=core._allinone_riddim_project_slot?.()||0;
        return slot?"apps/riddim-slot"+(slot+1)+".project":"apps/riddim-v2.project";
    }
    function findFile(path) {
        for(let i=0;i<core._allinone_file_count();i++)if(str(core._allinone_file_path(i))===path)return i;
        return -1;
    }
    function chooseFile() {
        const input=$("projectFile"),app=active();
        if(app==="RIZZISTA"&&core._allinone_koper_unsaved()){say("Save or undo changes first.");return;}
        input.value="";input.multiple=app==="RIZZISTA";
        input.accept=app==="HEKTA"?".hekta":app==="RIDDIM"?".project,.wav":".kicad_pcb,.kicad_sch,.kicad_pro,.zip";
        input.click();
    }
    $("openFile").onclick=chooseFile;
    $("projectFile").onchange=async()=>{
        const files=[...$("projectFile").files],app=active();
        if(!files.length)return;
        try{
            if(app==="HEKTA"){
                const file=files[0];if(file.size>262144)throw Error("Project too large");
                const ok=bytes(new Uint8Array(await file.arrayBuffer()),(p,n)=>core._allinone_hekta_import(p,n));
                if(!ok)throw Error("Invalid HEKTA project");
            }else if(app==="RIDDIM"){
                const file=files[0],sample=/\.wav$/i.test(file.name);
                if(file.size>(sample?66048:524288))throw Error("File too large");
                const data=new Uint8Array(await file.arrayBuffer());
                const ok=cstr(sample?"apps/riddim-sample.wav":projectPath(),p=>bytes(data,(d,n)=>core._allinone_file_write(p,d,n)));
                if(!ok)throw Error("File rejected");
                say("Imported to current slot. Use RIDDIM Load or Sample to open it.");return;
            }else if(app==="RIZZISTA"){
                const read=[],cad=AllInOneCadFiles;
                for(const file of files) {
                    if(/\.zip$/i.test(file.name)){
                        if(file.size>cad.MAX_ZIP)throw Error("ZIP too large");
                        read.push(...(await cad.unzip(file)).files);
                    }else if(cad.KICAD.test(file.name)){
                        if(file.size>cad.MAX_FILE)throw Error("Project file too large");
                        read.push([file.name,new Uint8Array(await file.arrayBuffer())]);
                    }
                }
                if(!read.length||new Set(read.map(x=>x[0])).size!==read.length)throw Error("No unique KiCad project files");
                if(read.length>256||read.reduce((s,x)=>s+x[1].length,0)>cad.MAX_ZIP)throw Error("Too many project files");
                core._allinone_koper_clear();
                for(const [name,data] of read){
                    if(!cstr(name,p=>bytes(data,(d,n)=>core._allinone_koper_add(p,d,n))))throw Error("File rejected: "+name);
                }
                core._allinone_koper_publish();
            }
            say("Project loaded.");
        }catch(error){say("Open failed: "+error.message);}
    };
    function saveProject() {
        try{
            const app=active();
            if(app==="HEKTA"){
                download(new Blob([str(core._allinone_hekta_export())],{type:"text/plain"}),"HEKTA-project.hekta");
                core._allinone_hekta_saved();say("HEKTA download requested.");
            }else if(app==="RIDDIM"){
                const index=findFile(projectPath());
                if(index<0||!core._allinone_file_size(index)){say("Save the song in RIDDIM's Project screen first.");return;}
                const p=core._allinone_file_data(index),n=core._allinone_file_size(index);
                download(new Blob([core.HEAPU8.slice(p,p+n)]),"RIDDIM.project");say("RIDDIM download requested.");
            }else if(app==="RIZZISTA")say("Use Save in RIZZISTA; the changed project files will download together.");
        }catch(error){say("Save failed: "+error.message);}
    }
    $("saveFile").onclick=saveProject;
    function nativeFiles() {
        persistFiles();
        if(active()==="HEKTA"){
            if(core._allinone_hekta_take_open?.())say("Tap Open file to select a HEKTA project.");
            if(core._allinone_hekta_take_save?.())say("Tap Save file to download the HEKTA project.");
        }
        if(core._allinone_koper_request())say("Tap Open file to select your KiCad project.");
        const count=core._allinone_koper_take_save();
        if(count>0)try{
            const files=[];
            for(let i=0;i<count;i++){
                const ptr=core._allinone_koper_save_data(i),n=core._allinone_koper_save_size(i);
                files.push({name:str(core._allinone_koper_save_name(i)),bytes:core.HEAPU8.slice(ptr,ptr+n)});
            }
            if(files.length===1)download(new Blob([files[0].bytes]),files[0].name);
            else download(AllInOneCadFiles.zip(files),"RIZZISTA.zip");
            cstr("Download requested",p=>core._allinone_koper_finish_save(1,p));
        }catch(error){cstr(error.message,p=>core._allinone_koper_finish_save(0,p));}
    }

    const micButton=document.createElement("button");
    micButton.textContent="Enable microphone";micButton.hidden=true;
    $("fileControls").append(micButton);
    function stopMic(){
        if(micNode){micNode.disconnect();micNode.onaudioprocess=null;}
        micSource?.disconnect();micSink?.disconnect();mic?.getTracks().forEach(t=>t.stop());
        mic=micNode=micSource=micSink=null;
        core?._allinone_capture_enable(0);micButton.textContent="Enable microphone";
    }
    micButton.onclick=async()=>{
        if(mic){stopMic();return;}
        if(!core||active()!=="RIDDIM")return;
        wakeAudio();
        try{
            const stream=await navigator.mediaDevices.getUserMedia({audio:true});
            if(active()!=="RIDDIM"||document.hidden){stream.getTracks().forEach(t=>t.stop());return;}
            mic=stream;micSource=ctx.createMediaStreamSource(stream);micNode=ctx.createScriptProcessor(2048,1,1);
            micSink=ctx.createGain();micSink.gain.value=0;
            core._allinone_capture_enable(1);
            micNode.onaudioprocess=e=>{
                if(!core._allinone_capture_active())return;
                const input=e.inputBuffer.getChannelData(0),pcm=new Int16Array(input.length);
                for(let i=0;i<pcm.length;i++)pcm[i]=Math.max(-32768,Math.min(32767,Math.round(input[i]*32767)));
                bytes(new Uint8Array(pcm.buffer),(ptr)=>core._allinone_capture_feed(ptr,pcm.length,ctx.sampleRate));
            };
            micSource.connect(micNode);micNode.connect(micSink);micSink.connect(ctx.destination);
            micButton.textContent="Disable microphone";say("Microphone enabled for RIDDIM. Recording begins only in its sampler.");
        }catch(error){stopMic();say("Microphone unavailable: "+error.message);}
    };
    let lastFiles=0;
    function draw(now) {
        if(!core)return;
        try {
            const wanted=document.hidden?0:core._allinone_external_id();
            if(wanted!==foreground)enterGuest(wanted);
            if(currentDeck()!==deckProfile||$("touchDeck").dataset.theme!==(core._allinone_theme_dark()?"dark":"light"))deckPresentation();
            deckUpdate(now);
            if(active()==="HELLYARD"&&!pulse()&&core._allinone_game_ready())hellyard?.pad();
            const e=guests.get(foreground);
            if(e&&!document.hidden){
                e.volume?.(core._allinone_volume());
                void e.step(now-epoch);
                pushFrame(foreground,e);
            }
            core._allinone_step(Math.floor(now-epoch));
            const after=document.hidden?0:core._allinone_external_id();
            if(after!==foreground)enterGuest(after);
            const app=active();
            hellyard?.step(app==="HELLYARD"&&!pulse()&&!!core._allinone_game_ready());
            if(!hellyard?.fights()&&document.pointerLockElement===screen)document.exitPointerLock();
            if(app!==selectedActive){
                if(mic&&app!=="RIDDIM")stopMic();
                selectedActive=app;
                $("fileControls").hidden=!["RIZZISTA","HEKTA","RIDDIM"].includes(app);
                micButton.hidden=app!=="RIDDIM";
                if(!foreground&&isBooted())say("PocketOS · "+app);
            }
            if(now-lastFiles>250){nativeFiles();lastFiles=now;}
            const count=core._allinone_frames();
            if(count!==last) {
                last=count;
                const start=core._allinone_pixels()>>>1,src=core.HEAPU16.subarray(start,start+w*h);
                for(let i=0;i<rgba.length;i++)rgba[i]=palette[src[i]];
                graphics.putImageData(image,0,0);
                nativeFrames++;
                screen.style.filter="brightness("+core._allinone_brightness()/100+")";
            }
            $("home").disabled=$("pulse").disabled=!isBooted();
        }catch(error){say("Device error: "+error.message);console.error(error);stopGuest();}
        requestAnimationFrame(draw);
    }
    // Read-only evidence. No alternate launcher, hidden second boot, or app mocks.
    window.allInOne=Object.freeze({
        get active(){return active();},get booted(){return isBooted();},
        get bootCount(){return core?core._allinone_boot_count():0;},
        get euid(){return core?str(core._allinone_euid()):"";},
        get frames(){return nativeFrames;},get externalId(){return foreground;},
        get engineCount(){return guests.size;},get guestState(){
            return !foreground?"inactive":guests.get(foreground)?.failed?.()?"failed":guests.has(foreground)?"active":lifetime.has(foreground)?"loading":"needs-file-or-retry";
        },
        get guestFrames(){return guests.get(foreground)?.frames||0;},
        get gamepad(){return {...deckState};},get doomInputMask(){return guests.get(1)?.inputMask||0;},get guestInputMask(){return guests.get(foreground)?.inputMask||0;},
        get guestCopiedFrameCounts(){return Object.fromEntries([...copied]);},
        get guestFrameCounts(){return Object.fromEntries([...guests].flatMap(([id,e])=>[[id,e.frames||0],[names[id],e.frames||0]]));},
        get width(){return w;},get height(){return h;},get pulse(){return pulse();},
        get hellyardScreen(){return core?core._allinone_hellyard_screen():-1;},
        get hellyardSteps(){return core?core._allinone_hellyard_steps():0;},
        get appCount(){return core?core._allinone_app_count():0;},
        get appIds(){return core?Array.from({length:core._allinone_app_count()},(_,i)=>str(core._allinone_app_id(i))):[];},
        get theme(){return core?core._allinone_theme_dark():0;},
        pageSelector(index){return core?{x:core._allinone_tile_page_x(index),y:core._allinone_tile_page_y()}:null;},
        tile(index){return core?{x:core._allinone_tile_x(index),y:core._allinone_tile_y(index),page:core._allinone_tile_page(index)}:null;}
    });
    $("start").onclick=async()=>{
        if(booting||core)return;
        booting=true;$("start").disabled=true;
        wakeAudio();say("Loading the pinned PocketOS Core…");
        try{
            const module=await createAllInOne();
            core=module;
            hellyard=AllInOneHellyard(core,screen);
            await hellyard.prepare();
            restoreFiles();
            const seed=crypto.getRandomValues(new Uint32Array(2));
            if(!seed[0]&&!seed[1])seed[0]=1;
            if(!core._allinone_start(seed[0],seed[1]))throw Error("Core boot failed");
            w=core._allinone_width();h=core._allinone_height();
            screen.width=w;screen.height=h;image=graphics.createImageData(w,h);rgba=new Uint32Array(image.data.buffer);
            $("setup").hidden=true;fit();epoch=performance.now();
            say("Booting PocketOS…");requestAnimationFrame(draw);
        }catch(error){say("Boot failed: "+error.message);console.error(error);core=null;$("start").disabled=false;}
        finally{booting=false;}
    };
})();

