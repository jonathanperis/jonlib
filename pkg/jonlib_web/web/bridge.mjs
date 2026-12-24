// Zero-bundler browser host presenting jonlib_web's Wasm32 RGBA8 framebuffer + WebAudio stereo PCM.
export async function mountJonlibWeb({ wasmUrl, canvas, width = 320, height = 240 }) {
  const res = await fetch(wasmUrl);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const ctx = canvas.getContext("2d");
  const byteLen = width * height * 4;
  let ptr = e.blood_alloc(byteLen, 16) >>> 0;
  if (!ptr) throw new Error("blood_alloc failed for framebuffer");

  let tick = 0;
  let rafId = 0;
  let audioCtx = null;

  function renderFrame() {
    e.jonlib_web_render_demo_rgba(width, height, tick >>> 0, ptr, byteLen);
    const view = new Uint8ClampedArray(e.memory.buffer, ptr, byteLen);
    ctx.putImageData(new ImageData(new Uint8ClampedArray(view), width, height), 0, 0);
    tick = (tick + 1) >>> 0;
    rafId = requestAnimationFrame(renderFrame);
  }

  function playTestTone(freqHz = 440, sampleRate = 48000, frames = 4800) {
    if (!audioCtx) audioCtx = new AudioContext({ sampleRate });
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const pcmPtr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!pcmPtr) throw new Error("blood_alloc failed for PCM buffer");
    e.jonlib_web_mix_sine_stereo(sampleRate, freqHz, pcmPtr, floats);
    const interleaved = new Float32Array(e.memory.buffer, pcmPtr, floats);
    const buf = audioCtx.createBuffer(2, frames, sampleRate);
    const left = buf.getChannelData(0);
    const right = buf.getChannelData(1);
    for (let i = 0; i < frames; i++) {
      left[i] = interleaved[i * 2];
      right[i] = interleaved[i * 2 + 1];
    }
    e.blood_free(pcmPtr, pcmBytes);
    const src = audioCtx.createBufferSource();
    src.buffer = buf;
    src.connect(audioCtx.destination);
    src.start();
  }

  renderFrame();
  return {
    playTestTone,
    dispose() {
      cancelAnimationFrame(rafId);
      if (ptr) {
        e.blood_free(ptr, byteLen);
        ptr = 0;
      }
      if (audioCtx) audioCtx.close();
    },
  };
}
