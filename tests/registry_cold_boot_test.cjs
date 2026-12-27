'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {spawnSync} = require('node:child_process');
const {request, boot} = require('../tools/runtime_job.cjs');
const {withRegistryStore} = require('../tools/registry_store.cjs');
const batch = commands => JSON.stringify({version:1, commands});
const get = path => ({op:'registry_get', path});
const set = (path,value) => ({op:'registry_set',path,value});
const theme = '/persistent/IDENTITY/theme', fps = '/persistent/SYSINFO/target_fps';
const animations = '/persistent/SYSINFO/animations';
const dir = fs.mkdtempSync(path.join(os.tmpdir(),'pocketos-registry-'));
const state = path.join(dir,'node.prg');
const other = path.join(dir,'other.prg');
const raw = Buffer.alloc(12); raw.write('PRG1');
try {
  assert.throws(()=>request(batch([set(theme,'DARK')])));
  for (const bad of [set(theme,true), set(fps,9), set(fps,61), set(animations,1),
    set('/volatile/CLOCK/time_ms',15), set('/persistent/IDENTITY/euid','evil'),
    {op:'registry_restore',hex:'aaaa'}, {op:'registry_snapshot'},
    {...set(theme,'DARK'),file:'/etc/passwd'}]) {
    assert.throws(()=>request(batch([bad]),true));
  }
  assert.equal(request(batch([set(theme,'DARK')]),true)[0].code,26);
  withRegistryStore(state, store => {
    assert.equal(store.state,null);
    assert.throws(()=>withRegistryStore(state,()=>{}), /EEXIST/);
    store.save(raw);
  });
  assert.deepEqual(fs.readFileSync(state),raw);
  assert.equal(fs.statSync(state).mode & 0o777,0o600);
  withRegistryStore(state, store=>assert.deepEqual(store.state,raw));
  fs.unlinkSync(state);
  console.log('PASS Registry local-only schema, exclusive store lock and atomic 12-byte backend');
  if (process.argv.includes('--schema-only')) process.exitCode = 0;
  else {
    function run(commands, file=state, expected=0) {
      const input=path.join(dir,'input.json'), output=path.join(dir,'output.json');
      fs.writeFileSync(input,batch(commands));
      const args=[path.resolve(__dirname,'../tools/runtime_job.cjs'),'--request',input,output];
      if(file) args.push('--registry-state',file);
      const child=spawnSync(process.execPath,args,{encoding:'utf8',timeout:10000});
      assert.equal(child.status,expected,child.error || child.stderr || child.stdout);
      return JSON.parse(fs.readFileSync(output,'utf8'));
    }
    const first = run([{op:'registry_list',prefix:'/persistent'},set(theme,'DARK'),set(fps,45),
      set(animations,false),{op:'todo_add',title:'Cold boot me'},get('/volatile/TODO/count'),
      {op:'vm_call',id:42,hex:'0161616263'},get('/volatile/CLOCK/time_ms'),get('/SYSINFO/target_fps'),
      get('/volatile/SERVICES/SYSINFO/target_fps')]);
    assert.equal(first.status,'ok');
    assert.match(first.results[0].text,/\/persistent\/IDENTITY\/theme.*LIGHT/);
    assert.match(first.results[5].text,/count.* = 1/);
    assert.equal(first.results[6].abi_status,0);
    assert.match(first.results[7].text,/time_ms \[INT\] = \d+/);
    assert.match(first.results[8].text,/target_fps = 45/);
    assert.match(first.results[9].text,/target_fps.* = 45/);
    const saved=fs.readFileSync(state);
    assert.equal(saved.length,12);
    const second=run([get(theme),get(fps),get(animations),get('/SYSINFO/target_fps'),
      get('/volatile/SERVICES/SYSINFO/animations'),get('/volatile/TODO/count'),{op:'todo_list'},
      {op:'vm_call',id:44,hex:'61'},{op:'registry_list',prefix:'/volatile/CORE'},
      {op:'registry_list',prefix:'/volatile/SERVICES/SYSINFO'},{op:'registry_list',prefix:'/persistent/IDENTITY'},
      get('/volatile/IDENTITY/theme')]);
    assert.notEqual(first.euid,second.euid); // actual fresh process/guest, not warm state
    assert.match(second.results[0].text,/DARK/);
    assert.match(second.results[1].text,/45/);
    assert.match(second.results[2].text,/false/);
    assert.match(second.results[3].text,/target_fps = 45/);
    assert.match(second.results[4].text,/animations.*false/);
    assert.match(second.results[5].text,/count.* = 0/);
    assert.deepEqual(second.results[6].todo.items,[]);
    assert.equal(second.results[7].hex,'0100000000');
    assert.match(second.results[8].text,/\/volatile\/CORE\/version/);
    assert.match(second.results[9].text,/\/volatile\/SERVICES\/SYSINFO\/target_fps/);
    assert.match(second.results[10].text,/theme.*DARK/);
    assert.ok(!second.results[10].text.includes('SYSINFO'));
    assert.match(second.results[11].text,/DARK/);
    assert.deepEqual(fs.readFileSync(state),saved); // reads don't rewrite
    assert.match(run([get(theme)],other).results[0].text,/LIGHT/);
    assert.ok(!fs.existsSync(other));
    assert.match(run([get(theme)],null).results[0].text,/LIGHT/);
    assert.equal(run([set(theme,'DARK')],null,1).status,'rejected_or_faulted');
    assert.equal(run([set(fps,0)],state,1).status,'rejected_or_faulted');
    assert.deepEqual(fs.readFileSync(state),saved);
    assert.equal(run([get('/persistent/UNKNOWN/key')],state,1).status,'command_failed');
    // Native boundary: corrupt snapshot rejection and no ability to restore a live guest.
    const corrupted=Buffer.from(saved); corrupted[4]^=1; fs.writeFileSync(state,corrupted);
    assert.equal(run([get(theme)],state,1).status,'rejected_or_faulted');
    assert.deepEqual(fs.readFileSync(state),corrupted);
    fs.writeFileSync(state,saved);
    const {w}=boot(undefined,undefined,saved);
    new Uint8Array(w.memory.buffer).set(saved,w.rod_input());
    assert.equal(w.rod_exec(28,saved.length,0,0,0,0,0,0),0);
    const key=Buffer.from('/persistent/IDENTITY/theme');
    new Uint8Array(w.memory.buffer).set(key,w.rod_input());
    assert.equal(w.rod_exec(26,key.length,2,0,0,0,0,0),0);
    // Existing PVM control changes remain volatile, even with a disk backend.
    const body=Buffer.concat([Buffer.from([6,0,0,2,25,0,0,0,5,0,0,7,10]),Buffer.from('SYSINFOtarget_fps'),Buffer.from([0])]);
    const header=Buffer.alloc(16); header.write('PVM1'); header.writeUInt16LE(44,4); header.writeUInt16LE(body.length,6);
    const legacy=run([{op:'vm_load',hex:Buffer.concat([header,body]).toString('hex')},{op:'vm_start'},get('/SYSINFO/target_fps'),get(fps)]);
    assert.match(legacy.results[2].text,/target_fps = 25/);
    assert.match(legacy.results[3].text,/target_fps.*45/);
    assert.deepEqual(fs.readFileSync(state),saved);
    assert.match(run([get('/SYSINFO/target_fps')]).results[0].text,/target_fps = 45/);
    const next=run([set(theme,'LIGHT'),get(theme)]);
    assert.equal(next.status,'ok');
    assert.match(run([get(theme),get(fps)]).results[0].text,/LIGHT/);
    assert.match(run([get(fps)]).results[0].text,/45/);
    console.log('PASS true cold boot across separate Node processes: theme/FPS/animations restored, TODO and RAM file lost, fresh EUID, independent store, invalid/corrupt state rejected');
  }
} finally { fs.rmSync(dir,{recursive:true,force:true}); }
