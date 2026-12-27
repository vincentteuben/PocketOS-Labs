// RIDDIM / PocketOS Labs — original, sample-free live instrument engine.
(function(root) {
    "use strict";
    const TAU = Math.PI * 2;
    const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
    const waves = ["sine", "triangle", "saw", "square"];
    const spec = {
        frequency:[20,12000,60], waveA:[0,3,0], waveB:[0,3,0], mix:[0,1,0],
        ratio:[0.1,8,2], detune:[-100,100,0], fm:[0,8,0], fmColor:[0,1,0.2],
        noise:[0,1,0], pitch:[0,48,0], pitchDecay:[2,500,40],
        attack:[1,1000,3], decay:[10,2000,240], sustain:[0,1,0], release:[10,2000,80],
        cutoff:[60,18000,12000], resonance:[0,0.92,0], highpass:[0,1,0],
        drive:[0,8,0], lfoRate:[0.1,20,2], lfoDepth:[0,2,0],
        bursts:[1,5,1], burstRate:[6,120,75], level:[0,1,0.75], pan:[-1,1,0],
        note:[0,127,60], gate:[20,1500,120], pitched:[0,1,0]
    };
    function patch(values = {}) {
        const p = {};
        for (const [k,[lo,hi,def]] of Object.entries(spec)) {
            p[k] = Number.isFinite(values[k]) ? clamp(values[k],lo,hi) : def;
        }
        for (const k of ["waveA","waveB","bursts","note","pitched"]) p[k] = Math.round(p[k]);
        return p;
    }
    const drum = [
        ["Kick", {frequency:52,pitch:36,pitchDecay:34,attack:1,decay:280,noise:.025,cutoff:6500,drive:2.1,level:.9,gate:310}],
        ["Clap", {frequency:720,noise:.98,mix:.22,waveB:3,ratio:1.41,attack:1,decay:170,cutoff:2100,highpass:1,bursts:4,burstRate:90,drive:.7,level:.65,gate:200}],
        ["Open hi-hat", {frequency:4100,ratio:1.41,fm:2.1,fmColor:1,mix:.12,noise:.72,attack:2,decay:380,cutoff:6400,highpass:1,level:.45,gate:420,pan:.24}],
        ["Closed hi-hat", {frequency:5600,ratio:1.73,fm:2.4,fmColor:1,noise:.8,attack:1,decay:68,cutoff:6800,highpass:1,level:.42,gate:80,pan:-.22}]
    ];
    const defaultSteps = [[0,4,8,12],[0,8],[2,6,10,14],Array.from({length:16},(_,i)=>i)];
    function drumPatch(index) { return patch(drum[index][1]); }
    function initial() {
        return drum.map(([name],i)=>({name,patch:drumPatch(i),steps:Array.from({length:16},(_,s)=>defaultSteps[i].includes(s)),mute:false}));
    }
    function gmPatch(program, fmPatch) {
        const [ratio,index,a,d,s,r,level,color] = fmPatch(program);
        return patch({pitched:1,note:60,frequency:261.626,ratio,fm:index,fmColor:color,
            attack:a*1000,decay:d*1000,sustain:s,release:r*1000,level:Math.min(1,level*.7),gate:170,cutoff:14000});
    }
    function blep(t,dt) {
        if (t < dt) { t /= dt; return t+t-t*t-1; }
        if (t > 1-dt) { t=(t-1)/dt; return t*t+t+t+1; }
        return 0;
    }
    function wave(kind,t,dt,mod=0) {
        if (kind===0) return Math.sin(TAU*t+mod);
        if (kind===1) return 1-4*Math.abs(t-.5);
        if (kind===2) return 2*t-1-blep(t,dt);
        return (t<.5?1:-1)+blep(t,dt)-blep((t+.5)%1,dt);
    }
    function voice() {
        return {active:false,age:0,phase:0,phaseB:0,noise:1,ic1:0,ic2:0,
            env:0,release:false,releaseLevel:0,released:0,velocity:1,freq:0,gate:0,note:60,last:0};
    }
    class Engine {
        constructor(rate=48000, onStep=()=>{}) {
            this.rate=rate; this.onStep=onStep; this.tracks=[]; this.tempo=132; this.master=.8;
            this.playing=false; this.step=-1; this.until=0;
            this.setTracks(initial());
        }
        setTracks(tracks) {
            this.tracks=tracks.slice(0,12).map(t=>({
                patch:patch(t.patch), smooth:patch(t.patch), steps:Array.from({length:16},(_,i)=>!!t.steps[i]),
                mute:!!t.mute, voices:Array.from({length:8},voice), serial:0
            }));
        }
        add(track) {
            if (this.tracks.length>=12) return;
            this.tracks.push({patch:patch(track.patch),smooth:patch(track.patch),steps:Array(16).fill(false),
                mute:false,voices:Array.from({length:8},voice),serial:0});
        }
        update(i, changes) {
            const t=this.tracks[i]; if(t) t.patch=patch({...t.patch,...changes});
        }
        setStep(i,s,on) { if(this.tracks[i] && s>=0 && s<16) this.tracks[i].steps[s]=!!on; }
        setMute(i,mute) { if(this.tracks[i]) this.tracks[i].mute=!!mute; }
        start() { if(this.playing) return; this.playing=true; this.step=-1; this.until=0; }
        stop() {
            this.playing=false; this.step=-1;
            for(const t of this.tracks) for(const v of t.voices) if(v.active&&!v.release) this.release(v);
        }
        release(v) { v.release=true; v.released=0; v.releaseLevel=v.env; }
        trigger(i,note,velocity=1) {
            const t=this.tracks[i]; if(!t) return;
            const p=t.patch;
            let v=t.voices.find(v=>!v.active);
            if(!v) v=t.voices.reduce((a,b)=>a.age>b.age?a:b);
            // Reset phases on attack. A tiny attack suppresses discontinuities.
            Object.assign(v,{active:true,age:0,phase:0,phaseB:0,noise:(++t.serial*0x45d9f3b)|1,
                ic1:0,ic2:0,env:0,release:false,releaseLevel:0,released:0,velocity,
                freq:p.frequency,gate:p.gate,note:note ?? p.note,last:0});
        }
        sample(t,v) {
            const p=t.smooth, dt=1/this.rate, age=v.age;
            const a=p.attack*.001, d=p.decay*.001;
            if (!v.release && age>=v.gate*.001) this.release(v);
            if(v.release) {
                v.env=v.releaseLevel*Math.max(0,1-v.released/(p.release*.001));
                v.released+=dt;
                if(v.env<=0) { v.active=false; return 0; }
            } else {
                v.env=age<a?age/a:p.sustain+(1-p.sustain)*Math.max(0,1-(age-a)/d)**2;
            }
            const base=p.pitched?440*2**((v.note-69)/12):p.frequency;
            const hz=base*2**((p.pitch*Math.exp(-age/(p.pitchDecay*.001))+
                p.lfoDepth*Math.sin(TAU*age*p.lfoRate))/12);
            const da=clamp(hz*dt,.00001,.42);
            const db=clamp(hz*p.ratio*2**(p.detune/1200)*dt,.00001,.42);
            const mod=p.fm*(p.fmColor+(1-p.fmColor)*Math.exp(-age/d))*Math.sin(TAU*v.phaseB);
            const osA=wave(p.waveA,v.phase,da,mod);
            const osB=wave(p.waveB,v.phaseB,db);
            v.phase=(v.phase+da)%1; v.phaseB=(v.phaseB+db)%1;
            v.noise^=v.noise<<13; v.noise^=v.noise>>>17; v.noise^=v.noise<<5;
            const noise=(v.noise>>>0)/2147483648-1;
            const burst=age*p.burstRate;
            const pulse=(p.bursts>1 && burst<p.bursts)? .2+.8*Math.exp(-5*(burst%1)):1;
            const raw=((osA*(1-p.mix)+osB*p.mix)*(1-p.noise)+noise*p.noise*pulse);
            // Trapezoidal state-variable filter: resonant low/high pass.
            const v3=raw-v.ic2, v1=t.a1*v.ic1+t.a2*v3;
            const v2=v.ic2+t.a2*v.ic1+t.a3*v3;
            v.ic1=2*v1-v.ic1; v.ic2=2*v2-v.ic2;
            const hp=raw-t.k*v1-v2;
            const filtered=v2*(1-p.highpass)+hp*p.highpass;
            const drive=1+p.drive;
            const x=filtered*drive;
            const shaped=x/(1+Math.abs(x));
            v.age+=dt;
            v.last=shaped*v.env*v.velocity*p.level;
            return v.last;
        }
        render(left,right) {
            const rate=this.rate;
            // Each block picks up all incoming control edits. Smooth continuous
            // values within the block, including notes that are already sounding.
            const smoothing=1-Math.exp(-left.length/(rate*.012));
            for(const t of this.tracks) for(const k in t.patch) {
                if(["waveA","waveB","bursts","note","pitched"].includes(k)) t.smooth[k]=t.patch[k];
                else t.smooth[k]+=(t.patch[k]-t.smooth[k])*smoothing;
            }
            for(const t of this.tracks) {
                const g=Math.tan(Math.PI*Math.min(t.smooth.cutoff,rate*.42)/rate);
                t.k=2-1.9*t.smooth.resonance;
                t.a1=1/(1+g*(g+t.k)); t.a2=g*t.a1; t.a3=g*t.a2;
            }
            for(let s=0;s<left.length;s++) {
                if(this.playing && this.until<=0) {
                    this.step=(this.step+1)%16;
                    for(let i=0;i<this.tracks.length;i++) if(this.tracks[i].steps[this.step]) this.trigger(i);
                    this.until+=rate*60/clamp(this.tempo,60,220)/4;
                    this.onStep(this.step);
                }
                if(this.playing) this.until--;
                let l=0,r=0;
                for(const t of this.tracks) {
                    let sum=0;
                    for(const v of t.voices) if(v.active) sum+=this.sample(t,v);
                    if(t.mute) continue;
                    l+=sum*Math.sqrt((1-t.smooth.pan)*.5);
                    r+=sum*Math.sqrt((1+t.smooth.pan)*.5);
                }
                l*=this.master*.75; r*=this.master*.75;
                left[s]=l/(1+Math.abs(l)); right[s]=r/(1+Math.abs(r));
            }
        }
        message(msg) {
            const {type,i}=msg;
            if(type==="patch") this.update(i,msg.patch);
            else if(type==="step") this.setStep(i,msg.step,msg.on);
            else if(type==="mute") this.setMute(i,msg.mute);
            else if(type==="add") this.add(msg.track);
            else if(type==="trigger") this.trigger(i,msg.note);
            else if(type==="tracks" && !this.playing) this.setTracks(msg.tracks);
            else if(type==="tempo") this.tempo=clamp(msg.value,60,220);
            else if(type==="master") this.master=clamp(msg.value,0,1);
            else if(type==="play") this.start();
            else if(type==="stop") this.stop();
        }
    }
    const api={spec,waves,drum,drumPatch,initial,patch,gmPatch,Engine};
    if(typeof module!=="undefined"&&module.exports) module.exports=api;
    else root.RiddimDSP=api;
})(globalThis);
