'use strict';
const fs=require('node:fs'),path=require('node:path'),readline=require('node:readline'),assert=require('node:assert/strict');
const {randomBytes}=require('node:crypto'),{performance}=require('node:perf_hooks');
const {ContactNode,challenge,verifyHello,verifyResponse,wire,digest}=require('../first_contact.cjs');
const {format}=require('../euid.cjs');
const expected='8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48';
const binary=fs.readFileSync(process.env.POCKETOS_WASM || path.join(__dirname,'../../build/runtime/PocketOS.wasm'));assert.equal(digest(binary),expected);
const local=new ContactNode(binary),booted_at=new Date().toISOString();
let hello,remote,nonce,request,bootMeta,start;
const emit=v=>console.log(JSON.stringify(v));
const rl=readline.createInterface({input:process.stdin,crlfDelay:Infinity});
rl.on('line',line=>{
 try{
  const x=JSON.parse(line);
  if(!hello){
   bootMeta=x.evidence;hello=Buffer.from(x.bytes,'base64');remote=verifyHello(local.receive(hello),local.euid);
   assert.equal(format(remote),bootMeta.remote_euid);assert.equal(bootMeta.wasm_sha256,expected);assert.deepEqual(bootMeta.hello,wire(hello));
   assert.equal(bootMeta.provider,'cloudflare-worker');assert.equal(bootMeta.core_commit,'fac3bce1d87224370fe5f2c042545f73f8de8db7');assert.equal(bootMeta.neith_commit,'96804988a99f1d42095b894b96d19485ffdf7cf1');
   nonce=randomBytes(32);start=performance.now();request=local.send(remote,challenge(2,remote,local.euid,nonce));emit({challenge:request.toString('base64')});
  }else{
   const bytes=Buffer.from(x.bytes,'base64'),e=x.evidence;
   verifyResponse(local.receive(bytes),remote,local.euid,nonce);
   for(const k of ['provider','colo','worker_instance','wasm_sha256','core_commit','neith_commit','booted_at'])assert.equal(e[k],bootMeta[k]);
   assert.equal(e.status,'responded');assert.equal(e.local_euid,format(local.euid));assert.equal(e.remote_euid,format(remote));assert.equal(e.nonce,nonce.toString('hex'));
   const streams={hello:wire(hello),challenge:wire(request),response:wire(bytes)};assert.deepEqual(e.wire,streams);
   emit({status:'FIRST_VIRTUAL_CONTACT_II',transport:'WSS binary Radio frames over one live connection (no GitHub artifact relay)',local:{runtime:'Node.js '+process.version,euid:format(local.euid),booted_at,boot_ms:local.ready.cold_boot_ms,core_boot_ms:local.ready.core_boot_ms,wasm_sha256:expected},remote:e,wire:streams,challenge_response_ms:performance.now()-start,verified_at:new Date().toISOString()});
   rl.close();
  }
 }catch(e){console.error(e.message);process.exit(1);}
});
