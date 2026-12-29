// HELLYARD runs in the shared Core. This host only decodes the original
// pictures, forwards its own relative mouse input and transports opaque peer packets.
"use strict";
window.AllInOneHellyard = function(engine, canvas) {
    const FIGHT=3, PAINTS=64;
    let active=false, link=null, answered=-1;
    const tapKey=code=>{engine._allinone_hid(code,1);engine._allinone_hid(code,0);};
    const image=async name=>{
        const picture=new Image();
        picture.src=new URL("hellyard-assets/"+name,document.baseURI).href;
        await picture.decode();
        return picture;
    };
    const layoutOf=picture=>{
        const small=document.createElement("canvas");
        small.width=32;small.height=1;
        const brush=small.getContext("2d",{alpha:false});
        for(let i=0;i<32;i++)brush.drawImage(picture,i*PAINTS+24,24,16,16,i,0,1,1);
        const colours=brush.getImageData(0,0,32,1).data;
        let number=0;
        for(let i=0;i<32;i++)if(colours[i*4]>127)number+=2**i;
        return number;
    };
    const copy=async(picture,room,top,wanted)=>{
        const w=picture.naturalWidth,h=picture.naturalHeight,sheet=document.createElement("canvas"),rows=256;
        sheet.width=w;sheet.height=rows;
        const brush=sheet.getContext("2d",{alpha:false,willReadFrequently:true});
        for(let to=room>>1;top<h;top+=rows){
            if(wanted)await new Promise(next=>setTimeout(next,0));
            if(wanted&&!wanted())return false;
            const high=Math.min(rows,h-top);
            brush.drawImage(picture,0,top,w,high,0,0,w,high);
            const from=new Uint32Array(brush.getImageData(0,0,w,high).data.buffer),out=engine.HEAPU16;
            for(let i=0;i<from.length;i++)out[to++]=from[i]<<8&0xf800|from[i]>>5&0x7e0|from[i]>>19&31;
        }
        return true;
    };
    const prepare=async()=>{
        engine._allinone_hellyard_link_capable(HellyardLink.possible()?1:0);
        engine._allinone_hellyard_expect_fields(1);
        try{
            const yard=await image("yard.webp");
            const room=engine._allinone_hellyard_take_yard(yard.naturalHeight,layoutOf(yard));
            if(room)await copy(yard,room,PAINTS);
        }catch(error){console.warn("HELLYARD: procedural refinery fallback",error);}
    };
    const readField=async()=>{
        const question=engine._allinone_hellyard_wanted_field(),wanted=()=>engine._allinone_hellyard_wanted_field()===question;
        if(question<0||question===answered)return;
        answered=question;
        try{
            const n=question&15;
            const [yard,sky]=await Promise.all(n?[image("yard"+n+".webp"),image("sky"+n+".webp")]:[image("yard.webp")]);
            if(!wanted())return;
            const room=engine._allinone_hellyard_take_yard(yard.naturalHeight,layoutOf(yard)),above=room&&sky&&engine._allinone_hellyard_take_sky(sky.naturalWidth,sky.naturalHeight);
            if(!room||(sky&&!above))throw Error("field layout mismatch");
            if(await copy(yard,room,PAINTS,wanted)&&(!sky||await copy(sky,above,0,wanted))&&wanted())engine._allinone_hellyard_gives_field(1);
        }catch(error){console.warn("HELLYARD: procedural field fallback",error);if(wanted())engine._allinone_hellyard_gives_field(0);}
    };
    const at = id => document.getElementById(id), panel = at("invite");
    const WHY = { code: "This code is not complete. Copy all of it, from HY1 to END.", other: "That is your own kind of code. You need the one that your friend sends.",
        version: "Your friend has another version of the game." };
    const tell = text => { at("link-note").textContent = text; };
    const show = step => { for (const one of ["step-start", "step-id", "step-codes", "step-send", "step-paste"]) at(one).hidden = one !== step; tell(""); };
    let meeting = null;
    const drop = () => { const old = link; link = null; if (old) old.close(); };
    const unlink = () => { if (meeting) meeting.stop(), meeting = null; drop(); };
    const make = (number, far = document.querySelector("input[name=where]:checked").value === "far") => {
        drop();
        const mine = new HellyardLink(far, {
            open: () => {
                if (link !== mine) return;
                if (meeting) meeting.stop(), meeting = null; // An ID works once.
                engine._allinone_hellyard_linked(number);
            },
            close: () => { if (link === mine) link = null, engine._allinone_hellyard_linked(-1); },
            packet: bytes => {
                if (link !== mine) return;
                engine.HEAPU8.set(bytes, engine._allinone_hellyard_packet_buffer());
                engine._allinone_hellyard_packet(bytes.length);
            }
        });
        return link = mine;
    };
    const attempt = async (button, work) => {
        at(button).disabled = true;
        try { await work(); }
        catch (error) {
            console.warn("No link:", error.message);
            tell(WHY[error.message] || "That did not work. Go back and try again.");
        }
        at(button).disabled = false;
    };
    const sendCode = (code, title, text, reply) => {
        show("step-send");
        at("send-title").textContent = title, at("send-text").textContent = text;
        at("mine").value = code, at("theirs").value = "";
        at("reply").hidden = !reply, at("share").hidden = !navigator.share;
    };
    // With a short ID. The one who has it is number 0.
    const OVER = { service: "PeerJS can not be reached now. Use the long codes, or try again.", nobody: "Nobody answers with that ID. Check it, or ask for a new one.", late: "This ID is over. Ask for a new one." };
    const slowly = mine => setTimeout(() => {
        if (link === mine && !panel.hidden) tell("Still no connection. Some networks do not allow a direct one. Try wifi on both sides.");
    }, 20000);
    const meet = () => {
        unlink();
        const mine = new HellyardMeeting({
            id: text => { if (meeting === mine) at("id-mine").textContent = text, tell("Waiting for your friend..."); },
            offer: async () => { const one = make(1, true); await one.invite(); return one.description(); },
            answer: async sdp => {
                const one = make(0, true);
                await one.accept(HellyardLink.code("o", sdp));
                tell("Your friend is here. Connecting...");
                slowly(one);
                return one.description();
            },
            finish: async sdp => { tell("Connecting..."); slowly(link); await link.finish(HellyardLink.code("a", sdp)); },
            waiting: () => tell("Nobody with that ID yet. Still trying..."),
            over: why => { if (meeting !== mine) return; meeting = null, drop(), show("step-start"), at("id-join").disabled = false, tell(OVER[why]); }
        });
        return meeting = mine;
    };
    at("id-make").onclick = () => { show("step-id"); at("id-mine").textContent = ""; tell("Getting an ID..."); meet().host(); };
    at("id-form").onsubmit = event => {
        event.preventDefault();
        const id = HellyardMeeting.clean(at("id-given").value);
        if (!HellyardMeeting.good(id)) return tell("An ID has four letters and numbers, like K7PX.");
        at("id-given").value = id;
        at("id-given").blur();
        tell("Looking for your friend...");
        meet().join(id);
    };
    at("codes").onclick = () => show("step-codes");
    at("make").onclick = () => attempt("make", async () => {
        tell("Making a code...");
        sendCode(await make(0).invite(), "Send this code", "Send it to your friend, with WhatsApp or mail. Keep this page open.", true);
    });
    at("have").onclick = () => { show("step-paste"); at("given").value = ""; at("given").focus(); };
    at("accept").onclick = () => attempt("accept", async () => {
        sendCode(await make(1).accept(at("given").value), "Send this code back", "Send it back to your friend and keep this page open. The fight begins when your friend has pasted it.", false);
        tell("Waiting for your friend...");
    });
    at("connect").onclick = () => attempt("connect", async () => {
        await link.finish(at("theirs").value);
        tell("Connecting...");
        const tried = link;
        setTimeout(() => {
            if (link === tried && !panel.hidden) tell("Still no connection. Some networks do not allow a direct one, often mobile internet. Try wifi on both sides.");
        }, 20000);
    });
    at("copy").onclick = async () => {
        try { await navigator.clipboard.writeText(at("mine").value); }
        catch (_) { at("mine").select(); document.execCommand("copy"); }
        tell("Copied.");
    };
    at("share").onclick = () => navigator.share({ text: at("mine").value }).catch(() => {});
    at("link-back").onclick = () => {
        if (at("step-start").hidden) unlink(), show("step-start");
        else unlink(), tapKey(41);
    };
    // The tap that opened this page over the game may not press what lies under it.
    let opened = 0;
    panel.addEventListener("click", event => {
        if (performance.now() - opened > 500) return;
        event.preventDefault();
        event.stopPropagation();
    }, true);
    panel.addEventListener("keydown", event => {
        if (event.key === "Enter" && event.repeat) event.preventDefault();
        if (event.key !== "Escape") return;
        event.preventDefault();
        at("link-back").click();
    });
    if (!HellyardLink.possible()) for (const one of ["id-make", "id-join", "make", "have"]) at(one).disabled = true;
    const invitation = () => {
        const wanted = !!engine._allinone_hellyard_wants_link();
        if (!wanted && (link || meeting)) unlink();
        const open = active && wanted && !engine._allinone_hellyard_together();
        if (open === !panel.hidden) return;
        panel.hidden = !open;
        if (open) opened = performance.now(), show("step-start"), at("id-make").focus();
        else canvas.focus({ preventScroll: true });
        if (open && !HellyardLink.possible()) tell("This browser can not make a direct connection.");
    };


    function step(isActive) {
        active=isActive;
        if(active)void readField();
        invitation();
        for(let i=0;i<256;i++){
            const size=engine._allinone_hellyard_outgoing();
            if(!size)break;
            if(link)link.send(engine.HEAPU8.slice(engine._allinone_hellyard_packet_buffer(),engine._allinone_hellyard_packet_buffer()+size));
        }
    }
    function fights(){return active&&engine._allinone_hellyard_screen()===FIGHT;}
    function mouse(event,wheel=0){
        if(!fights())return false;
        engine._allinone_hellyard_mouse(event.movementX||0,event.movementY||0,wheel,event.buttons&1,event.buttons>>1&1);
        return true;
    }
    function pad(){
        let physical=null;
        if(document.hasFocus())try{physical=Array.from(navigator.getGamepads?.()||[]).find(p=>p?.connected&&p.mapping==="standard");}catch(_){}
        const p=PocketOSTouchDeck.physical(physical);
        engine._allinone_gamepad(physical?1:0,p.buttons,p.left_x,p.left_y,p.right_x,p.right_y,p.left_trigger,p.right_trigger);
    }
    return {prepare,step,fights,mouse,pad};
};
