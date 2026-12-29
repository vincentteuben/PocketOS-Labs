// The browser is the virtual display, touch, keyboard and file picker.
// HEKTA, the model, SVG rasterization, PocketGUI and FENIX run in the WASM Core.
"use strict";
(async () => {
    const $ = id => document.getElementById(id);
    const canvas = $("screen"), context = canvas.getContext("2d", {alpha:false});
    const W = canvas.width, H = canvas.height;
    const frame = context.createImageData(W,H);
    let engine, lastFrame = -1, pointer = null, start = performance.now();

    const say = words => { $("status").textContent = words; };
    function fit() {
        const rect = document.querySelector("main").getBoundingClientRect();
        const scale = Math.min(rect.width/W, rect.height/H);
        canvas.style.width = Math.floor(W*scale)+"px";
        canvas.style.height = Math.floor(H*scale)+"px";
    }
    fit();
    addEventListener("resize",fit);
    try {
        engine = await createHekta();
        if (!engine._hekta_start()) throw Error("PocketOS did not start");
        start = performance.now();
    } catch (error) {
        say("Boot failed: "+error.message);
        return;
    }
    // Read-only acceptance probes also useful for remote diagnostics.
    window.hekta = Object.freeze({
        get studio(){return engine._hekta_studio();},
        get sketches(){return engine._hekta_sketches();},
        get bodies(){return engine._hekta_bodies();},
        get studioMode(){return engine._hekta_studio_mode();},
        get studioSelected(){return engine._hekta_studio_selected();},
        get studioTriangles(){return engine._hekta_studio_triangles();},
        get studioFinish(){return engine._hekta_studio_finish();},
        get studioMaterial(){return engine._hekta_studio_material();},
        get stage(){return engine._hekta_stage();},
        get side(){return engine._hekta_side();},
        get depth(){return engine._hekta_depth();},
        get selected(){return engine._hekta_selection();},
        get pitch(){return engine._hekta_orbit_pitch();},
        get yaw(){return engine._hekta_orbit_yaw();},
        get material(){return engine._hekta_material();},
        get texture(){return engine._hekta_texture_resolution();},
        get frames(){return engine._hekta_frames();}
    });
    function point(e) {
        const r = canvas.getBoundingClientRect();
        return [Math.round((e.clientX-r.left)*W/r.width),Math.round((e.clientY-r.top)*H/r.height)];
    }
    const contacts=new Map();
    let pinching=false;
    function distance(){
        const [a,b]=contacts.values();
        return Math.max(1,Math.hypot(a[0]-b[0],a[1]-b[1]));
    }
    canvas.addEventListener("pointerdown",e=>{
        if(e.button===0 && engine._hekta_falcon() && point(e)[1]>=62 && contacts.size<2){
            contacts.set(e.pointerId,point(e));
            if(contacts.size===2 || pinching){
                e.preventDefault();
                canvas.setPointerCapture(e.pointerId);
                if(pointer!==null){
                    engine._hekta_touch(...contacts.get(pointer),0);
                    pointer=null;
                }
                pinching=true;
                return;
            }
        }
        if(pointer!==null || e.button!==0) return;
        e.preventDefault();
        pointer=e.pointerId;
        canvas.setPointerCapture(pointer);
        canvas.focus({preventScroll:true});
        if(!engine._hekta_editing()) engine._hekta_keyboard(e.pointerType==="mouse"?1:0);
        engine._hekta_touch(...point(e),1);
    });
    canvas.addEventListener("pointermove",e=>{
        if(contacts.has(e.pointerId)){
            const before=contacts.size===2?distance():0;
            contacts.set(e.pointerId,point(e));
            if(before)engine._hekta_zoom(distance()/before);
            if(pinching)return;
        }
        if(pointer===e.pointerId) engine._hekta_touch(...point(e),1);
    });
    function release(e) {
        contacts.delete(e.pointerId);
        if(!contacts.size)pinching=false;
        if(pointer!==e.pointerId) return;
        engine._hekta_touch(...point(e),0);
        pointer=null;
    }
    canvas.addEventListener("pointerup",release);
    canvas.addEventListener("pointercancel",release);
    canvas.addEventListener("lostpointercapture",release);
    canvas.addEventListener("wheel",e=>{
        if(engine._hekta_falcon()){
            e.preventDefault();
            engine._hekta_zoom(Math.exp(-e.deltaY*.0015));
        }
    },{passive:false});
    canvas.addEventListener("keydown",e=>{
        if(!engine._hekta_editing()) return;
        const codes={Backspace:256,Enter:257,Escape:258,ArrowLeft:259,ArrowRight:260};
        const code=codes[e.key]??(e.key.length===1?e.key.charCodeAt(0):0);
        if(code){e.preventDefault();engine._hekta_key(code);}
    });

    $("open").disabled=false;
    $("save").disabled=false;
    $("open").onclick=()=>{$("file").value="";$("file").click();};
    $("file").onchange=async()=>{
        const file=$("file").files[0];
        if(!file) return;
        if(file.size>262144){say("Project rejected: file is too large.");return;}
        const bytes=new Uint8Array(await file.arrayBuffer());
        const ptr=engine._malloc(bytes.length+1);
        if(!ptr){say("Project could not be loaded.");return;}
        engine.HEAPU8.set(bytes,ptr);
        engine.HEAPU8[ptr+bytes.length]=0;
        const ok=engine._hekta_import(ptr,bytes.length);
        engine._free(ptr);
        say(ok?"Project loaded. Open HEKTA in Silk if needed.":"Invalid HEKTA project. Your drawing is unchanged.");
    };
    $("save").onclick=()=>{
        const data=engine.UTF8ToString(engine._hekta_export());
        const url=URL.createObjectURL(new Blob([data],{type:"text/plain"}));
        const a=document.createElement("a");
        a.href=url;
        a.download=engine._hekta_studio()?"HEKTA-project.hekta":"Crown-cube.hekta";
        a.click();
        setTimeout(()=>URL.revokeObjectURL(url),2000);
        engine._hekta_saved();
        say("Project download requested.");
    };
    $("fullscreen").onclick=async()=>{
        try {
            if(document.fullscreenElement) await document.exitFullscreen();
            else if(document.documentElement.requestFullscreen) await document.documentElement.requestFullscreen();
            else say("On iPad: Share → Add to Home Screen for fullscreen.");
        }catch{say("On iPad: Share → Add to Home Screen for fullscreen.");}
    };
    function draw(now) {
        engine._hekta_step(Math.floor(now-start));
        if(engine._hekta_take_open()) say("Tap Open file above to choose a local .hekta project.");
        if(engine._hekta_take_save()) say("Tap Save file above to download your .hekta project.");
        const counter=engine._hekta_frames();
        if(counter!==lastFrame){
            $("save").disabled=$("open").disabled=!!engine._hekta_falcon();
            const data=engine.HEAPU16.subarray(engine._hekta_pixels()>>>1,(engine._hekta_pixels()>>>1)+W*H);
            for(let i=0,j=0;i<data.length;i++,j+=4){
                const p=data[i],r=p>>>11,g=(p>>>5)&63,b=p&31;
                frame.data[j]=(r<<3)|(r>>2);
                frame.data[j+1]=(g<<2)|(g>>4);
                frame.data[j+2]=(b<<3)|(b>>2);
                frame.data[j+3]=255;
            }
            context.putImageData(frame,0,0);
            lastFrame=counter;
        }
        requestAnimationFrame(draw);
    }
    say("Tap HEKTA in the Silk launcher. Landscape recommended.");
    requestAnimationFrame(draw);
})();
