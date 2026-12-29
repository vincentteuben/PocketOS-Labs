// Only in owner-approved sprint previews. Namespace the browser storage APIs
// used by Labs so a preview does not overwrite a stable save or IWAD cache.
(() => {
    "use strict";
    const prefix = __FASTLANE_PREFIX__;
    try {
        const proto = Storage.prototype;
        const get = proto.getItem, set = proto.setItem, remove = proto.removeItem, key = proto.key;
        const length = Object.getOwnPropertyDescriptor(proto, "length");
        const keys = self => {
            const result = [];
            for (let i=0; i<length.get.call(self); ++i) {
                const k=key.call(self,i);
                if (k && k.startsWith(prefix)) result.push(k.slice(prefix.length));
            }
            return result;
        };
        proto.getItem = function(k) { return get.call(this,prefix+String(k)); };
        proto.setItem = function(k,v) { return set.call(this,prefix+String(k),v); };
        proto.removeItem = function(k) { return remove.call(this,prefix+String(k)); };
        proto.key = function(i) { return keys(this)[i] ?? null; };
        proto.clear = function() { for (const k of keys(this)) remove.call(this,prefix+k); };
        if (length.configurable) Object.defineProperty(proto,"length",{...length,get(){return keys(this).length;}});
    } catch (_) { /* Safari can deny storage entirely. */ }
    try {
        const proto = IDBFactory.prototype, open = proto.open, remove = proto.deleteDatabase, databases = proto.databases;
        proto.open = function(name,...args) {return open.call(this,prefix+String(name),...args);};
        proto.deleteDatabase = function(name) {return remove.call(this,prefix+String(name));};
        if (databases) proto.databases = async function() {
            return (await databases.call(this)).filter(x=>x.name?.startsWith(prefix)).map(x=>({...x,name:x.name.slice(prefix.length)}));
        };
    } catch (_) {}
    // Never install a preview service worker: its lifetime must not outlive
    // the sprint or interfere with the production shell.
    try {
        if (navigator.serviceWorker) navigator.serviceWorker.register = () => Promise.reject(new Error("Service workers disabled for preview"));
    } catch (_) {}
})();
