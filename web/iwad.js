// PocketOS Labs - the default IWAD is locally cached only after validation.
// SPDX-License-Identifier: GPL-2.0-or-later
(function (root) {
    "use strict";

    const CACHE = "pocketos-labs-doom-iwad-v1";
    const MAX_BYTES = 64 * 1024 * 1024;

    function parseManifest(raw) {
        if (!raw || typeof raw.path !== "string" ||
            !/^demo\/[a-zA-Z0-9._-]+\.wad$/i.test(raw.path)) return null;
        // An older private/fixture manifest is still supported, but not cached.
        if (raw.sha256 === undefined && raw.bytes === undefined)
            return {path: raw.path};
        if (typeof raw.sha256 !== "string" || !/^[a-f0-9]{64}$/.test(raw.sha256) ||
            !Number.isInteger(raw.bytes) || raw.bytes < 12 || raw.bytes > MAX_BYTES) return null;
        return {path: raw.path, bytes: raw.bytes, sha256: raw.sha256,
            version: typeof raw.version === "string" ? raw.version : ""};
    }

    // One atomic IndexedDB record per deployment. Store ArrayBuffer rather
    // than a stream/Response; this works across Safari navigation/reload.
    function createStore(env) {
        function transact(mode, action) {
            return new Promise((resolve, reject) => {
                if (!env.indexedDB) { reject(Error("IndexedDB unavailable")); return; }
                let open;
                try { open = env.indexedDB.open(CACHE, 1); }
                catch (error) { reject(error); return; }
                open.onupgradeneeded = () => open.result.createObjectStore("iwads");
                open.onerror = () => reject(open.error);
                open.onblocked = () => reject(Error("IndexedDB blocked"));
                open.onsuccess = () => {
                    const db = open.result;
                    try {
                        const tx = db.transaction("iwads", mode);
                        const req = action(tx.objectStore("iwads"));
                        tx.oncomplete = () => { const result = req.result; db.close(); resolve(result); };
                        tx.onabort = tx.onerror = () => { db.close(); reject(tx.error || req.error); };
                    } catch (error) { db.close(); reject(error); }
                };
            });
        }
        return {
            get: key => transact("readonly", store => store.get(key)),
            put: (key, value) => transact("readwrite", store => store.put(value, key)),
            delete: key => transact("readwrite", store => store.delete(key))
        };
    }

    function manifestUrl(base) { return new URL("default-iwad.json", base).href; }

    async function discover(base, env = root, store = createStore(env)) {
        const url = manifestUrl(base);
        try {
            const response = await env.fetch(url, {cache: "no-store"});
            // Honor an intentional removal rather than resurrect stale data.
            if (response.status === 404 || response.status === 410) return null;
            if (response.ok) return parseManifest(await response.json());
        } catch { /* Offline / unavailable: use last verified manifest. */ }
        try {
            const saved = await store.get(url);
            if (saved) return parseManifest(saved.manifest);
        } catch {}
        return null;
    }

    async function verifyBytes(data, manifest, env) {
        if (!(data instanceof ArrayBuffer) || data.byteLength < 12 || data.byteLength > MAX_BYTES)
            throw Error("Ongeldige WAD-grootte.");
        if (manifest.sha256) {
            if (data.byteLength !== manifest.bytes || !env.crypto || !env.crypto.subtle)
                throw Error("Standaard-WAD kan niet worden geverifieerd.");
            const digest = new Uint8Array(await env.crypto.subtle.digest("SHA-256", data));
            const hash = Array.from(digest, byte => byte.toString(16).padStart(2, "0")).join("");
            if (hash !== manifest.sha256) throw Error("Standaard-WAD checksum klopt niet.");
        }
        return data;
    }

    async function fetchBytes(url, manifest, env) {
        const response = await env.fetch(url, {cache: "no-store"});
        if (!response || !response.ok) throw Error("Standaard-WAD niet beschikbaar.");
        const length = response.headers.get("Content-Length");
        if (length && Number(length) > MAX_BYTES) throw Error("Ongeldige WAD-grootte.");
        return verifyBytes(await response.arrayBuffer(), manifest, env);
    }

    async function load(config, base, env = root, store = createStore(env)) {
        const manifest = parseManifest(config);
        if (!manifest) throw Error("Ongeldige standaard-WAD configuratie.");
        const url = new URL(manifest.path, base);
        // Only pinned defaults are persisted; legacy/private files are not.
        if (!manifest.sha256)
            return {blob: new Blob([await fetchBytes(url.href, manifest, env)]), cached: false};

        url.searchParams.set("sha256", manifest.sha256);
        const key = manifestUrl(base);
        try {
            const saved = await store.get(key);
            if (saved && saved.manifest && saved.manifest.sha256 === manifest.sha256 &&
                saved.manifest.path === manifest.path && saved.manifest.bytes === manifest.bytes) {
                const data = await verifyBytes(saved.data, manifest, env);
                return {blob: new Blob([data]), cached: true, source: "cache"};
            }
        } catch {
            // A corrupted / truncated entry is never passed to the engine.
            try { await store.delete(key); } catch {}
        }

        const data = await fetchBytes(url.href, manifest, env);
        let cached = false;
        try {
            await store.put(key, {manifest, data});
            cached = true;
        } catch { /* Storage denied / quota exceeded: still playable. */ }
        return {blob: new Blob([data]), cached, source: "network"};
    }

    const api = {CACHE, parseManifest, createStore, discover, load};
    if (typeof module !== "undefined" && module.exports) module.exports = api;
    else root.WadCache = api;
})(globalThis);
