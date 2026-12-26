//
//  Local headless controller. Only public handshake and native bytes leave it.
//
import readline from 'node:readline';
import {readFileSync,statSync} from 'node:fs';
import {resolve} from 'node:path';
import {controllerHandshake,trust} from './endpoint.mjs';
import {readSecret} from './provision.mjs';
import {check,hash} from './crypto.mjs';

const [bundle,keyFile]=process.argv.slice(2);
check(bundle&&keyFile,'Usage: peer.mjs PACKAGE_DIRECTORY CONTROLLER.key');
const config=JSON.parse(readFileSync(resolve(bundle,'config.json'),'utf8'));
const {slots}=await trust(config),path=resolve(bundle,'A.wasm');
check(statSync(path).size===slots.A.bytes,'Local controller size mismatch');
const a=readFileSync(path);
check(await hash(a)===slots.A.sha256,'Local controller digest mismatch');
const module=new WebAssembly.Module(a);
let handshake,controller;
const secret=readSecret(keyFile);
for await(const line of readline.createInterface({input:process.stdin,crlfDelay:Infinity})) {
    try {
        check(line.length<=32768,'Local input bound');
        const q=JSON.parse(line);
        let result;
        if(q.type==='CHALLENGE') {
            check(!handshake&&!controller,'Already provisioned');
            handshake=await controllerHandshake(config,secret,q.challenge);
            result={proof:handshake.proof};
        } else if(q.type==='READY') {
            check(handshake&&!controller,'Unexpected ready');
            controller=await handshake.finish(q.ready,module);handshake=null;
            result={ok:true,session:controller.transcript};
        } else if(q.type==='SEND') {
            check(controller,'No session');
            result={wires:(await controller.send(q.op,q.args||{})).map(x=>Buffer.from(x).toString('base64'))};
        } else if(q.type==='RECEIVE') {
            check(controller&&typeof q.wire==='string'&&q.wire.length<=5464,'Wire bound');
            result={received:await controller.receive(new Uint8Array(Buffer.from(q.wire,'base64')))};
        } else throw Error('Unknown local command');
        console.log(JSON.stringify(result));
    } catch {console.log(JSON.stringify({error:'Fortress local protocol rejected'}));process.exitCode=1;break;}
}
