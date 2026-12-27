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
        if (!/^[a-f0-9]{64}$/.test(raw.sha256) || !Number.isInteger(raw.bytes) ||
            raw.bytes < 12 || raw.bytes > MAX_BYTES) return null;
        return {path: raw.path, bytes: raw.bytes, sha256: raw.sha256,
            version: typeof raw.version === "string" ? raw.version : ""};
    }

    async function openCache(env) {
        try {
            return env.caches ? await env.caches.open(CACHE) : null;
        } catch { return null; }
    }

    function manifestUrl(base) { return new URL("default-iwad.json", base).href; }

    async function discover(base, env = root) {
        const url = manifestUrl(base);
        let response;
        try {
            response = await env.fetch(url, {cache: "no-store"});
            // Honor an intentional removal rather than resurrect stale data.
            if (response.status === 404 || response.status === 410) return null;
            if (response.ok) return parseManifest(await response.json());
        } catch { /* Offline / unavailable: use last verified manifest. */ }
        try {
            const cache = await openCache(env);
            const saved = cache && await cache.match(url);
            if (saved) return parseManifest(await saved.json());
        } catch {}
        return null;
    }

    async function verifiedBlob(response, manifest, env) {
        if (!response || !response.ok) throw Error("Standaard-WAD niet beschikbaar.");
        const blob = await response.blob();
        if (blob.size < 12 || blob.size > MAX_BYTES) throw Error("Ongeldige WAD-grootte.");
        if (manifest.sha256) {
            if (blob.size !== manifest.bytes || !env.crypto || !env.crypto.subtle)
                throw Error("Standaard-WAD kan niet worden geverifieerd.");
            const digest = new Uint8Array(await env.crypto.subtle.digest("SHA-256", await blob.arrayBuffer()));
            const hash = Array.from(digest, byte => byte.toString(16).padStart(2, "0")).join("");
            if (hash !== manifest.sha256) throw Error("Standaard-WAD checksum klopt niet.");
        }
        return blob;
    }

    async function load(config, base, env = root) {
        const manifest = parseManifest(config);
        if (!manifest) throw Error("Ongeldige standaard-WAD configuratie.");
        const url = new URL(manifest.path, base);
        // Hash-addressed same-origin entry; only pinned defaults are persisted.
        if (!manifest.sha256)
            return {blob: await verifiedBlob(await env.fetch(url.href), manifest, env), cached: false};

        url.searchParams.set("sha256", manifest.sha256);
        const cache = await openCache(env);
        if (cache) {
            try {
                const saved = await cache.match(url.href);
                if (saved) {
                    const blob = await verifiedBlob(saved, manifest, env);
                    return {blob, cached: true, source: "cache"};
                }
            } catch {
                // A corrupted / truncated entry is never passed to the engine.
                try { await cache.delete(url.href); } catch {}
            }
        }

        const blob = await verifiedBlob(await env.fetch(url.href, {cache: "no-store"}), manifest, env);
        let cached = false;
        if (cache) {
            try {
                await cache.put(url.href, new Response(blob, {headers: {"Content-Type": "application/octet-stream"}}));
                cached = true;
                await cache.put(manifestUrl(base), new Response(JSON.stringify(manifest),
                    {headers: {"Content-Type": "application/json"}}));
            } catch { /* Storage denied / quota exceeded: still playable. */ }
        }
        return {blob, cached, source: "network"};
    }

    const api = {CACHE, parseManifest, discover, load};
    if (typeof module !== "undefined" && module.exports) module.exports = api;
    else root.WadCache = api;
})(globalThis);
