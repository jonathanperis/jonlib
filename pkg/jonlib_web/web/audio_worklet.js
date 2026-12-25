// Stereo ring-buffer AudioWorkletProcessor for streaming Blood Wasm32 mixer output.
const RING_FRAMES = 16384;
const RING_MASK = RING_FRAMES - 1;
const LOW_WATER_FRAMES = 4096;

class JonlibAudioProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.left = new Float32Array(RING_FRAMES);
    this.right = new Float32Array(RING_FRAMES);
    this.readPos = 0;
    this.writePos = 0;
    this.queued = 0;
    this.needPending = false;
    this.stopped = false;
    this.port.onmessage = (ev) => {
      const msg = ev.data;
      if (!msg || typeof msg !== "object") return;
      if (msg.type === "stop") {
        this.readPos = 0;
        this.writePos = 0;
        this.queued = 0;
        this.needPending = false;
        this.stopped = true;
        this.left = null;
        this.right = null;
        this.port.onmessage = null;
        try { this.port.close(); } catch {}
        return;
      }
      if (msg.type === "clear") {
        this.readPos = 0;
        this.writePos = 0;
        this.queued = 0;
        this.needPending = false;
        return;
      }
      if (msg.type === "nack") {
        this.needPending = false;
        return;
      }
      if (msg.type === "push" && !this.stopped && this.left && this.right && msg.left && msg.right) {
        const l = msg.left;
        const r = msg.right;
        const count = Math.min(l.length, r.length, RING_FRAMES - this.queued);
        for (let i = 0; i < count; i++) {
          const idx = (this.writePos + i) & RING_MASK;
          this.left[idx] = l[i];
          this.right[idx] = r[i];
        }
        this.writePos = (this.writePos + count) & RING_MASK;
        this.queued += count;
        this.needPending = false;
        if (msg.ack) this.port.postMessage({ type: "ack", queued: this.queued });
      }
    };
  }

  process(_inputs, outputs) {
    if (this.stopped || !this.left || !this.right) return false;
    const out = outputs[0];
    if (!out || out.length === 0) return true;
    const outL = out[0];
    const outR = out.length > 1 ? out[1] : null;
    const n = outL.length;
    const take = Math.min(n, this.queued);
    for (let i = 0; i < take; i++) {
      const idx = (this.readPos + i) & RING_MASK;
      outL[i] = this.left[idx];
      if (outR) outR[i] = this.right[idx];
    }
    for (let i = take; i < n; i++) {
      outL[i] = 0;
      if (outR) outR[i] = 0;
    }
    this.readPos = (this.readPos + take) & RING_MASK;
    this.queued -= take;
    if (this.queued < LOW_WATER_FRAMES && !this.needPending) {
      this.needPending = true;
      this.port.postMessage({ type: "need", queued: this.queued });
    }
    return true;
  }
}

registerProcessor("jonlib-audio-processor", JonlibAudioProcessor);
