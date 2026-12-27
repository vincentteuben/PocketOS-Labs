import "./engine.js";

class RiddimProcessor extends AudioWorkletProcessor {
    constructor() {
        super();
        this.engine = new globalThis.RiddimDSP.Engine(sampleRate,
            step => this.port.postMessage({step}));
        this.port.onmessage = event => this.engine.message(event.data);
    }
    process(inputs, outputs) {
        const out = outputs[0];
        if (out && out.length === 2) this.engine.render(out[0], out[1]);
        return true;
    }
}
registerProcessor("riddim", RiddimProcessor);
