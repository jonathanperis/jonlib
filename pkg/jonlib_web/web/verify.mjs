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

// 4. Verify WebGPU / WebGL2 command-stream export + 400B PBR uniform block.
assert.equal(e.jonlib_web_pack_uniforms_3d_size() >>> 0, 400);
const maxV3 = 4096, maxI3 = 8192, maxC3 = 64;
const maxV2 = 4096, maxI2 = 8192, maxC2 = 64;
const texBytes = 16 * 16 * 4;
const pV3 = e.blood_alloc(maxV3 * 36, 16) >>> 0;
const pI3 = e.blood_alloc(maxI3 * 4, 16) >>> 0;
const pC3 = e.blood_alloc(maxC3 * 16, 16) >>> 0;
const pU3 = e.blood_alloc(400, 16) >>> 0;
const pV2 = e.blood_alloc(maxV2 * 20, 16) >>> 0;
const pI2 = e.blood_alloc(maxI2 * 4, 16) >>> 0;
const pC2 = e.blood_alloc(maxC2 * 16, 16) >>> 0;
const pTex = e.blood_alloc(texBytes, 16) >>> 0;
const pDesc = e.blood_alloc(48, 16) >>> 0;
assert.ok(pV3 && pI3 && pC3 && pU3 && pV2 && pI2 && pC2 && pTex && pDesc);
const okGpu = e.jonlib_web_build_gpu_scene(320, 240, 7, pV3, maxV3, pI3, maxI3, pC3, maxC3, pU3, pV2, maxV2, pI2, maxI2, pC2, maxC2, pTex, texBytes, pDesc);
assert.equal(okGpu >>> 0, 1);
const desc = new Uint32Array(e.memory.buffer, pDesc, 12);
const [v2Count, i2Count, c2Count, v3Count, i3Count, c3Count, texW, texH] = desc;
assert.ok(v3Count > 100 && i3Count > 100 && c3Count === 3);
assert.ok(v2Count > 16 && i2Count > 16 && c2Count >= 2);
assert.equal(texW, 16);
assert.equal(texH, 16);
const u3 = new Float32Array(e.memory.buffer, pU3, 100);
assert.equal(u3[39], 1.0); // l0 Directional
assert.equal(u3[55], 2.0); // l1 Point
assert.equal(u3[71], 3.0); // l2 Spot
e.blood_free(pV3, maxV3 * 36);
e.blood_free(pI3, maxI3 * 4);
e.blood_free(pC3, maxC3 * 16);
e.blood_free(pU3, 400);
e.blood_free(pV2, maxV2 * 20);
e.blood_free(pI2, maxI2 * 4);
e.blood_free(pC2, maxC2 * 16);
e.blood_free(pTex, texBytes);
e.blood_free(pDesc, 48);

console.log(`ok: ${wasmPath} (${bytes.length} bytes, 0 imports, fnv1a=${sum1}, peak=${peak.toFixed(3)}, gpu=${v3Count}v3/${i3Count}i3/${c3Count}c3/${v2Count}v2/${c2Count}c2)`);
