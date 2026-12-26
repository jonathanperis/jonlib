// Zero-dependency Node verifier for freestanding zero-import fletch_web & nebula_drift_web Wasm32 builds.
import fs from "node:fs";
import assert from "node:assert/strict";
import { allocM15Scratch, freeM15Scratch, readM15MeshDescs, readM15Ext3D, readM15Shader3DDescs, readM15Shader3DDraws, createWebHostHelpers, createAudioStreamer, attachWebInputListeners, WEB_INPUT_PACKET_EX_BYTES } from "./bridge.mjs";

const args = process.argv.slice(2);
if (args.length < 1) {
  console.error("usage: node verify.mjs <fletch_web.wasm> [--nebula <nebula_drift_web.wasm>] [--terra <terra_bot_web.wasm>]");
  process.exit(2);
}

let nebulaPath = null;
let terraPath = null;
const wasmPath = args[0];
for (let i = 1; i < args.length; i++) {
  if (args[i] === "--nebula" && args[i + 1]) nebulaPath = args[++i];
  else if (args[i] === "--terra" && args[i + 1]) terraPath = args[++i];
}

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
const sum1 = BigInt.asUintN(64, e.fletch_web_render_demo_rgba(w, h, 0, pFb1, fbBytes));
const sum2 = BigInt.asUintN(64, e.fletch_web_render_demo_rgba(w, h, 0, pFb2, fbBytes));
assert.notEqual(sum1, 0n);
assert.equal(sum1, sum2, "Render must be deterministic across runs");
const sumTick1 = BigInt.asUintN(64, e.fletch_web_render_demo_rgba(w, h, 5, pFb2, fbBytes));
assert.notEqual(sum1, sumTick1, "Rotating 3D cube must change frame checksum");
e.blood_free(pFb1, fbBytes);
e.blood_free(pFb2, fbBytes);

// 2. Mix stereo f32 sine wave (plus phase-continuous variant).
const floats = 512;
const pcmBytes = floats * 4;
const pPcm = e.blood_alloc(pcmBytes, 16) >>> 0;
assert.ok(pPcm, "blood_alloc failed for PCM");
const frames = BigInt.asUintN(64, e.fletch_web_mix_sine_stereo(48000, 440.0, pPcm, floats));
assert.equal(frames, 256n);
const pcm = new Float32Array(e.memory.buffer, pPcm, floats);
let peak = 0;
for (let i = 0; i < pcm.length; i++) peak = Math.max(peak, Math.abs(pcm[i]));
assert.ok(peak > 0.2, `Expected peak > 0.2, got ${peak}`);
const ph1 = e.fletch_web_mix_sine_stereo_phase(48000, 440.0, 0.0, pPcm, floats);
const endSample = new Float32Array(e.memory.buffer, pPcm, floats)[floats - 2];
const ph2 = e.fletch_web_mix_sine_stereo_phase(48000, 440.0, ph1, pPcm, floats);
const nextSample = new Float32Array(e.memory.buffer, pPcm, floats)[0];
const expectedStep = Math.sin((256 * 2 * Math.PI * 440.0) / 48000.0) * 0.3535534;
assert.ok(Math.abs(nextSample - expectedStep) < 1e-4, `phase discontinuity: got ${nextSample}, expected ${expectedStep}`);
assert.ok(Math.abs(nextSample - endSample) < 0.03, `jump across chunk boundary: ${endSample} -> ${nextSample}`);
assert.ok(Number.isFinite(ph2) && ph2 >= 0 && ph2 < 6.2831854);
e.blood_free(pPcm, pcmBytes);

// 3. Measure ASCII text.
const label = Buffer.from("FLETCH\nWEBGPU!", "utf8");
const pStr = e.blood_alloc(label.length, 4) >>> 0;
new Uint8Array(e.memory.buffer, pStr, label.length).set(label);
assert.equal(e.fletch_web_measure_ascii(pStr, label.length, 8), 56);
e.blood_free(pStr, label.length);

// 4. Verify WebGPU / WebGL2 command-stream export + 400B PBR uniform block.
assert.equal(e.fletch_web_pack_uniforms_3d_size() >>> 0, 400);
const maxV3 = 4096, maxI3 = 8192, maxC3 = 64;
const maxV2 = 4096, maxI2 = 8192, maxC2 = 64;
const texBytes = 16 * 16 * 4;
const must = (n) => {
  const p = e.blood_alloc(n, 16) >>> 0;
  assert.ok(p, `blood_alloc(${n}) failed`);
  return { p, n };
};
const v3 = must(maxV3 * 36), i3 = must(maxI3 * 4), c3 = must(maxC3 * 16), u3 = must(400);
const v2 = must(maxV2 * 20), i2 = must(maxI2 * 4), c2 = must(maxC2 * 16), tex = must(texBytes), desc = must(48);
const okGpu = e.fletch_web_build_gpu_scene(320, 240, 7, v3.p, maxV3, i3.p, maxI3, c3.p, maxC3, u3.p, v2.p, maxV2, i2.p, maxI2, c2.p, maxC2, tex.p, texBytes, desc.p);
assert.equal(okGpu >>> 0, 1);
const d = new Uint32Array(e.memory.buffer, desc.p, 12);
const [v2Count, i2Count, c2Count, v3Count, i3Count, c3Count, texW, texH] = d;
assert.ok(v3Count > 100 && i3Count > 100 && c3Count === 3);
assert.ok(v2Count > 16 && i2Count > 16 && c2Count >= 2);
assert.equal(texW, 16);
assert.equal(texH, 16);
const uf = new Float32Array(e.memory.buffer, u3.p, 100);
assert.equal(uf[39], 1.0); // l0 Directional
assert.equal(uf[55], 2.0); // l1 Point
assert.equal(uf[71], 3.0); // l2 Spot
for (const b of [v3, i3, c3, u3, v2, i2, c2, tex, desc]) e.blood_free(b.p, b.n);

// 5. Verify M15 extended GPU scene export (shadows, skybox/IBL, instancing, GPU RT, PostFX Bloom).
const mv3 = must(8192 * 36), mi3 = must(24576 * 4), md3 = must(64 * 16), mu3 = must(32 * 400);
const mv2 = must(4096 * 20), mi2 = must(8192 * 4), md2 = must(64 * 16), mtd = must(16 * 16), mtp = must(65536), mhdr = must(64);
const msd3 = must(32 * 32), md3x = must(32 * 32), minst = must(64 * 80), md2x = must(128 * 32);
const mrtd = must(8 * 32), mpfx = must(16 * 64), menv = must(144), msky = must(80), mehdr = must(64);
const okM15 = e.fletch_web_build_m15_scene(
  640, 480, 0,
  mv3.p, 8192, mi3.p, 24576, md3.p, 64, mu3.p, 32,
  mv2.p, 4096, mi2.p, 8192, md2.p, 64, mtd.p, 16, mtp.p, 65536, mhdr.p,
  msd3.p, 32, md3x.p, 32, minst.p, 64, md2x.p, 128, mrtd.p, 8, mpfx.p, 16,
  menv.p, msky.p, mehdr.p,
) >>> 0;
assert.equal(okM15, 1, "fletch_web_build_m15_scene failed");
const eh = new Uint32Array(e.memory.buffer, mehdr.p, 16);
const [sd3C, d3xC, instC, d2xC, rtC, pfxC, hasSky, hasSh, shSize] = eh;
assert.ok(sd3C >= 2, `expected shadow_d3 >= 2, got ${sd3C}`);
assert.ok(d3xC >= 3, `expected d3_ex >= 3, got ${d3xC}`);
assert.equal(instC, 8, `expected inst == 8, got ${instC}`);
assert.equal(rtC, 1, `expected rt == 1, got ${rtC}`);
assert.equal(pfxC, 1, `expected postfx == 1, got ${pfxC}`);
assert.equal(hasSky, 1, `expected has_skybox == 1, got ${hasSky}`);
assert.equal(hasSh, 1, `expected has_shadow == 1, got ${hasSh}`);
assert.equal(shSize, 512, `expected shadow_map_size == 512, got ${shSize}`);
const pfx0 = new Uint32Array(e.memory.buffer, mpfx.p, 4);
assert.equal(pfx0[0], 1, `expected PostFxKind.Bloom (1), got ${pfx0[0]}`);
assert.ok(pfx0[1] !== 0, "expected non-zero PostFX source RT texture slot");
const mh = new Uint32Array(e.memory.buffer, mhdr.p, 16);
assert.ok(mh[7] >= 4, `expected texCount >= 4, got ${mh[7]}`);
const md3xu = new Uint32Array(e.memory.buffer, md3x.p, d3xC * 8);
const mu3f = new Float32Array(e.memory.buffer, mu3.p, 32 * 100);
let foundPbr = false, foundReset = false;
for (let i = 0; i < d3xC; i++) {
  const ui = md3xu[i * 8 + 2];
  const flags = md3xu[i * 8 + 7];
  const pbrMask = flags & 0x3FFFFFFF;
  const ub = ui * 100;
  if (pbrMask !== 0) {
    const ns = pbrMask & 1023, ms = (pbrMask >>> 10) & 1023, es = (pbrMask >>> 20) & 1023;
    assert.ok(ns !== 0 && ms !== 0 && es !== 0, `expected all 3 10-bit PBR slots, got ${ns}/${ms}/${es}`);
    assert.equal(mu3f[ub + 19], 15.0, `expected camera_pos.w == 15.0 (1|2|4|8), got ${mu3f[ub + 19]}`);
    assert.ok(Math.abs(mu3f[ub + 35] - 0.9) < 0.001, `expected mat_emissive.w == 0.9, got ${mu3f[ub + 35]}`);
    assert.ok(Math.abs(mu3f[ub + 98] - 0.8) < 0.001, `expected l3_cone.z == 0.8, got ${mu3f[ub + 98]}`);
    foundPbr = true;
  } else {
    assert.equal(mu3f[ub + 19], 0.0, `expected non-PBR draw camera_pos.w == 0.0, got ${mu3f[ub + 19]}`);
    foundReset = true;
  }
}
assert.ok(foundPbr && foundReset, `expected both PBR and reset draws (foundPbr=${foundPbr}, foundReset=${foundReset})`);
const md2xu = new Uint32Array(e.memory.buffer, md2x.p, d2xC * 8);
let hasAdd = false, hasMul = false, hasSc = false;
for (let i = 0; i < d2xC; i++) {
  const fl = md2xu[i * 8 + 3];
  const bm = (fl >>> 3) & 3;
  if (bm === 1) hasAdd = true;
  if (bm === 2) hasMul = true;
  if ((fl & 32) !== 0) hasSc = true;
}
assert.ok(hasAdd && hasMul && hasSc, `expected Additive/Multiply/Scissor in d2_ex (${hasAdd}/${hasMul}/${hasSc})`);
for (const b of [mv3, mi3, md3, mu3, mv2, mi2, md2, mtd, mtp, mhdr, msd3, md3x, minst, md2x, mrtd, mpfx, menv, msky, mehdr]) e.blood_free(b.p, b.n);

// 6. Verify retained GpuMeshId Wasm32 export (dirty -> clean), readM15MeshDescs, and createWebHostHelpers.
{
  const gv3 = must(256 * 36), gi3 = must(512 * 4), gd3 = must(32 * 16), gu3 = must(16 * 400);
  const gv2 = must(2048 * 20), gi2 = must(4096 * 4), gd2 = must(32 * 16), gtd = must(8 * 16), gtp = must(4096), ghdr = must(64);
  const gsd3 = must(16 * 32), gd3x = must(16 * 32), ginst = must(16 * 80), gd2x = must(64 * 32);
  const grtd = must(4 * 32), gpfx = must(4 * 64), genv = must(144), gsky = must(80), gehdr = must(64);
  const gmd = must(8 * 32), gmv = must(512 * 36), gmi = must(1024 * 4), gmc = must(4 * 4);
  const runGm = (cleanFlag) => e.fletch_web_build_gpumesh_frame(
    320, 240, 1, cleanFlag,
    gv3.p, 256, gi3.p, 512, gd3.p, 32, gu3.p, 16,
    gv2.p, 2048, gi2.p, 4096, gd2.p, 32, gtd.p, 8, gtp.p, 4096, ghdr.p,
    gsd3.p, 16, gd3x.p, 16, ginst.p, 16, gd2x.p, 64, grtd.p, 4, gpfx.p, 4,
    genv.p, gsky.p, gehdr.p,
    gmd.p, 8, gmv.p, 512, gmi.p, 1024, gmc.p, 4,
  ) >>> 0;
  assert.equal(runGm(0), 1, "fletch_web_build_gpumesh_frame(0) failed");
  const gh = new Uint32Array(e.memory.buffer, ghdr.p, 16);
  const geh = new Uint32Array(e.memory.buffer, gehdr.p, 16);
  const mc0 = new Uint32Array(e.memory.buffer, gmc.p, 4);
  assert.equal(gh[0], 0, `expected v3_count == 0 in retained mode, got ${gh[0]}`);
  assert.equal(gh[1], 0, `expected i3_count == 0 in retained mode, got ${gh[1]}`);
  assert.equal(geh[0], 1, `expected 1 retained shadow draw, got ${geh[0]}`);
  assert.equal(geh[1], 2, `expected 2 retained color draws, got ${geh[1]}`);
  assert.equal(mc0[0], 2, `expected 2 mesh descriptors, got ${mc0[0]}`);
  assert.ok(mc0[1] > 0 && mc0[2] > 0, `expected dirty geometry counts, got ${mc0[1]}/${mc0[2]}`);
  const d0 = readM15MeshDescs(e.memory, gmd.p, mc0[0]);
  assert.equal(d0.length, 2);
  assert.ok(d0[0].flags === 3 && d0[0].vertCount > 0 && d0[0].idxCount > 0);
  const d3xGm = new Uint32Array(e.memory.buffer, gd3x.p, geh[1] * 8);
  assert.ok((d3xGm[6] >>> 16) > 0 && (d3xGm[14] >>> 16) > 0, "expected packed meshSlot in target_rt upper 16 bits");
  assert.equal(runGm(1), 1, "fletch_web_build_gpumesh_frame(1) failed");
  const mc1 = new Uint32Array(e.memory.buffer, gmc.p, 4);
  assert.equal(mc1[0], 2);
  assert.equal(mc1[1], 0, `expected 0 dirty verts on clean export, got ${mc1[1]}`);
  assert.equal(mc1[2], 0, `expected 0 dirty indices on clean export, got ${mc1[2]}`);
  const d1 = readM15MeshDescs(e.memory, gmd.p, mc1[0]);
  assert.ok(d1[0].flags === 2 && d1[0].vertCount === 0 && d1[0].idxCount === 0);
  for (const b of [gv3, gi3, gd3, gu3, gv2, gi2, gd2, gtd, gtp, ghdr, gsd3, gd3x, ginst, gd2x, grtd, gpfx, genv, gsky, gehdr, gmd, gmv, gmi, gmc]) e.blood_free(b.p, b.n);

  const helpers = createWebHostHelpers();
  assert.equal(helpers.storageGet("k"), null);
  assert.equal(helpers.storageSet("k", "v"), false, "storageSet must return false when localStorage is absent");
  assert.equal(helpers.storageRemove("k"), false, "storageRemove must return false when localStorage is absent");
  assert.equal(helpers.downloadBlob("a.bin", new Uint8Array([1, 2, 3])), false, "downloadBlob must return false when document is absent");
  assert.equal(helpers.openUrl("javascript:alert(1)"), false, "openUrl must reject javascript: scheme");
  assert.equal(helpers.openUrl("file:///etc/passwd"), false, "openUrl must reject file: scheme");
  assert.equal(helpers.openUrl("https://example.com/\nbad"), false, "openUrl must reject control chars");
  assert.equal(helpers.openUrl("https://example.com/"), false, "openUrl returns false cleanly when window.open absent");
  const detachDrop = helpers.attachFileDrop(null, () => {});
  assert.equal(typeof detachDrop, "function", "attachFileDrop must return detach closure");
  detachDrop();
  const fakeListeners = {};
  let droppedFiles = null;
  const fakeEl = {
    addEventListener(name, fn) { fakeListeners[name] = fn; },
    removeEventListener(name, fn) { if (fakeListeners[name] === fn) delete fakeListeners[name]; },
  };
  const detachReal = helpers.attachFileDrop(fakeEl, (files) => { droppedFiles = files; });
  fakeListeners.dragover({ preventDefault() {}, dataTransfer: {} });
  fakeListeners.drop({ preventDefault() {}, dataTransfer: { files: [{ name: "scene.glb" }] } });
  assert.equal(droppedFiles?.length, 1, "attachFileDrop must deliver dropped files");
  assert.equal(droppedFiles[0].name, "scene.glb");
  detachReal();
  assert.equal(fakeListeners.drop, undefined, "attachFileDrop detach must remove listener");
}

// 7. Verify linear HDR RGBA16F + readable Depth32F + diorama PostFX (AgX, Dual-Kawase, TiltShift, SSAO, Mist).
{
  const hv3 = must(2048 * 36), hi3 = must(4096 * 4), hd3 = must(32 * 16), hu3 = must(32 * 400);
  const hv2 = must(2048 * 20), hi2 = must(4096 * 4), hd2 = must(32 * 16), htd = must(8 * 16), htp = must(4096), hhdr = must(64);
  const hsd3 = must(32 * 32), hd3x = must(32 * 32), hinst = must(16 * 80), hd2x = must(64 * 32);
  const hrtd = must(8 * 32), hpfx = must(16 * 64), henv = must(144), hsky = must(80), hehdr = must(64);
  const okHdr = e.fletch_web_build_hdr_diorama_frame(
    320, 240, 2,
    hv3.p, 2048, hi3.p, 4096, hd3.p, 32, hu3.p, 32,
    hv2.p, 2048, hi2.p, 4096, hd2.p, 32, htd.p, 8, htp.p, 4096, hhdr.p,
    hsd3.p, 32, hd3x.p, 32, hinst.p, 16, hd2x.p, 64, hrtd.p, 8, hpfx.p, 16,
    henv.p, hsky.p, hehdr.p,
  ) >>> 0;
  assert.equal(okHdr, 1, "fletch_web_build_hdr_diorama_frame failed");
  const hh = new Uint32Array(e.memory.buffer, hhdr.p, 16);
  const heh = new Uint32Array(e.memory.buffer, hehdr.p, 16);
  assert.equal(heh[4], 6, `expected 6 HDR RTs, got ${heh[4]}`);
  assert.equal(heh[5], 7, `expected 7 diorama PostFX cmds, got ${heh[5]}`);
  const rtdU = new Uint32Array(e.memory.buffer, hrtd.p, heh[4] * 8);
  for (let i = 0; i < heh[4]; i++) {
    const pad1 = rtdU[i * 8 + 7];
    assert.ok((pad1 & 0x10000) !== 0, `expected HDR flag on RT ${i}`);
    assert.ok((pad1 & 0xFFFF) > 0, `expected depthTexSlot > 0 on RT ${i}`);
  }
  const u3F = new Float32Array(e.memory.buffer, hu3.p, hh[3] * 100);
  assert.ok(hh[3] >= 1 && u3F[99] === 1.0, `expected u3[0].l3_cone[3] == 1.0 on HDR RT, got ${u3F[99]}`);
  const pfxU = new Uint32Array(e.memory.buffer, hpfx.p, heh[5] * 16);
  const seenKinds = new Set();
  for (let i = 0; i < heh[5]; i++) seenKinds.add(pfxU[i * 16]);
  for (const k of [7, 8, 9, 10, 11, 12]) {
    assert.ok(seenKinds.has(k), `expected diorama PostFX kind ${k} in [${Array.from(seenKinds).join(",")}]`);
  }
  for (const b of [hv3, hi3, hd3, hu3, hv2, hi2, hd2, htd, htp, hhdr, hsd3, hd3x, hinst, hd2x, hrtd, hpfx, henv, hsky, hehdr]) e.blood_free(b.p, b.n);
}

// 8. Verify M57 diorama export (GGX/clearcoat/wrap-SSS, fog, 2-cascade CSM/PCSS, >4 lights, custom 3D WGSL shaders).
{
  const dv3 = must(4096 * 36), di3 = must(12288 * 4), dd3 = must(32 * 16), du3 = must(32 * 400);
  const dv2 = must(2048 * 20), di2 = must(4096 * 4), dd2 = must(32 * 16), dtd = must(8 * 16), dtp = must(4096), dhdr = must(64);
  const dsd3 = must(32 * 32), dd3x = must(32 * 32), dinst = must(16 * 80), dd2x = must(64 * 32);
  const drtd = must(8 * 32), dpfx = must(16 * 64), denv = must(144), dsky = must(80), dehdr = must(64);
  const dext3 = must(944), dcdesc = must(8 * 40), dcdraw = must(8 * 1552), dcsrc = must(131072);
  const okM57 = e.fletch_web_build_m57_diorama_frame(
    320, 240, 8,
    dv3.p, 4096, di3.p, 12288, dd3.p, 32, du3.p, 32,
    dv2.p, 2048, di2.p, 4096, dd2.p, 32, dtd.p, 8, dtp.p, 4096, dhdr.p,
    dsd3.p, 32, dd3x.p, 32, dinst.p, 16, dd2x.p, 64, drtd.p, 8, dpfx.p, 16,
    denv.p, dsky.p, dehdr.p,
    dext3.p, dcdesc.p, 8, dcdraw.p, 8, dcsrc.p, 131072,
  ) >>> 0;
  assert.equal(okM57, 1, "fletch_web_build_m57_diorama_frame failed");
  const meh = new Uint32Array(e.memory.buffer, dehdr.p, 16);
  assert.ok((meh[9] & 1) !== 0, `expected hasExt3d bit set in pad0=${meh[9]}`);
  assert.ok((meh[9] & 2) !== 0, `expected csmEnabled bit set in pad0=${meh[9]}`);
  assert.ok(meh[10] >= 2, `expected c3dDescCount >= 2, got ${meh[10]}`);
  assert.ok(meh[11] >= 2, `expected c3dDrawCount >= 2, got ${meh[11]}`);
  assert.ok(meh[12] > 500, `expected c3dSrcBytes > 500, got ${meh[12]}`);
  const extBytes = readM15Ext3D(e.memory, dext3.p);
  const extF = new Float32Array(extBytes.buffer, extBytes.byteOffset, 236);
  assert.ok(extF[0] > 0.5 && extF[1] > 0.5 && extF[3] > 0.1, `expected GGX/clearcoat/SSS active: ${extF[0]},${extF[1]},${extF[3]}`);
  assert.ok(extF[11] > 0.5, `expected fog mode active: ${extF[11]}`);
  assert.ok(extF[36] > 0.5 && extF[38] > 0.5, `expected CSM+PCSS active: ${extF[36]},${extF[38]}`);
  assert.equal(extF[40], 8, `expected 8 extra lights, got ${extF[40]}`);
  const descs = readM15Shader3DDescs(e.memory, dcdesc.p, meh[10]);
  const draws = readM15Shader3DDraws(e.memory, dcdraw.p, meh[11]);
  assert.equal(descs.length, meh[10]);
  assert.equal(draws.byteLength, meh[11] * 1552);
  assert.ok(descs[0].wgslLen > 100 && descs[0].vsLen > 100 && descs[0].fsLen > 100);
  for (const b of [dv3, di3, dd3, du3, dv2, di2, dd2, dtd, dtp, dhdr, dsd3, dd3x, dinst, dd2x, drtd, dpfx, denv, dsky, dehdr, dext3, dcdesc, dcdraw, dcsrc]) e.blood_free(b.p, b.n);
}

console.log(`ok: ${wasmPath} (${bytes.length} bytes, 0 imports, fnv1a=${sum1}, peak=${peak.toFixed(3)}, gpu=${v3Count}v3/${i3Count}i3/${c3Count}c3/${v2Count}v2/${c2Count}c2, m15=${sd3C}sh/${d3xC}d3/${instC}inst/${d2xC}d2/${rtC}rt/${pfxC}pfx, gpumesh=ok, hdr_diorama=ok, m57_diorama=ok, helpers=ok)`);

if (nebulaPath) {
  const nb = fs.readFileSync(nebulaPath);
  const nmod = new WebAssembly.Module(nb);
  const nimp = WebAssembly.Module.imports(nmod);
  assert.equal(nimp.length, 0, `expected 0 Wasm imports in nebula_drift_web, got ${JSON.stringify(nimp)}`);
  const ninst = new WebAssembly.Instance(nmod, {});
  const ne = ninst.exports;
  if (typeof ne.__wasm_call_ctors === "function") ne.__wasm_call_ctors();
  const nm = (n) => {
    const p = ne.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `nebula blood_alloc(${n}) failed`);
    return { p, n };
  };
  const stBytes = ne.nebula_web_state_bytes() >>> 0;
  const st = nm(stBytes), inp = nm(32);
  ne.nebula_web_init(42, st.p);
  const nv3 = nm(8192 * 36), ni3 = nm(24576 * 4), nd3 = nm(64 * 16), nu3 = nm(64 * 400);
  const nv2 = nm(8192 * 20), ni2 = nm(24576 * 4), nd2 = nm(128 * 16), ntd = nm(32 * 16), ntp = nm(262144), nhdr = nm(64);
  const nsd3 = nm(32 * 32), nd3x = nm(64 * 32), ninstb = nm(64 * 80), nd2x = nm(128 * 32);
  const nrtd = nm(8 * 32), npfx = nm(16 * 64), nenv = nm(144), nsky = nm(80), nehdr = nm(64);
  const okN = ne.nebula_web_frame(
    st.p, inp.p, 0.016, 320, 240,
    nv3.p, 8192, ni3.p, 24576, nd3.p, 64, nu3.p, 64,
    nv2.p, 8192, ni2.p, 24576, nd2.p, 128, ntd.p, 32, ntp.p, 262144, nhdr.p,
    nsd3.p, 32, nd3x.p, 64, ninstb.p, 64, nd2x.p, 128, nrtd.p, 8, npfx.p, 16,
    nenv.p, nsky.p, nehdr.p,
  ) >>> 0;
  assert.equal(okN, 1, `nebula_web_frame failed: ${okN}`);
  const hu = new Uint32Array(ne.memory.buffer, nhdr.p, 16);
  const ehu = new Uint32Array(ne.memory.buffer, nehdr.p, 16);
  const [nv3C, , nd3C, nu3C, nv2C, , nd2C, ntexC, ntexBytesC] = hu;
  assert.ok(nv3C > 0 && nd3C >= 3 && nu3C >= 3 && nv2C > 0 && nd2C >= 2, `unexpected nebula_web_frame hdr: ${Array.from(hu).join(",")}`);
  assert.equal(ntexC, 2, `expected exactly 2 CPU texture uploads (bg_tex + canyon_tex, no CPU pip_rt), got ${ntexC}`);
  assert.equal(ntexBytesC, 53248, `expected exactly 53248 uploaded texture bytes (128x96x4 + 32x32x4), got ${ntexBytesC}`);
  const [, d3xCount, , d2xCount, rtCount] = ehu;
  assert.equal(rtCount, 1, `expected 1 GPU RenderTexture (pip_rt), got ${rtCount}`);
  assert.ok(d3xCount >= 4 && d2xCount >= 3, `expected d3x >= 4 && d2x >= 3, got ${d3xCount}/${d2xCount}`);
  const rt0 = new Uint32Array(ne.memory.buffer, nrtd.p, 8);
  assert.equal(rt0[0], 1, `expected pip_rt rtSlot == 1, got ${rt0[0]}`);
  assert.ok(rt0[1] !== 0 && rt0[2] === 48 && rt0[3] === 36, `unexpected pip_rt desc: ${Array.from(rt0).join(",")}`);
  assert.ok(rt0[6] >= 1, `expected pip_rt passOrder (pad0) >= 1, got ${rt0[6]}`);
  const nd2xu = new Uint32Array(ne.memory.buffer, nd2x.p, d2xCount * 8);
  let hasRtDraw = false, hasPipOverlay = false;
  for (let i = 0; i < d2xCount; i++) {
    const slot = nd2xu[i * 8 + 2];
    const flags = nd2xu[i * 8 + 3];
    const targetRt = (flags >>> 8) & 255;
    if (targetRt === 1) hasRtDraw = true;
    if (targetRt === 0 && (flags & 1) !== 0 && slot === rt0[1]) hasPipOverlay = true;
  }
  assert.ok(hasRtDraw, "expected at least one d2_ex draw targeting GPU pip_rt (targetRt == 1)");
  assert.ok(hasPipOverlay, `expected main-screen overlay d2_ex draw binding pip_rt texSlot ${rt0[1]}`);
  const apcm = nm(256 * 2 * 4);
  const amixed = ne.nebula_web_mix_audio(st.p, 48000, apcm.p, 256 * 2) >>> 0;
  assert.equal(amixed, 256, `expected 256 nebula audio frames, got ${amixed}`);
  const af = new Float32Array(ne.memory.buffer, apcm.p, 256 * 2);
  let apeak = 0;
  for (let i = 0; i < af.length; i++) apeak = Math.max(apeak, Math.abs(af[i]));
  assert.ok(apeak > 0.01, `nebula audio peak too low: ${apeak}`);
  // Edge case: tiny sample_rate (< 4) and max u32 audio_phase must never trap or emit NaN/Inf.
  new Uint32Array(ne.memory.buffer, st.p, 16)[15] = 0xFFFFFFFF;
  const edgeMixed = ne.nebula_web_mix_audio(st.p, 1, apcm.p, 256 * 2) >>> 0;
  assert.equal(edgeMixed, 256, `expected 256 frames for edge nebula audio, got ${edgeMixed}`);
  const afEdge = new Float32Array(ne.memory.buffer, apcm.p, 256 * 2);
  for (let i = 0; i < afEdge.length; i++) assert.ok(Number.isFinite(afEdge[i]), `non-finite nebula audio at ${i}`);
  const wrappedPhase = new Uint32Array(ne.memory.buffer, st.p, 16)[15];
  assert.ok(wrappedPhase < 32000, `expected wrapped audio_phase < 32000, got ${wrappedPhase}`);
  // Multi-frame stability check (30 frames): Wasm memory & slot counts must stay bounded (A50).
  const memBytesAfter1 = ne.memory.buffer.byteLength;
  for (let fi = 0; fi < 30; fi++) {
    const okF = ne.nebula_web_frame(
      st.p, inp.p, 0.016, 320, 240,
      nv3.p, 8192, ni3.p, 24576, nd3.p, 64, nu3.p, 64,
      nv2.p, 8192, ni2.p, 24576, nd2.p, 128, ntd.p, 32, ntp.p, 262144, nhdr.p,
      nsd3.p, 32, nd3x.p, 64, ninstb.p, 64, nd2x.p, 128, nrtd.p, 8, npfx.p, 16,
      nenv.p, nsky.p, nehdr.p,
    ) >>> 0;
    assert.equal(okF, 1, `nebula_web_frame stability iter ${fi} failed`);
    const fh = new Uint32Array(ne.memory.buffer, nhdr.p, 16);
    const feh = new Uint32Array(ne.memory.buffer, nehdr.p, 16);
    assert.equal(fh[7], 2, `iter ${fi}: expected 2 uploaded textures, got ${fh[7]}`);
    assert.equal(feh[4], 1, `iter ${fi}: expected 1 RT, got ${feh[4]}`);
  }
  const memBytesAfter31 = ne.memory.buffer.byteLength;
  assert.equal(memBytesAfter31, memBytesAfter1, `Wasm memory grew across 30 frames: ${memBytesAfter1} -> ${memBytesAfter31}`);
  for (const b of [st, inp, nv3, ni3, nd3, nu3, nv2, ni2, nd2, ntd, ntp, nhdr, nsd3, nd3x, ninstb, nd2x, nrtd, npfx, nenv, nsky, nehdr, apcm]) ne.blood_free(b.p, b.n);
  console.log(`ok: ${nebulaPath} (${nb.length} bytes, 0 imports, st=${stBytes}B, gpu=${nv3C}v3/${nd3C}d3/${nu3C}u3/${nv2C}v2/${nd2C}d2/${ntexC}tex/${rtCount}rt/${d3xCount}d3x/${d2xCount}d2x, audio_peak=${apeak.toFixed(3)}, stable30=ok)`);
}

if (terraPath) {
  const tb = fs.readFileSync(terraPath);
  const tmod = new WebAssembly.Module(tb);
  const timp = WebAssembly.Module.imports(tmod);
  assert.equal(timp.length, 0, `expected 0 Wasm imports in terra_bot_web, got ${JSON.stringify(timp)}`);
  const tinst = new WebAssembly.Instance(tmod, {});
  const te = tinst.exports;
  if (typeof te.__wasm_call_ctors === "function") te.__wasm_call_ctors();
  const tm = (n) => {
    const p = te.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `terra blood_alloc(${n}) failed`);
    return { p, n };
  };
  const stBytes = te.terra_web_state_bytes() >>> 0;
  assert.equal(stBytes, 800, `expected terra_web_state_bytes == 800, got ${stBytes}`);
  const st = tm(stBytes), inp = tm(32);
  te.terra_web_init(42, st.p);
  const tv3 = tm(16384 * 36), ti3 = tm(49152 * 4), td3 = tm(64 * 16), tu3 = tm(64 * 400);
  const tv2 = tm(8192 * 20), ti2 = tm(24576 * 4), td2 = tm(128 * 16), ttd = tm(32 * 16), ttp = tm(262144), thdr = tm(64);
  const tsd3 = tm(32 * 32), td3x = tm(64 * 32), tinstb = tm(64 * 80), td2x = tm(128 * 32);
  const trtd = tm(8 * 32), tpfx = tm(16 * 64), tenv = tm(144), tsky = tm(80), tehdr = tm(64);
  const apcm = tm(512 * 2 * 4);
  const runTerra = () => te.terra_web_frame(
    st.p, inp.p, 0.016, 640, 480,
    tv3.p, 16384, ti3.p, 49152, td3.p, 64, tu3.p, 64,
    tv2.p, 8192, ti2.p, 24576, td2.p, 128, ttd.p, 32, ttp.p, 262144, thdr.p,
    tsd3.p, 32, td3x.p, 64, tinstb.p, 64, td2x.p, 128, trtd.p, 8, tpfx.p, 16,
    tenv.p, tsky.p, tehdr.p,
  ) >>> 0;
  assert.equal(runTerra(), 1, "terra_web_frame failed");
  const checkPhysFinite = (label) => {
    const f = new Float32Array(te.memory.buffer, st.p, 200);
    for (let i = 120; i < 198; i++) assert.ok(Number.isFinite(f[i]), `${label}: non-finite phys[${i}]=${f[i]}`);
    for (let pi = 0; pi < 6; pi++) {
      const px = f[120 + pi * 3], py = f[120 + pi * 3 + 1], pz = f[120 + pi * 3 + 2];
      assert.ok(px >= -10.25 && px <= 10.25 && pz >= -10.25 && pz <= 10.25, `${label}: phys_pos[${pi}] XZ OOB (${px}, ${pz})`);
      assert.ok(py >= -6.0 && py <= 18.0, `${label}: phys_pos[${pi}].y OOB (${py})`);
      const qx = f[138 + pi * 4], qy = f[138 + pi * 4 + 1], qz = f[138 + pi * 4 + 2], qw = f[138 + pi * 4 + 3];
      const qlen = Math.hypot(qx, qy, qz, qw);
      assert.ok(Math.abs(qlen - 1.0) < 1e-2, `${label}: phys_rot[${pi}] norm=${qlen}`);
    }
    const d13 = Math.hypot(f[129] - f[123], f[130] - f[124], f[131] - f[125]);
    assert.ok(Math.abs(d13 - 1.35) < 0.15, `${label}: link_joint dist=${d13}`);
    return Float32Array.from(f.subarray(120, 198));
  };
  const physAfter1 = checkPhysFinite("after1");
  const hu = new Uint32Array(te.memory.buffer, thdr.p, 16);
  const ehu = new Uint32Array(te.memory.buffer, tehdr.p, 16);
  const tv3C = hu[0], ti3C = hu[1], ttexC = hu[7];
  const tsd3C = ehu[0], td3xC = ehu[1], tinstC = ehu[2], td2xC = ehu[3];
  assert.ok(tv3C > 1000 && ti3C > 3000, `unexpected terra v3/i3: ${tv3C}/${ti3C}`);
  assert.equal(ttexC, 2, `expected 2 uploaded textures (terrain_tex + dust_tex), got ${ttexC}`);
  assert.ok(tsd3C >= 6 && td3xC >= 13 && td2xC >= 1, `unexpected terra ext counts: ${Array.from(ehu).join(",")}`);
  assert.ok(tinstC >= 18 && tinstC <= 64, `expected 18 <= inst_count <= 64, got ${tinstC}`);
  const tsd3u = new Uint32Array(te.memory.buffer, tsd3.p, tsd3C * 8);
  const td3xu = new Uint32Array(te.memory.buffer, td3x.p, td3xC * 8);
  let shInst = 0, mnInst = 0;
  for (let i = 0; i < tsd3C; i++) {
    const fi = tsd3u[i * 8 + 4], ic = tsd3u[i * 8 + 5];
    if (ic > 0) { assert.ok(fi + ic <= tinstC, `sd3 inst OOB: ${fi}+${ic}>${tinstC}`); shInst++; }
  }
  for (let i = 0; i < td3xC; i++) {
    const fi = td3xu[i * 8 + 4], ic = td3xu[i * 8 + 5];
    if (ic > 0) { assert.ok(fi + ic <= tinstC, `d3x inst OOB: ${fi}+${ic}>${tinstC}`); mnInst++; }
  }
  assert.ok(shInst >= 4 && mnInst >= 4, `expected instanced shadow/main draws >= 4, got ${shInst}/${mnInst}`);
  assert.equal(ehu[6], 1, "expected has_skybox == 1");
  assert.equal(ehu[7], 1, "expected has_shadow == 1");
  assert.equal(ehu[8], 512, `expected shadow_map_size == 512, got ${ehu[8]}`);
  // Test KeyC (0 -> 1 -> 2 Overview peak v3/i3), KeyH (has_shadow 1 -> 0 -> 1), pause, KeyR reset, and phys_* integrity (B10/W03/T04).
  const writePressed = (mask) => { new Uint32Array(te.memory.buffer, inp.p, 8)[1] = mask; };
  const runTerraDt = (dt) => te.terra_web_frame(
    st.p, inp.p, dt, 640, 480,
    tv3.p, 16384, ti3.p, 49152, td3.p, 64, tu3.p, 64,
    tv2.p, 8192, ti2.p, 24576, td2.p, 128, ttd.p, 32, ttp.p, 262144, thdr.p,
    tsd3.p, 32, td3x.p, 64, tinstb.p, 64, td2x.p, 128, trtd.p, 8, tpfx.p, 16,
    tenv.p, tsky.p, tehdr.p,
  ) >>> 0;
  writePressed(64);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, thdr.p, 16)[14], 1, "expected cam_mode == 1 (Orbital)");
  writePressed(64);
  assert.equal(runTerra(), 1);
  const ovHdr = new Uint32Array(te.memory.buffer, thdr.p, 16);
  assert.equal(ovHdr[14], 2, "expected cam_mode == 2 (Overview)");
  assert.ok(ovHdr[0] >= tv3C && ovHdr[0] <= 16384 && ovHdr[1] >= ti3C && ovHdr[1] <= 49152, `unexpected Overview v3/i3: ${ovHdr[0]}/${ovHdr[1]}`);
  writePressed(128);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, tehdr.p, 16)[7], 0, "expected has_shadow == 0 after KeyH");
  writePressed(128);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, tehdr.p, 16)[7], 1, "expected has_shadow == 1 after second KeyH");
  writePressed(0);
  const physAfterSteps = checkPhysFinite("afterSteps");
  let physDisp = 0;
  for (let i = 0; i < 18; i++) physDisp += Math.abs(physAfterSteps[i] - physAfter1[i]);
  assert.ok(physDisp > 1e-3, `expected non-zero phys_pos displacement across steps, got ${physDisp}`);
  // Pause (dt == 0.0) must leave phys_* unchanged.
  assert.equal(runTerraDt(0.0), 1);
  const physAfterPause = checkPhysFinite("afterPause");
  for (let i = 0; i < physAfterSteps.length; i++) {
    assert.equal(physAfterPause[i], physAfterSteps[i], `pause mutated phys[${i}]: ${physAfterSteps[i]} -> ${physAfterPause[i]}`);
  }
  // KeyR resets phys_* back near initial spawn.
  writePressed(256);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, thdr.p, 16)[14], 0, "expected cam_mode == 0 after KeyR");
  assert.equal(new Uint32Array(te.memory.buffer, tehdr.p, 16)[7], 1, "expected has_shadow == 1 after KeyR");
  const physAfterReset = checkPhysFinite("afterReset");
  let resetDiff = 0;
  for (let i = 0; i < 18; i++) resetDiff += Math.abs(physAfterReset[i] - physAfterPause[i]);
  assert.ok(resetDiff > 1e-2, `expected KeyR to reset phys_pos, diff=${resetDiff}`);
  writePressed(0);
  // NaN/Inf/zero-quat poisoning must recover cleanly without corrupting state (T04).
  {
    const pf = new Float32Array(te.memory.buffer, st.p, 200);
    const savedPhys = Float32Array.from(pf.subarray(120, 198));
    pf[120] = Number.NaN; pf[121] = Number.POSITIVE_INFINITY; pf[122] = Number.NEGATIVE_INFINITY;
    pf[138] = 0; pf[139] = 0; pf[140] = 0; pf[141] = 0;
    pf[162] = Number.NaN; pf[180] = Number.POSITIVE_INFINITY;
    assert.equal(runTerraDt(0.0), 1);
    const recovered = checkPhysFinite("recoveredPoison");
    assert.ok(Math.abs(recovered[18 + 3] - 1.0) < 1e-3, `expected zero quat to recover to identity w=1, got ${recovered[21]}`);
    assert.equal(recovered[42], 0, "expected NaN phys_vel[0] to recover to 0");
    assert.equal(recovered[60], 0, "expected Inf phys_ang[0] to recover to 0");
    new Float32Array(te.memory.buffer, st.p, 200).set(savedPhys, 120);
  }
  // Test audio continuity across 1.0s boundary and mid-stream shadows_enabled toggle (W01/B10).
  let apeak = 0, amaxJump = 0, aprevL = 0, aprevR = 0, ahasPrev = false;
  for (let bi = 0; bi < 102; bi++) {
    if (bi === 94) new Uint32Array(te.memory.buffer, st.p, 20)[14] = 0;
    const mixed = te.terra_web_mix_audio(st.p, 48000, apcm.p, 512 * 2) >>> 0;
    assert.equal(mixed, 512, `expected 512 terra audio frames, got ${mixed}`);
    const af = new Float32Array(te.memory.buffer, apcm.p, 512 * 2);
    for (let i = 0; i < 512; i++) {
      const l = af[i * 2], r = af[i * 2 + 1];
      assert.ok(Number.isFinite(l) && Number.isFinite(r), `non-finite terra audio at ${bi}:${i}`);
      apeak = Math.max(apeak, Math.abs(l), Math.abs(r));
      if (ahasPrev) amaxJump = Math.max(amaxJump, Math.abs(l - aprevL), Math.abs(r - aprevR));
      aprevL = l; aprevR = r; ahasPrev = true;
    }
  }
  assert.ok(apeak > 0.05, `terra audio peak too low: ${apeak}`);
  assert.ok(amaxJump < 0.02, `terra audio discontinuity detected: maxJump=${amaxJump}`);
  // NaN audio phases must recover cleanly into [0, TAU).
  const sf = new Float32Array(te.memory.buffer, st.p, 20);
  sf[15] = Number.NaN; sf[16] = Number.POSITIVE_INFINITY; sf[17] = -999;
  assert.equal(te.terra_web_mix_audio(st.p, 1, apcm.p, 256 * 2) >>> 0, 256);
  const sfAfter = new Float32Array(te.memory.buffer, st.p, 20);
  for (let pi = 15; pi <= 17; pi++) {
    assert.ok(Number.isFinite(sfAfter[pi]) && sfAfter[pi] >= 0 && sfAfter[pi] < 6.29, `bad recovered audio phase[${pi}]=${sfAfter[pi]}`);
  }
  assert.equal(runTerra(), 1, "terra_web_frame warmup iter failed");
  const memBytesAfter1 = te.memory.buffer.byteLength;
  for (let fi = 0; fi < 30; fi++) {
    assert.equal(runTerra(), 1, `terra_web_frame stability iter ${fi} failed`);
    const fh = new Uint32Array(te.memory.buffer, thdr.p, 16);
    assert.equal(fh[7], 2, `terra iter ${fi}: expected 2 uploaded textures, got ${fh[7]}`);
  }
  assert.equal(te.memory.buffer.byteLength, memBytesAfter1, `terra Wasm memory grew across 30 frames`);
  for (const b of [st, inp, tv3, ti3, td3, tu3, tv2, ti2, td2, ttd, ttp, thdr, tsd3, td3x, tinstb, td2x, trtd, tpfx, tenv, tsky, tehdr, apcm]) te.blood_free(b.p, b.n);
  console.log(`ok: ${terraPath} (${tb.length} bytes, 0 imports, st=${stBytes}B, gpu=${tv3C}v3/${ti3C}i3/${tsd3C}sd3/${td3xC}d3x/${td2xC}d2x/${ttexC}tex, audio_peak=${apeak.toFixed(3)}, max_jump=${amaxJump.toFixed(4)}, stable30=ok)`);
}

// M61 host helper checks: 82-key DOM mapping, CSS cursor shapes, and backingScale clamp.
{
  const h = createWebHostHelpers();
  assert.equal(h.domCodeToKeyIndex("Home"), 66);
  assert.equal(h.domCodeToKeyIndex("End"), 67);
  assert.equal(h.domCodeToKeyIndex("PageUp"), 68);
  assert.equal(h.domCodeToKeyIndex("Backquote"), 81);
  assert.equal(h.domCodeToKeyIndex("UnknownKey"), -1);
  const el = { style: { cursor: "" } };
  assert.equal(h.setMouseCursor(el, 1), true);
  assert.equal(el.style.cursor, "pointer");
  assert.equal(h.setMouseCursor(el, 7), true);
  assert.equal(el.style.cursor, "nwse-resize");
  assert.equal(h.setMouseCursor(el, 10), true);
  assert.equal(el.style.cursor, "not-allowed");
  const sc = h.backingScale();
  assert.ok(Number.isFinite(sc) && sc >= 0.25 && sc <= 8);
  assert.equal(typeof createAudioStreamer, "function");
  assert.equal(typeof h.openFilePicker, "function");
}

// M72 host helper, touch, 4-gamepad, keyboard/modifier, and rumble checks.
{
  assert.equal(WEB_INPUT_PACKET_EX_BYTES, 308);
  const h = createWebHostHelpers();
  const prevLoc = Object.getOwnPropertyDescriptor(globalThis, "location");
  const prevHist = Object.getOwnPropertyDescriptor(globalThis, "history");
  const prevNav = Object.getOwnPropertyDescriptor(globalThis, "navigator");
  const prevWin = Object.getOwnPropertyDescriptor(globalThis, "window");
  const replaced = [];
  const rumbleCalls = [];
  const makeTarget = () => {
    const map = new Map();
    return {
      addEventListener(t, fn) { if (!map.has(t)) map.set(t, []); map.get(t).push(fn); },
      removeEventListener(t, fn) {
        const arr = map.get(t);
        if (arr) map.set(t, arr.filter((f) => f !== fn));
      },
      dispatch(t, ev) { for (const fn of (map.get(t) || [])) fn(ev); },
      getBoundingClientRect() { return { left: 10, top: 20, width: 320, height: 240 }; },
    };
  };
  try {
    const mockLoc = { href: "https://example.com/fletch/?a=search&c=1#stage=2&a=hash", origin: "https://example.com", search: "?a=search&c=1", hash: "#stage=2&a=hash" };
    Object.defineProperty(globalThis, "location", { value: mockLoc, configurable: true, writable: true });
    Object.defineProperty(globalThis, "history", { value: { replaceState(_s, _t, u) { replaced.push(u); } }, configurable: true, writable: true });
    const params = h.urlParams();
    assert.equal(params.get("stage"), "2");
    assert.equal(params.get("a"), "search", "search must override hash");
    assert.equal(params.get("c"), "1");
    assert.equal(h.urlHash(), "#stage=2&a=hash");
    assert.equal(h.setUrlHash("level=4"), true);
    assert.equal(mockLoc.hash, "#level=4");
    assert.equal(h.replaceUrl("/fletch/?ok=1"), true);
    assert.equal(h.replaceUrl("https://evil.example/x"), false);
    assert.equal(h.replaceUrl("/bad\nurl"), false);
    assert.deepEqual(replaced, ["/fletch/?ok=1"]);
    // A4-09: duplicate keys preserved and hash routes ignored.
    mockLoc.search = "?tag=a&tag=b";
    mockLoc.hash = "#/route/k=v";
    const dupSearch = h.urlParams();
    assert.deepEqual(dupSearch.getAll("tag"), ["a", "b"]);
    assert.equal(dupSearch.has("/route/k"), false);
    mockLoc.search = "";
    mockLoc.hash = "#tag=h1&tag=h2";
    assert.deepEqual(h.urlParams().getAll("tag"), ["h1", "h2"]);
    // A4-01: null/missing origin must still reject cross-origin, protocol-relative, and javascript: URLs.
    mockLoc.href = "file:///app/index.html";
    mockLoc.origin = "null";
    assert.equal(h.replaceUrl("https://evil.example/x"), false);
    assert.equal(h.replaceUrl("//evil.example/x"), false);
    assert.equal(h.replaceUrl("/\\evil.example/x"), false);
    assert.equal(h.replaceUrl("javascript:alert(1)"), false);
    assert.equal(h.replaceUrl("relative/page.html"), true);
    mockLoc.href = "https://example.com/";
    delete mockLoc.origin;
    assert.equal(h.replaceUrl("https://evil.example/x"), false);
    assert.equal(h.replaceUrl("javascript:alert(1)"), false);

    const pads = [
      { connected: true, buttons: [{ pressed: true }], axes: [0.5, -0.25], vibrationActuator: { playEffect(kind, opts) { rumbleCalls.push({ kind, opts }); return Promise.resolve(); }, reset() { rumbleCalls.push({ reset: true }); return Promise.resolve(); } } },
      { connected: true, buttons: [{ pressed: false }, { pressed: true }], axes: [-0.5, 0.75] },
      { connected: false, buttons: [], axes: [], vibrationActuator: { playEffect(kind, opts) { rumbleCalls.push({ kind, opts }); return Promise.resolve(); }, reset() { rumbleCalls.push({ reset: true }); return Promise.resolve(); } } },
      { connected: true, buttons: [{ pressed: false }, { pressed: false }, { pressed: true }], axes: [0.0, 0.0, 0.9], vibrationActuator: { playEffect() { return Promise.resolve(); } } },
    ];
    Object.defineProperty(globalThis, "navigator", { value: { getGamepads: () => pads }, configurable: true, writable: true });
    assert.equal(h.playGamepadRumble(0, 1.5, -0.2, 0.4), true);
    assert.equal(h.playGamepadRumble(0, 0, 0, 0), true);
    assert.equal(h.playGamepadRumble(0, 0.5, 0.5, 0.0004), true);
    assert.equal(h.playGamepadRumble(1, 0.5, 0.5, 0.2), false);
    assert.equal(h.playGamepadRumble(2, 0.5, 0.5, 0.2), false, "disconnected pad must reject");
    assert.equal(h.playGamepadRumble(3, 0, 0, 0), false, "stop without reset() must return false");
    assert.equal(h.playGamepadRumble(NaN, 1, 1, 0.5), false);
    assert.equal(h.playGamepadRumble(Infinity, 1, 1, 0.5), false);
    assert.equal(h.playGamepadRumble(0.9, 1, 1, 0.5), false);
    assert.equal(h.playGamepadRumble(4, 0.5, 0.5, 0.2), false);
    assert.equal(rumbleCalls.length, 3);
    assert.equal(rumbleCalls[0].kind, "dual-rumble");
    assert.equal(rumbleCalls[0].opts.strongMagnitude, 1);
    assert.equal(rumbleCalls[0].opts.weakMagnitude, 0);
    assert.equal(rumbleCalls[0].opts.duration, 400);
    assert.equal(rumbleCalls[1].reset, true);
    assert.equal(rumbleCalls[2].opts.duration, 1, "sub-ms positive duration clamps to 1ms");

    const mockWin = makeTarget();
    const mockCanvas = makeTarget();
    Object.defineProperty(globalThis, "window", { value: mockWin, configurable: true, writable: true });
    const listener = attachWebInputListeners(mockCanvas);
    mockWin.dispatch("keydown", { code: "Home", shiftKey: true, ctrlKey: false, altKey: true, metaKey: false, repeat: false });
    mockWin.dispatch("keydown", { code: "Home", shiftKey: true, ctrlKey: false, altKey: true, metaKey: false, repeat: true });
    mockCanvas.dispatch("mousedown", { buttons: 0b00110, button: 1 });
    const touches = [];
    for (let i = 0; i < 10; i++) touches.push({ identifier: 100 + i, clientX: 10 + i * 5, clientY: 20 + i * 3 });
    mockCanvas.dispatch("touchstart", { cancelable: true, preventDefault() {}, changedTouches: touches });
    mockCanvas.dispatch("touchmove", { cancelable: true, preventDefault() {}, changedTouches: [{ identifier: 100, clientX: 50, clientY: 60 }] });
    const mem = new WebAssembly.Memory({ initial: 1 });
    listener.writePacketEx(mem, 0, 1, 2.0);
    const u32 = new Uint32Array(mem.buffer, 0, WEB_INPUT_PACKET_EX_BYTES >>> 2);
    const i32 = new Int32Array(mem.buffer, 0, WEB_INPUT_PACKET_EX_BYTES >>> 2);
    const f32 = new Float32Array(mem.buffer, 0, WEB_INPUT_PACKET_EX_BYTES >>> 2);
    assert.equal((u32[2] >>> 2) & 1, 1, "keys_down Home");
    assert.equal((u32[5] >>> 2) & 1, 1, "keys_pressed Home");
    assert.equal((u32[8] >>> 2) & 1, 1, "keys_repeat Home");
    assert.equal(u32[9], 0b00111, "mouse buttons preserved with touch bit 0");
    assert.equal(u32[14], 1 | 4, "modifiers Shift|Alt");
    assert.equal(f32[15], 2.0, "backingScale");
    assert.equal(u32[16], 1 | 8, "flags resized|gp0");
    assert.equal(u32[17], 0b1011, "gp_connected_mask pads 0,1,3");
    assert.equal(u32[18], 1, "pad0 btn0");
    assert.equal(u32[19], 2, "pad1 btn1");
    assert.equal(u32[21], 4, "pad3 btn2");
    assert.equal(f32[22], 0.5, "pad0 axis0");
    assert.equal(f32[28], -0.5, "pad1 axis0");
    assert.ok(Math.abs(f32[42] - 0.9) < 1e-6, "pad3 axis2");
    assert.equal(u32[46], 10, "touch_count");
    assert.equal(i32[47], 100, "touch0 id");
    assert.equal(f32[57], 40, "touch0 moved x");
    assert.equal(f32[58], 40, "touch0 moved y");
    assert.equal(i32[56], 109, "touch9 id");
    mockCanvas.dispatch("touchend", { changedTouches: [{ identifier: 109, clientX: 0, clientY: 0 }] });
    mockWin.dispatch("keydown", { code: "End", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false, repeat: true });
    mockWin.dispatch("keyup", { code: "End", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false });
    mockWin.dispatch("keyup", { code: "Home", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false });
    listener.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[2], 0, "keys_down cleared");
    assert.equal(u32[5], 8, "keys_pressed has End (same-frame press)");
    assert.equal((u32[8] >>> 3) & 1, 1, "A4-10 same-frame repeat preserved across keyup");
    assert.equal(u32[9], 0b00111, "A4-04 mouse buttons intact after touchend");
    assert.equal(u32[46], 9, "touch_count decremented");
    listener.dispose();
    // A4-08: Verify raised M15_DEFAULT_LIMITS allocate and free cleanly on Wasm32.
    const bigScratch = allocM15Scratch(e);
    assert.equal(bigScratch.tp.bytes, 4194304, "M15_DEFAULT_LIMITS maxTp=4MB");
    assert.equal(bigScratch.inst.bytes, 512 * 80, "M15_DEFAULT_LIMITS maxInst=512");
    assert.equal(bigScratch.d3x.bytes, 256 * 32, "M15_DEFAULT_LIMITS maxD3x=256");
    assert.equal(bigScratch.u3.bytes, 256 * 400, "M15_DEFAULT_LIMITS maxU3=256");
    freeM15Scratch(e, bigScratch);
  } finally {
    if (prevLoc) Object.defineProperty(globalThis, "location", prevLoc); else delete globalThis.location;
    if (prevHist) Object.defineProperty(globalThis, "history", prevHist); else delete globalThis.history;
    if (prevNav) Object.defineProperty(globalThis, "navigator", prevNav); else delete globalThis.navigator;
    if (prevWin) Object.defineProperty(globalThis, "window", prevWin); else delete globalThis.window;
  }
}
