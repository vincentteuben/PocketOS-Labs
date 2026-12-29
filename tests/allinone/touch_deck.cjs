"use strict";
const assert=require("node:assert/strict");
const {State,physical,zero,B,controls,profiles}=require("../../web/allinone/touch-deck.js");
let tests=0;
function eq(a,b){assert.deepEqual(a,b);++tests;}
const d=new State();
for(const [i,[name,expected]] of Object.entries(controls).entries()){
    d.down(i,name,0);eq(d.sample(0),{...zero(),...expected});
    d.up(i,20);eq(d.sample(84),{...zero(),...expected});eq(d.sample(85),zero());
}
d.down(1,"forward",100);d.down(2,"fire",100);d.down(3,"strafeRight",100);
eq(d.sample(100),{...zero(),buttons:B.R1,left_x:32767,left_y:32767});
d.down(4,"back",100);eq(d.sample(100).left_y,0);
d.down(5,"fire",100);d.up(2,200);eq(d.sample(200).buttons,B.R1);
d.up(5,200,true);eq(d.sample(200).buttons,0);
d.clear();eq(d.sample(200),zero());
const pad={connected:true,mapping:"standard",axes:[.75,-.5,-1,.1],buttons:Array.from({length:17},()=>({pressed:false,value:0}))};
for(const i of [0,2,5,9,12])pad.buttons[i].pressed=true;
pad.buttons[6].value=.5;pad.buttons[7].value=1;
const state=physical(pad);
eq(state,{buttons:B.A|B.X|B.R1|B.Start|B.Up,left_x:24575,left_y:16383,right_x:-32767,right_y:0,left_trigger:32768,right_trigger:65535});
d.down(1,"turnRight",210);eq(d.sample(210,state).right_x,0);
d.down(2,"forward",210);eq(d.sample(210,state).left_y,32767);
eq(physical(null),zero());eq(physical({...pad,mapping:""}),zero());eq(physical({...pad,connected:false}),zero());
d.clear();eq(d.sample(300,state),state);
eq(Object.keys(profiles).sort(),["CASIBARI","DOOM","GRAVITOM","NEVERBALL","STK","WOLF3D","YUANA"]);
for(const spec of Object.values(profiles)){
    for(const [name] of [...spec.move,...spec.actions]){
        if(!name)continue;
        eq(!!controls[name],true);
    }
}
d.down(10,"bite",400);d.down(11,"right",400);eq(d.sample(400),{...zero(),buttons:B.X,left_x:32767});d.clear();
d.down(12,"forceDown",500);eq(d.sample(500).right_y,-32767);d.clear();
console.log(`TOUCH DECK FAST PASS: ${tests} checks`);
