// Device adapter only. Schedule small buffers from native PCM16.
// Safari supports AudioBufferSource directly; no ScriptProcessor dependency.
(function(root) {
    "use strict";
    const RATE = 44100, BLOCK = 256, FRAMES = BLOCK * 4;
    const AHEAD = .065, MAX_SOURCES = 5;

    class PCMDirect {
        constructor(ctx, bus, pull) {
            this.ctx = ctx;
            this.bus = bus;
            this.pull = pull;
            this.cursor = 0;
            this.sources = new Set();
            this.underruns = 0;
            this.seed = null;
        }
        prime() {
            // Start a one-frame silent buffer inside the real user gesture.
            // No native samples are consumed before the device is running.
            if (this.seed) return;
            const source = this.ctx.createBufferSource();
            source.buffer = this.ctx.createBuffer(2, 1, RATE);
            source.connect(this.bus);
            source.onended = () => {
                source.disconnect();
                if (this.seed === source) this.seed = null;
            };
            this.seed = source;
            source.start();
        }
        pump() {
            if (this.ctx.state !== "running") return;
            const now = this.ctx.currentTime;
            if (this.cursor < now || this.cursor === 0) {
                if (this.cursor !== 0) this.underruns++;
                this.cursor = now + .01;
            }
            // Native sample clock is advanced only for bounded queued audio.
            // Browser resamples the 44.1 kHz PCM to its actual hardware rate.
            while (this.cursor < now + AHEAD && this.sources.size < MAX_SOURCES) {
                const buffer = this.ctx.createBuffer(2, FRAMES, RATE);
                const left = buffer.getChannelData(0), right = buffer.getChannelData(1);
                for (let b = 0; b < FRAMES / BLOCK; b++) {
                    const data = this.pull();
                    for (let i = 0; i < BLOCK; i++) {
                        left[b * BLOCK + i] = data[i * 2] / 32768;
                        right[b * BLOCK + i] = data[i * 2 + 1] / 32768;
                    }
                }
                const source = this.ctx.createBufferSource();
                source.buffer = buffer;
                source.connect(this.bus);
                this.sources.add(source);
                source.onended = () => {
                    this.sources.delete(source);
                    source.disconnect();
                };
                source.start(this.cursor);
                this.cursor += FRAMES / RATE;
            }
        }
        close() {
            const sources = [...this.sources];
            if (this.seed) sources.push(this.seed);
            for (const source of sources) {
                try { source.stop(); } catch (_) {}
                source.disconnect();
            }
            this.sources.clear();
            this.seed = null;
            this.cursor = 0;
        }
    }

    if (typeof module !== "undefined" && module.exports) module.exports = PCMDirect;
    else root.PCMDirect = PCMDirect;
})(globalThis);
