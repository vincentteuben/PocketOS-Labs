// How two players find each other with a short ID: PeerJS, a free public service, passes on
// one message each way. After that they talk directly, and the service is let go.
//
//   the one with the ID:  new HellyardMeeting( on ).host()
//   the other one:        new HellyardMeeting( on ).join( id )
//
// We speak its protocol ourselves, so no library is loaded: an offer and an answer as every
// PeerJS page sends them. What comes in becomes a code of link.js first, which checks it.
"use strict";
const HellyardMeeting = (() => {
    const SERVICE = "wss://0.peerjs.com/peerjs?key=peerjs&version=1.5.4";
    const LETTERS = "23456789ABCDEFGHJKMNPQRSTUVWXYZ"; // None that look like another one.
    const LENGTH = 4, LASTS = 600000, PATIENCE = 90000;
    const draw = count => {
        let text = "";
        while (text.length < count) {
            const [one] = crypto.getRandomValues(new Uint8Array(1));
            if (one < 248) text += LETTERS[one % 31];
        }
        return text;
    };
    const name = id => "hellyard-hy1-" + id;

    // on: { id( text ), offer() -> sdp, answer( sdp ) -> sdp, finish( sdp ), waiting(), over( why ) }
    // `why` is "service", "nobody" or "late".
    return class {
        constructor(on) {
            this.on = on;
            this.token = draw(16);
            this.done = false;
            this.opened = false;
            this.fails = 0;
        }
        static clean(text) { return text.toUpperCase().replace(/[^0-9A-Z]/g, ""); }
        static good(id) { return id.length === LENGTH && [...id].every(c => LETTERS.includes(c)); }

        host() {
            this.hosts = true;
            this.id = draw(LENGTH);
            this.limit = setTimeout(() => this.stop("late"), LASTS);
            this.connect(name(this.id));
        }
        async join(id) {
            this.other = name(id);
            this.limit = setTimeout(() => this.stop("nobody"), PATIENCE);
            this.talk = "dc_" + draw(12).toLowerCase();
            try { this.sdp = await this.on.offer(); }
            catch (error) { console.warn("No offer:", error.message); return this.stop("service"); }
            if (!this.done) this.connect("hellyard-" + draw(20));
        }

        connect(own) {
            this.own = own;
            let socket;
            try { socket = new WebSocket(`${SERVICE}&id=${own}&token=${this.token}`); }
            catch (_) { return this.stop("service"); }
            this.socket = socket;
            socket.onmessage = event => {
                if (this.done || socket !== this.socket || typeof event.data !== "string" || event.data.length > 12000) return;
                let message;
                try { message = JSON.parse(event.data); } catch (_) { return; }
                if (message && typeof message === "object") this.hear(message).catch(error => console.warn("Not understood:", error.message));
            };
            socket.onclose = () => {
                clearInterval(this.beat);
                if (this.done || socket !== this.socket) return;
                // A phone lets go of the line while you are in another app. Come back with the same name.
                if (++this.fails > (this.opened ? 60 : 3)) return this.stop("service");
                this.again = setTimeout(() => this.connect(this.own), this.opened ? 1500 : 700);
            };
        }
        say(type, dst, sdp, connectionId) {
            const payload = { sdp: { type: type.toLowerCase(), sdp }, type: "data", connectionId };
            if (type === "OFFER") Object.assign(payload, { label: connectionId, reliable: false, serialization: "raw" });
            if (this.socket.readyState === 1) this.socket.send(JSON.stringify({ type, dst, payload }));
        }
        async hear({ type, src, payload }) {
            const sdp = payload && payload.sdp && typeof payload.sdp.sdp === "string" ? payload.sdp.sdp : "";
            if (type === "OPEN") {
                this.opened = true, this.fails = 0;
                this.beat = setInterval(() => { if (this.socket.readyState === 1) this.socket.send('{"type":"HEARTBEAT"}'); }, 5000);
                if (this.hosts) this.on.id(this.id);
                else this.say("OFFER", this.other, this.sdp, this.talk);
            } else if (type === "ID-TAKEN") {
                const old = this.socket;
                this.socket = null;
                old.close();
                if (this.hosts) this.id = draw(LENGTH), this.connect(name(this.id));
                else this.stop("service");
            } else if (type === "ERROR") this.stop("service");
            else if (type === "OFFER" && this.hosts && typeof src === "string" && sdp) {
                const answer = await this.on.answer(sdp);
                if (!this.done) this.say("ANSWER", src, answer, String(payload.connectionId).slice(0, 40));
            } else if (type === "ANSWER" && !this.hosts && src === this.other && sdp && !this.answered) {
                this.answered = true;
                clearTimeout(this.limit);
                await this.on.finish(sdp);
            } else if (type === "EXPIRE" && !this.hosts && !this.answered) {
                // Nobody with that ID right now: a typing error, or he is in another app for a moment.
                this.on.waiting();
                clearTimeout(this.again);
                this.again = setTimeout(() => { if (!this.done) this.say("OFFER", this.other, this.sdp, this.talk); }, 2500);
            }
        }
        // `why` only when the player has to know.
        stop(why) {
            if (this.done) return;
            this.done = true;
            clearTimeout(this.limit), clearTimeout(this.again), clearInterval(this.beat);
            const socket = this.socket;
            this.socket = null;
            try { if (socket) socket.close(); } catch (_) {}
            if (why) this.on.over(why);
        }
    };
})();
