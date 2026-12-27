// Device adapter only. Pull stereo PCM16 from the native PocketOS contract.
// ScriptProcessor fallback for WebKit mobile/embedded viewers.
(function(root) {
    "use strict";
    const RATE = 44100, BLOCK = 256;

    class PCMDirect {
        constructor(rate, pull) {
            this.ratio = RATE / rate;
            this.pull = pull;
            this.block = new Int16Array(BLOCK * 2);
            this.at = BLOCK;
            this.fraction = 0;
            this.aL = this.aR = this.bL = this.bR = 0;
            this.started = false;
        }
        next() {
            if (this.at === BLOCK) {
                this.block.set(this.pull());
                this.at = 0;
            }
            this.aL = this.bL;
            this.aR = this.bR;
            this.bL = this.block[this.at * 2];
            this.bR = this.block[this.at * 2 + 1];
            this.at++;
        }
        render(left, right) {
            if (!this.started) {
                this.next();
                this.next();
                this.started = true;
            }
            for (let i = 0; i < left.length; i++) {
                left[i] = (this.aL + (this.bL - this.aL) * this.fraction) / 32768;
                right[i] = (this.aR + (this.bR - this.aR) * this.fraction) / 32768;
                this.fraction += this.ratio;
                while (this.fraction >= 1) {
                    this.fraction--;
                    this.next();
                }
            }
        }
    }

    if (typeof module !== "undefined" && module.exports) module.exports = PCMDirect;
    else root.PCMDirect = PCMDirect;
})(globalThis);
