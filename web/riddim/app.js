"use strict";
(() => {
    const D=globalThis.RiddimDSP, $=id=>document.getElementById(id);
    const gmNames=[
        "Acoustic Grand","Bright Piano","Electric Grand","Honky-tonk","Electric Piano 1","Electric Piano 2","Harpsichord","Clavinet",
        "Celesta","Glockenspiel","Music Box","Vibraphone","Marimba","Xylophone","Tubular Bells","Dulcimer",
        "Drawbar Organ","Percussive Organ","Rock Organ","Church Organ","Reed Organ","Accordion","Harmonica","Tango Accordion",
        "Nylon Guitar","Steel Guitar","Jazz Guitar","Clean Guitar","Muted Guitar","Overdriven Guitar","Distortion Guitar","Guitar Harmonics",
        "Acoustic Bass","Finger Bass","Pick Bass","Fretless Bass","Slap Bass 1","Slap Bass 2","Synth Bass 1","Synth Bass 2",
        "Violin","Viola","Cello","Contrabass","Tremolo Strings","Pizzicato Strings","Harp","Timpani",
        "Strings 1","Strings 2","Synth Strings 1","Synth Strings 2","Choir Aahs","Voice Oohs","Synth Voice","Orchestra Hit",
        "Trumpet","Trombone","Tuba","Muted Trumpet","French Horn","Brass Section","Synth Brass 1","Synth Brass 2",
        "Soprano Sax","Alto Sax","Tenor Sax","Baritone Sax","Oboe","English Horn","Bassoon","Clarinet",
        "Piccolo","Flute","Recorder","Pan Flute","Blown Bottle","Shakuhachi","Whistle","Ocarina",
        "Square Lead","Saw Lead","Calliope","Chiff Lead","Charang","Voice Lead","Fifths Lead","Bass + Lead",
        "New Age Pad","Warm Pad","Polysynth","Choir Pad","Bowed Pad","Metallic Pad","Halo Pad","Sweep Pad",
        "Rain","Soundtrack","Crystal","Atmosphere","Brightness","Goblins","Echoes","Sci-Fi",
        "Sitar","Banjo","Shamisen","Koto","Kalimba","Bagpipe","Fiddle","Shanai",
        "Tinkle Bell","Agogo","Steel Drums","Woodblock","Taiko","Melodic Tom","Synth Drum","Reverse Cymbal",
        "Fret Noise","Breath Noise","Seashore","Bird Tweet","Telephone","Helicopter","Applause","Gunshot"
    ];
    let tracks=D.initial(), selected=0, ctx, node, playing=false, busy=false, head=-1;
    const groups=[
        ["OSCILLATORS",["waveA","waveB","frequency","mix","ratio","detune","fm","fmColor","noise"]],
        ["ENVELOPES",["attack","decay","sustain","release","pitch","pitchDecay"]],
        ["FILTER / MOVEMENT",["cutoff","resonance","highpass","lfoRate","lfoDepth","bursts","burstRate"]],
        ["OUTPUT",["drive","level","pan"]]
    ];
    const labels={waveA:"Wave A",waveB:"Wave B",frequency:"Base frequency",mix:"Osc B mix",ratio:"Osc B ratio",detune:"Detune",fm:"FM index",fmColor:"FM sustain",noise:"Noise mix",attack:"Attack",decay:"Decay",sustain:"Sustain",release:"Release",pitch:"Pitch drop",pitchDecay:"Pitch decay",cutoff:"Cutoff",resonance:"Resonance",highpass:"LP → HP",lfoRate:"LFO rate",lfoDepth:"LFO pitch",bursts:"Clap bursts",burstRate:"Burst rate",drive:"Drive",level:"Level",pan:"Pan"};
    const stepFor=k=>["waveA","waveB","bursts","frequency","cutoff","attack","decay","release","pitchDecay","detune"].includes(k)?1:.01;
    const display=(k,v)=>{
        if(["waveA","waveB"].includes(k)) return D.waves[v];
        if(["frequency","cutoff","lfoRate","burstRate"].includes(k)) return Math.round(v*10)/10+" Hz";
        if(["attack","decay","release","pitchDecay"].includes(k)) return Math.round(v)+" ms";
        if(["mix","noise","resonance","sustain","highpass","level","fmColor"].includes(k)) return Math.round(v*100)+"%";
        return Math.round(v*100)/100;
    };
    const send=m=>node?.port.postMessage(m);
    const status=s=>$("status").textContent=s;
    function select(i) { selected=i; renderGrid(); syncEditor(); }
    function renderGrid() {
        const grid=$("grid"); grid.replaceChildren();
        const label=document.createElement("span"); label.className="step-label"; label.textContent="Instrument";grid.append(label);
        const mute=document.createElement("span"); mute.className="step-label"; mute.textContent="Mute";grid.append(mute);
        for(let i=0;i<16;i++){const e=document.createElement("span");e.className="step-label";e.textContent=i+1;grid.append(e);}
        tracks.forEach((t,i)=>{
            const title=document.createElement("button");title.className="track"+(i===selected?" chosen":"");title.textContent=t.name;title.onclick=()=>select(i);title.setAttribute("aria-pressed",i===selected);grid.append(title);
            const m=document.createElement("button");m.className="mute"+(t.mute?" on":"");m.textContent="M";m.setAttribute("aria-label","Mute "+t.name);m.setAttribute("aria-pressed",t.mute);
            m.onclick=()=>{t.mute=!t.mute;send({type:"mute",i,mute:t.mute});m.classList.toggle("on",t.mute);m.setAttribute("aria-pressed",t.mute);};grid.append(m);
            t.steps.forEach((on,step)=>{
                const b=document.createElement("button"); b.className="pad"+(step%4===0?" beat":"")+(on?" on":"")+(head===step?" playhead":"");b.dataset.step=step;
                b.setAttribute("aria-label",t.name+" step "+(step+1));b.setAttribute("aria-pressed",on);
                b.onclick=()=>{t.steps[step]=!t.steps[step];b.classList.toggle("on",t.steps[step]);b.setAttribute("aria-pressed",t.steps[step]);send({type:"step",i,step,on:t.steps[step]});};grid.append(b);
            });
        });
        $("add").disabled=tracks.length>=12;
    }
    function setHead(step) {
        head=step;
        document.querySelectorAll(".pad.playhead").forEach(e=>e.classList.remove("playhead"));
        if(step>=0) document.querySelectorAll('.pad[data-step="'+step+'"]').forEach(e=>e.classList.add("playhead"));
    }
    function update(k,value) {
        const t=tracks[selected];t.patch=D.patch({...t.patch,[k]:Number(value)});
        send({type:"patch",i:selected,patch:{[k]:t.patch[k]}});
        const out=$("out-"+k); if(out)out.value=display(k,t.patch[k]);
        draw();
    }
    function controls(){
        for(const [name,keys] of groups){
            const box=document.createElement("section");box.className="control-group";
            const h=document.createElement("h2");h.textContent=name;box.append(h);
            for(const k of keys){
                const row=document.createElement("div");row.className="control";
                const label=document.createElement("label");label.htmlFor="param-"+k;label.textContent=labels[k];row.append(label);
                const o=document.createElement("output");o.id="out-"+k;row.append(o);
                const e=document.createElement(k==="waveA"||k==="waveB"?"select":"input");e.id="param-"+k;
                if(e.tagName==="SELECT") D.waves.forEach((w,i)=>{const option=new Option(w,i);e.add(option);});
                else {e.type="range";e.min=D.spec[k][0];e.max=D.spec[k][1];e.step=stepFor(k);}
                e.oninput=()=>update(k,e.value);row.append(e);box.append(row);
            }
            $("controls").append(box);
        }
    }
    function syncEditor() {
        const t=tracks[selected]; $("selected").textContent=t.name;
        $("preset").value="";$("note").value=t.patch.note;$("gate").value=t.patch.gate;$("pitched").checked=!!t.patch.pitched;
        for(const [,keys] of groups) for(const k of keys){$("param-"+k).value=t.patch[k];$("out-"+k).value=display(k,t.patch[k]);}
        draw();
    }
    function plot(canvas,fn) {
        const g=canvas.getContext("2d"),w=canvas.width,h=canvas.height;
        g.clearRect(0,0,w,h);g.strokeStyle="#32434d";g.lineWidth=1;
        for(let x=0;x<w;x+=w/8){g.beginPath();g.moveTo(x,0);g.lineTo(x,h);g.stroke();}
        g.beginPath();g.moveTo(0,h/2);g.lineTo(w,h/2);g.stroke();
        g.strokeStyle="#78e1be";g.lineWidth=2;g.beginPath();
        for(let x=0;x<w;x++){const y=h*.5-fn(x/w)*h*.42;x?g.lineTo(x,y):g.moveTo(x,y);}
        g.stroke();
    }
    function draw(){
        const p=tracks[selected].patch;
        const w=(kind,x)=>kind===0?Math.sin(x*Math.PI*2):kind===1?1-4*Math.abs(x-.5):kind===2?2*x-1:x<.5?1:-1;
        plot($("waveA"),x=>p.waveA===0?Math.sin(x*2*Math.PI+p.fm*Math.sin(x*2*Math.PI*p.ratio)):w(p.waveA,x));
        plot($("waveB"),x=>w(p.waveB,(x*p.ratio)%1));
        const total=p.attack+p.decay+Math.max(100,p.gate)+p.release;
        plot($("envelope"),x=>{const t=x*total;let y=t<p.attack?t/p.attack:t<p.attack+p.decay?1-(1-p.sustain)*(t-p.attack)/p.decay:t<total-p.release?p.sustain:p.sustain*(1-(t-total+p.release)/p.release);return y*2-1;});
    }
    async function audio(){
        if(ctx&&node){await ctx.resume();return;}
        const AC=globalThis.AudioContext||globalThis.webkitAudioContext;
        if(!AC) throw Error("Web Audio unavailable");
        ctx=new AC();
        // Resume from the original user gesture before loading the module.
        const resumed=ctx.resume();
        try {
            await resumed;
            if(!ctx.audioWorklet) throw Error("AudioWorklet needs HTTPS and a supported browser");
            await ctx.audioWorklet.addModule("worklet.js");
            node=new AudioWorkletNode(ctx,"riddim",{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2]});
            node.port.onmessage=e=>{if(playing&&Number.isInteger(e.data.step))setHead(e.data.step);};
            node.onprocessorerror=()=>{playing=false;status("Audio engine error — reload to restart");};
            node.connect(ctx.destination);
            send({type:"tracks",tracks});send({type:"tempo",value:Number($("tempo").value)});send({type:"master",value:Number($("master").value)});
        }catch(e){try{await ctx.close();}catch{}ctx=null;node=null;throw e;}
    }
    async function action(run){
        if(busy)return;busy=true;
        try{await audio();run();}catch(e){status(e.message||"Audio unavailable");}finally{busy=false;}
    }
    function apply(name,p){
        const t=tracks[selected];t.name=name;t.patch=p;send({type:"patch",i:selected,patch:p});renderGrid();syncEditor();
    }
    $("play").onclick=()=>action(()=>{playing=true;send({type:"play"});$("play").disabled=true;$("stop").disabled=false;status("Playing · edit any patch live");});
    $("stop").onclick=()=>{playing=false;send({type:"stop"});setHead(-1);$("play").disabled=false;$("stop").disabled=true;status("Stopped");};
    $("audition").onclick=()=>action(()=>send({type:"trigger",i:selected,note:tracks[selected].patch.note}));
    $("tempo").onchange=()=>{const v=Math.max(60,Math.min(220,Number($("tempo").value)||132));$("tempo").value=v;send({type:"tempo",value:v});};
    $("master").oninput=()=>send({type:"master",value:Number($("master").value)});
    $("note").onchange=()=>{update("note",$("note").value);$("note").value=tracks[selected].patch.note;};
    $("gate").onchange=()=>{update("gate",$("gate").value);$("gate").value=tracks[selected].patch.gate;};
    $("pitched").onchange=()=>update("pitched",$("pitched").checked?1:0);
    $("init").onclick=()=>apply("Init Synth",D.patch({pitched:1,note:60,frequency:261.626,sustain:.7}));
    $("add").onclick=()=>{if(tracks.length>=12)return;const t={name:"Synth "+(tracks.length+1),patch:D.patch({pitched:1,sustain:.7}),steps:Array(16).fill(false),mute:false};tracks.push(t);send({type:"add",track:t});select(tracks.length-1);};
    $("preset").onchange=()=>{
        const [kind,n]=$("preset").value.split(":");const i=Number(n);
        if(kind==="drum")apply(D.drum[i][0],D.drumPatch(i));
        if(kind==="gm")apply(gmNames[i],D.gmPatch(i,globalThis.PocketOSFmPatch));
    };
    $("reset").onclick=()=>{if(!confirm("Replace the current pattern and patches with the demo?"))return; $("stop").click();tracks=D.initial();send({type:"tracks",tracks});select(0);status("Demo reset");};
    $("full").onclick=async()=>{try{if(document.fullscreenElement)await document.exitFullscreen();else if(document.documentElement.requestFullscreen)await document.documentElement.requestFullscreen();else status("iPad: use Share → Add to Home Screen for full screen");}catch{status("Use Add to Home Screen for full screen");}};
    D.drum.forEach(([name],i)=>$("drums").append(new Option(name,"drum:"+i)));
    gmNames.forEach((name,i)=>$("gm").append(new Option(String(i+1).padStart(3,"0")+" "+name,"gm:"+i)));
    controls();renderGrid();syncEditor();
})();
