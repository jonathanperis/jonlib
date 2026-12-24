import fs from "node:fs";
import assert from "node:assert/strict";

const wasmPath = process.argv[2] ?? "jonlib_web-dev.wasm";
const bytes = fs.readFileSync(wasmPath);
const mod = new WebAssembly.Module(bytes);
const imports = WebAssembly.Module.imports(mod);
assert.equal(imports.length, 0, `Expected zero Wasm imports, got ${imports.length}`);

const inst = new WebAssembly.Instance(mod, {});
const e = inst.exports;
if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

// 1. Render deterministic 3D+2D+text RGBA8 frame twice and verify exact checksum parity.
const w = 64, h = 48;
const fbBytes = w * h * 4;
const pFb1 = e.blood_alloc(fbBytes, 16) >>> 0;
const pFb2 = e.blood_alloc(fbBytes, 16) >>> 0;
assert.ok(pFb1 && pFb2, "blood_alloc failed");
const sum1 = BigInt.asUintN(64, e.jonlib_web_render_demo_rgba(w, h, 0, pFb1, fbBytes));
const sum2 = BigInt.asUintN(64, e.jonlib_web_render_demo_rgba(w, h, 0, pFb2, fbBytes));
assert.notEqual(sum1, 0n);
assert.equal(sum1, sum2, "Render must be deterministic across runs");
const sumTick1 = BigInt.asUintN(64, e.jonlib_web_render_demo_rgba(w, h, 5, pFb2, fbBytes));
assert.notEqual(sum1, sumTick1, "Rotating 3D cube must change frame checksum");
e.blood_free(pFb1, fbBytes);
e.blood_free(pFb2, fbBytes);

// 2. Mix stereo f32 sine wave.
const floats = 512;
const pcmBytes = floats * 4;
const pPcm = e.blood_alloc(pcmBytes, 16) >>> 0;
assert.ok(pPcm, "blood_alloc failed for PCM");
const frames = BigInt.asUintN(64, e.jonlib_web_mix_sine_stereo(48000, 440.0, pPcm, floats));
assert.equal(frames, 256n);
const pcm = new Float32Array(e.memory.buffer, pPcm, floats);
let peak = 0;
for (let i = 0; i < pcm.length; i++) peak = Math.max(peak, Math.abs(pcm[i]));
assert.ok(peak > 0.2, `Expected peak > 0.2, got ${peak}`);
e.blood_free(pPcm, pcmBytes);

// 3. Measure ASCII text.
const label = Buffer.from("JONLIB");
const pStr = e.blood_alloc(label.length, 4) >>> 0;
new Uint8Array(e.memory.buffer, pStr, label.length).set(label);
assert.equal(e.jonlib_web_measure_ascii(pStr, label.length, 8), 48);
e.blood_free(pStr, label.length);

console.log(`ok: ${wasmPath} (${bytes.length} bytes, 0 imports, fnv1a=${sum1}, peak=${peak.toFixed(3)})`);
