// PocketOS Touch Deck - raw Gamepad::State, never synthetic keyboard events.
(function (root) {
    "use strict";
    const B = Object.freeze({A:1,B:2,X:4,Y:8,Up:16,Down:32,Left:64,Right:128,L1:256,R1:512,Start:1024,Select:2048,L3:4096,R3:8192});
    const LIMIT = 32767, MIN_HOLD = 85, deadzone = .2;
    const zero = () => ({buttons:0,left_x:0,left_y:0,right_x:0,right_y:0,left_trigger:0,right_trigger:0});
    const controls = Object.freeze({
        strafeLeft:{left_x:-LIMIT}, forward:{left_y:LIMIT}, strafeRight:{left_x:LIMIT},
        turnLeft:{right_x:-LIMIT}, back:{left_y:-LIMIT}, turnRight:{right_x:LIMIT},
        fire:{buttons:B.R1}, use:{buttons:B.X}, ok:{buttons:B.A}, menu:{buttons:B.Start}
    });
    const clamp = (n,lo,hi) => Math.min(hi,Math.max(lo,n));
    const axis = n => !Number.isFinite(n)||Math.abs(n)<deadzone?0:Math.round(clamp(n,-1,1)*LIMIT);
    function physical(pad) {
        if (!pad?.connected || pad.mapping !== "standard") return zero();
        const s=zero(), order=[0,1,2,3,12,13,14,15,4,5,9,8,10,11];
        order.forEach((source,bit)=>{if(pad.buttons[source]?.pressed)s.buttons|=1<<bit;});
        [s.left_x,s.left_y,s.right_x,s.right_y]=[axis(pad.axes[0]),-axis(pad.axes[1])||0,axis(pad.axes[2]),-axis(pad.axes[3])||0];
        s.left_trigger=Math.round(clamp(pad.buttons[6]?.value||0,0,1)*65535);
        s.right_trigger=Math.round(clamp(pad.buttons[7]?.value||0,0,1)*65535);
        return s;
    }
    class State {
        constructor(){this.contacts=new Map();}
        down(id,name,now){if(controls[name]&&this.contacts.get(id)?.until!==Infinity)this.contacts.set(id,{name,now,until:Infinity});}
        up(id,now,cancel=false){const c=this.contacts.get(id);if(!c)return;if(cancel||now>=c.now+MIN_HOLD)this.contacts.delete(id);else c.until=c.now+MIN_HOLD;}
        clear(){this.contacts.clear();}
        sample(now,hardware=zero()){
            for(const [id,c] of this.contacts)if(now>=c.until)this.contacts.delete(id);
            const s=zero();
            // Multiple fingers on one button count once; opposite directions cancel.
            for(const name of new Set([...this.contacts.values()].map(c=>c.name))){
                const action=controls[name];s.buttons|=action.buttons||0;
                for(const k of ["left_x","left_y","right_x","right_y"])s[k]+=action[k]||0;
            }
            for(const k of ["left_x","left_y","right_x","right_y"])s[k]=clamp(s[k]+hardware[k],-LIMIT,LIMIT);
            s.buttons|=hardware.buttons;s.left_trigger=hardware.left_trigger;s.right_trigger=hardware.right_trigger;
            return s;
        }
        held(name){return [...this.contacts.values()].some(c=>c.name===name);}
    }
    const api={State,physical,zero,B,controls};
    if(typeof module!=="undefined")module.exports=api;
    else root.PocketOSTouchDeck=api;
})(typeof window!=="undefined"?window:globalThis);
