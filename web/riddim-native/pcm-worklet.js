// Device adapter only: receive native PocketOS PCM16 and bridge sample rates.
// No synthesis, sequencer, patch state or musical data in JavaScript.
class PocketOSPCM extends AudioWorkletProcessor {
    constructor() {
        super();
        this.capacity = 4096;
        this.queue = new Int16Array(this.capacity * 2);
        this.read = 0;
        this.count = 0;
        this.fraction = 0;
        this.pending = false;
        this.started = false;
        this.underruns = 0;
        this.ratio = 44100 / sampleRate;
        this.port.onmessage = ({data}) => {
            this.pending = false;
            if (!(data instanceof Int16Array) || (data.length & 1) || data.length > 2048) return;
            const frames = Math.min(data.length / 2, this.capacity - this.count);
            for (let i = 0; i < frames; i++) {
                const end = ((this.read + this.count + i) % this.capacity) * 2;
                this.queue[end] = data[i * 2];
                this.queue[end + 1] = data[i * 2 + 1];
            }
            this.count += frames;
            if (this.count >= 1024) this.started = true;
        };
    }
    process(inputs, outputs) {
        const [l, r] = outputs[0];
        if (!l || !r) return true;
        for (let i = 0; i < l.length; i++) {
            const advance = Math.floor(this.fraction + this.ratio);
            if (!this.started || this.count < Math.max(2, advance + 1)) {
                l[i] = r[i] = 0;
                if (this.started) {
                    this.underruns++;
                    this.started = false;
                }
                continue;
            }
            const a = this.read * 2, b = ((this.read + 1) % this.capacity) * 2;
            l[i] = (this.queue[a] + (this.queue[b] - this.queue[a]) * this.fraction) / 32768;
            r[i] = (this.queue[a+1] + (this.queue[b+1] - this.queue[a+1]) * this.fraction) / 32768;
            this.fraction += this.ratio;
            this.fraction -= advance;
            this.read = (this.read + advance) % this.capacity;
            this.count -= advance;
        }
        if (this.count < 1024 && !this.pending) {
            this.pending = true;
            this.port.postMessage({need:1024, underruns:this.underruns});
        }
        return true;
    }
}
registerProcessor("pocketos-pcm", PocketOSPCM);
