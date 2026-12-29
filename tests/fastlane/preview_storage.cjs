const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
class Storage {
    constructor(){this.data=new Map();}
    get length(){return this.data.size;}
    getItem(k){return this.data.get(k)??null;}
    setItem(k,v){this.data.set(String(k),String(v));}
    removeItem(k){this.data.delete(k);}
    key(i){return [...this.data.keys()][i]??null;}
    clear(){this.data.clear();}
}
class IDBFactory {
    open(name){return name;}
    deleteDatabase(name){return name;}
    async databases(){return [{name:"stable",version:1},{name:"pocketos.preview.a.save",version:2}];}
}
(async()=>{
    const store=new Storage(), idb=new IDBFactory();
    const raw=Storage.prototype.getItem;
    store.setItem("theme","stable");
    store.setItem("pocketos.preview.b.theme","other sprint");
    const navigator={serviceWorker:{register:()=>Promise.resolve()}};
    const shim=fs.readFileSync("tools/fastlane/preview-storage.js","utf8").replace("__FASTLANE_PREFIX__",JSON.stringify("pocketos.preview.a."));
    vm.runInNewContext(shim,{Storage,IDBFactory,navigator});
    assert.equal(store.getItem("theme"),null);
    store.setItem("theme","preview");
    assert.equal(store.getItem("theme"),"preview");
    assert.equal(raw.call(store,"theme"),"stable");
    assert.equal(store.length,1);
    assert.equal(store.key(0),"theme");
    store.clear();
    assert.equal(raw.call(store,"theme"),"stable");
    assert.equal(raw.call(store,"pocketos.preview.b.theme"),"other sprint");
    assert.equal(idb.open("save"),"pocketos.preview.a.save");
    assert.equal(idb.deleteDatabase("save"),"pocketos.preview.a.save");
    assert.deepEqual(JSON.parse(JSON.stringify(await idb.databases())),[{name:"save",version:2}]);
    await assert.rejects(navigator.serviceWorker.register());
    console.log("FAST preview storage isolation PASS");
})().catch(err=>{console.error(err);process.exit(1);});
