// Two devices that talk to each other without a server in between: WebRTC,
// with a code that the players send to each other themselves.
//
//   the first one:  invite() -> code -> ... -> finish( answer )
//   the second one: accept( code ) -> answer -> ...
//
// A code holds the addresses and the fingerprint of one device, and nothing else.
// It comes from outside, so every part is checked before the browser sees it.
"use strict";
const HellyardLink = (() => {
    const VERSION = "HY1";
    // Only asked when the player chooses "over the internet": it tells a device its own address.
    const STUN = [{ urls: "stun:stun.cloudflare.com:3478" }];

    const checksum = text => {
        let sum = 2166136261;
        for (const c of text) sum = Math.imul(sum ^ c.charCodeAt(0), 16777619) >>> 0;
        return sum.toString(36).padStart(7, "0").slice(-5);
    };
    const pack = text => btoa(text).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
    const unpack = text => atob(text.replace(/-/g, "+").replace(/_/g, "/"));

    const encode = (kind, sdp) => {
        const line = name => (sdp.match(new RegExp("^a=" + name + ":(.*)$", "m")) || [])[1]?.trim();
        const print = line("fingerprint").replace(/^sha-256 /i, "").split(":").map(h => String.fromCharCode(parseInt(h, 16))).join("");
        const seen = new Set();
        for (const [, transport, address, port, type] of sdp.matchAll(/^a=candidate:\S+ 1 (\S+) \d+ (\S+) (\d+) typ (\S+)/gm))
            if (transport.toLowerCase() === "udp" && (type === "host" || type === "srflx")) seen.add(`${type[0]} ${address} ${port}`);
        if (!seen.size) throw new Error("no way out of this device");
        // The address on the internet first: it may never fall off a long list.
        const ways = [...seen].sort((a, b) => (b[0] === "s") - (a[0] === "s"));
        const body = pack([kind, line("ice-ufrag"), line("ice-pwd"), pack(print), ways.slice(0, 8).join(",")].join("|"));
        return `${VERSION}-${body}-${checksum(body)}-END`;
    };

    const decode = (kind, given) => {
        // Chat programs add spaces, line ends and words around a code.
        const [, body, sum] = given.replace(/[\s>\u200b-\u200f\u2060\ufeff]+/g, "").match(/HY1-([\w-]{60,1500}?)-([a-z0-9]{5})-END/) || [];
        if (!body) throw new Error(/HY\d+-/.test(given) && !given.includes(VERSION + "-") ? "version" : "code");
        if (checksum(body) !== sum) throw new Error("code");
        const [is, user, password, print, ways, ...more] = unpack(body).split("|");
        if (is !== kind) throw new Error(is === "o" || is === "a" ? "other" : "code");
        const bytes = [...unpack(print)].map(c => c.charCodeAt(0).toString(16).padStart(2, "0").toUpperCase());
        const list = ways.split(",").map(way => way.match(/^([hs]) ([0-9A-Fa-f:.]{3,45}|[\w-]{1,64}\.local) (\d{1,5})$/));
        if (more.length || !/^[\w+/-]{4,256}$/.test(user) || !/^[\w+/-]{22,256}$/.test(password) || bytes.length !== 32 || !list.length || list.length > 8 || list.some(way => !way || way[3] > 65535)) throw new Error("code");
        const candidates = list.map(([, type, address, port], i) => `candidate:${i + 1} 1 udp ${(type === "h" ? 2122260223 : 1686052607) - i * 256} ${address} ${port} typ ${type === "h" ? "host" : "srflx raddr 0.0.0.0 rport 0"}`);
        const sdp = ["v=0", "o=- 1 2 IN IP4 127.0.0.1", "s=-", "t=0 0", "a=group:BUNDLE 0", "m=application 9 UDP/DTLS/SCTP webrtc-datachannel", "c=IN IP4 0.0.0.0",
            "a=ice-ufrag:" + user, "a=ice-pwd:" + password, "a=fingerprint:sha-256 " + bytes.join(":"), "a=setup:" + (kind === "o" ? "actpass" : "active"), "a=mid:0", "a=sctp-port:5000", "a=max-message-size:262144", ""].join("\r\n");
        return { sdp, candidates };
    };

    // on: { open, close, packet }
    return class {
        constructor(far, on) {
            this.on = on;
            this.over = false;
            this.pc = new RTCPeerConnection({ iceServers: far ? STUN : [] });
            // Late packets are of no use to a fight: the next one holds the same hands.
            this.channel = this.pc.createDataChannel("fight", { negotiated: true, id: 0, ordered: false, maxRetransmits: 0 });
            this.channel.binaryType = "arraybuffer";
            this.channel.onopen = () => { clearInterval(this.again); if (!this.over) on.open(); };
            this.channel.onclose = () => this.close();
            this.channel.onmessage = event => { if (!this.over && event.data instanceof ArrayBuffer && event.data.byteLength <= 512) on.packet(new Uint8Array(event.data)); };
            this.pc.onconnectionstatechange = () => { if (this.pc.connectionState === "failed" && this.channel.readyState !== "connecting") this.close(); };
        }
        // The same as a code, in the words of a browser: what the service of meet.js passes on.
        description() { return this.pc.localDescription.sdp; }
        static code(kind, sdp) { return encode(kind, sdp); }
        static possible() { return typeof RTCPeerConnection === "function"; }

        async gathered() {
            const pc = this.pc;
            if (pc.iceGatheringState !== "complete") await new Promise(done => {
                pc.addEventListener("icegatheringstatechange", () => { if (pc.iceGatheringState === "complete") done(); });
                setTimeout(done, 5000);
            });
            return pc.localDescription.sdp;
        }
        async invite() {
            await this.pc.setLocalDescription(await this.pc.createOffer());
            return encode("o", await this.gathered());
        }
        async accept(code) {
            const other = decode("o", code);
            await this.pc.setRemoteDescription({ type: "offer", sdp: other.sdp });
            await this.pc.setLocalDescription(await this.pc.createAnswer());
            const answer = encode("a", await this.gathered());
            this.knock(other.candidates);
            return answer;
        }
        async finish(code) {
            const other = decode("a", code);
            if (this.pc.signalingState === "stable") return; // Pressed twice.
            await this.pc.setRemoteDescription({ type: "answer", sdp: other.sdp });
            this.knock(other.candidates);
        }
        // The other one may need minutes to send a code back, and a browser gives up
        // after half a minute. So knock again until somebody opens.
        knock(candidates) {
            const all = () => { for (const candidate of candidates) this.pc.addIceCandidate({ candidate, sdpMid: "0", sdpMLineIndex: 0 }).catch(() => {}); };
            all();
            this.again = setInterval(all, 5000);
        }
        send(bytes) {
            if (this.channel.readyState === "open" && this.channel.bufferedAmount < 20000) try { this.channel.send(bytes); } catch (_) {}
        }
        close() {
            if (this.over) return;
            this.over = true;
            clearInterval(this.again);
            try { this.channel.close(); this.pc.close(); } catch (_) {}
            this.on.close();
        }
    };
})();
