// Zero-dependency Node v26 CDP browser verifier for fletch_web & nebula_drift_web in headless Chrome.
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";
import zlib from "node:zlib";
import { spawn } from "node:child_process";

const args = process.argv.slice(2);
if (args.length < 1) {
  console.error("usage: node verify_browser.mjs <fletch_web.wasm> [--nebula <nebula_drift_web.wasm>] [--terra <terra_bot_web.wasm>] [out-dir]");
  process.exit(2);
}

const wasmPath = path.resolve(args[0]);
let nebulaPath = null;
let terraPath = null;
let outDir = "/tmp";
for (let i = 1; i < args.length; i++) {
  if (args[i] === "--nebula" && args[i + 1]) nebulaPath = path.resolve(args[++i]);
  else if (args[i] === "--terra" && args[i + 1]) terraPath = path.resolve(args[++i]);
  else outDir = path.resolve(args[i]);
}

const webDir = path.dirname(new URL(import.meta.url).pathname);
const chromeCandidates = [
  process.env.CHROME_PATH,
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  "/usr/bin/google-chrome",
  "/usr/bin/chromium",
  "/usr/bin/chromium-browser",
].filter(Boolean);
const chromePath = chromeCandidates.find((p) => fs.existsSync(p));
if (!chromePath) {
  console.error("Chrome/Chromium binary not found");
  process.exit(1);
}

const mime = { ".html": "text/html", ".mjs": "text/javascript", ".wasm": "application/wasm", ".js": "text/javascript" };
const server = http.createServer((req, res) => {
  const urlPath = (req.url || "/").split("?")[0];
  if (urlPath === "/favicon.ico") { res.writeHead(204); res.end(); return; }
  let filePath = null;
  if (urlPath === "/fletch_web.wasm") filePath = wasmPath;
  else if (urlPath === "/nebula_drift_web.wasm" && nebulaPath) filePath = nebulaPath;
  else if (urlPath === "/terra_bot_web.wasm" && terraPath) filePath = terraPath;
  else filePath = path.join(webDir, urlPath === "/" ? "index.html" : urlPath.slice(1));
  if (!filePath || !fs.existsSync(filePath)) { res.writeHead(404); res.end("not found"); return; }
  res.writeHead(200, { "content-type": mime[path.extname(filePath)] || "application/octet-stream" });
  fs.createReadStream(filePath).pipe(res);
});
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const port = server.address().port;

function decodePngRgba(pngBuf) {
  let off = 8, w = 0, h = 0, colorType = 6, idat = [];
  while (off + 8 <= pngBuf.length) {
    const len = pngBuf.readUInt32BE(off);
    const type = pngBuf.toString("ascii", off + 4, off + 8);
    if (type === "IHDR") { w = pngBuf.readUInt32BE(off + 8); h = pngBuf.readUInt32BE(off + 12); colorType = pngBuf[off + 17]; }
    else if (type === "IDAT") idat.push(pngBuf.subarray(off + 8, off + 8 + len));
    else if (type === "IEND") break;
    off += 12 + len;
  }
  const raw = zlib.inflateSync(Buffer.concat(idat));
  const bpp = colorType === 2 ? 3 : 4, stride = w * bpp, recon = Buffer.alloc(w * h * bpp);
  const paeth = (a, b, c) => {
    const p = a + b - c;
    const pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
    return (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
  };
  for (let y = 0; y < h; y++) {
    const f = raw[y * (stride + 1)], row = y * stride, prev = (y - 1) * stride;
    for (let x = 0; x < stride; x++) {
      const s = raw[y * (stride + 1) + 1 + x];
      const a = x >= bpp ? recon[row + x - bpp] : 0;
      const b = y > 0 ? recon[prev + x] : 0;
      const c = (x >= bpp && y > 0) ? recon[prev + x - bpp] : 0;
      recon[row + x] = (f === 0 ? s : f === 1 ? s + a : f === 2 ? s + b : f === 3 ? s + ((a + b) >> 1) : s + paeth(a, b, c)) & 255;
    }
  }
  return { w, h, stride, bpp, recon };
}

function countCenterColorBuckets(pngBuf) {
  const { w, h, stride, bpp, recon } = decodePngRgba(pngBuf);
  const buckets = new Set();
  for (let y = Math.floor(h * 0.25); y < Math.floor(h * 0.75); y += 2) {
    for (let x = Math.floor(w * 0.25); x < Math.floor(w * 0.75); x += 2) {
      const i = y * stride + x * bpp;
      buckets.add(`${recon[i] >> 4},${recon[i + 1] >> 4},${recon[i + 2] >> 4}`);
    }
  }
  return { w, h, buckets: buckets.size };
}

function countPngDiffPx(pngA, pngB, tol = 2) {
  const a = decodePngRgba(pngA);
  const b = decodePngRgba(pngB);
  const totalPx = Math.min(a.w * a.h, b.w * b.h);
  let diff = 0;
  for (let px = 0; px < totalPx; px++) {
    const ia = px * a.bpp, ib = px * b.bpp;
    if (Math.abs(a.recon[ia] - b.recon[ib]) > tol ||
        Math.abs(a.recon[ia + 1] - b.recon[ib + 1]) > tol ||
        Math.abs(a.recon[ia + 2] - b.recon[ib + 2]) > tol) diff += 1;
  }
  return diff;
}

async function waitForPort(url) {
  for (let i = 0; i < 60; i++) {
    try { const r = await fetch(url); if (r.ok) return await r.json(); } catch {}
    await new Promise((r) => setTimeout(r, 150));
  }
  throw new Error("Chrome DevTools endpoint timeout");
}

function makeCdp(wsUrl) {
  const ws = new WebSocket(wsUrl);
  let seq = 0;
  const pending = new Map();
  const eventWaiters = new Map();
  const issues = [];
  ws.addEventListener("message", (ev) => {
    const msg = JSON.parse(String(ev.data));
    if (msg.id && pending.has(msg.id)) {
      const { resolve, reject } = pending.get(msg.id);
      pending.delete(msg.id);
      if (msg.error) reject(new Error(msg.error.message));
      else resolve(msg.result);
    } else if (msg.method && eventWaiters.has(msg.method)) {
      const waiters = eventWaiters.get(msg.method);
      eventWaiters.delete(msg.method);
      for (const w of waiters) w(msg.params);
    }
    if (msg.method === "Runtime.exceptionThrown") {
      issues.push(`exception: ${msg.params.exceptionDetails.text}`);
    } else if (msg.method === "Runtime.consoleAPICalled" && (msg.params.type === "error" || msg.params.type === "warning")) {
      issues.push(`console.${msg.params.type}: ${msg.params.args.map((a) => a.value ?? a.description).join(" ")}`);
    } else if (msg.method === "Log.entryAdded" && (msg.params.entry.level === "error" || msg.params.entry.level === "warning")) {
      issues.push(`log.${msg.params.entry.level}: ${msg.params.entry.text}`);
    }
  });
  const open = new Promise((res, rej) => { ws.addEventListener("open", res); ws.addEventListener("error", rej); });
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    const id = ++seq;
    pending.set(id, { resolve, reject });
    ws.send(JSON.stringify({ id, method, params }));
  });
  const onceEvent = (method, timeoutMs = 10000) => new Promise((resolve, reject) => {
    const timer = setTimeout(() => reject(new Error(`timed out waiting for CDP event ${method}`)), timeoutMs);
    const list = eventWaiters.get(method) || [];
    list.push((params) => { clearTimeout(timer); resolve(params); });
    eventWaiters.set(method, list);
  });
  return { open, send, onceEvent, issues, close: () => ws.close() };
}

const userDataDir = fs.mkdtempSync(path.join(os.tmpdir(), "fletch-chrome-"));
const chromeArgs = [
  "--headless=new",
  "--no-sandbox",
  "--disable-gpu-sandbox",
  "--enable-unsafe-webgpu",
  "--autoplay-policy=no-user-gesture-required",
  ...(process.platform === "darwin" ? ["--use-angle=metal"] : []),
  "--ignore-gpu-blocklist",
  "--remote-debugging-port=0",
  `--user-data-dir=${userDataDir}`,
  "about:blank",
];
const chrome = spawn(chromePath, chromeArgs, { stdio: ["ignore", "pipe", "pipe"] });

let dbgPort = 0;
await new Promise((resolve, reject) => {
  const timer = setTimeout(() => reject(new Error("timed out reading Chrome debug port")), 10000);
  const onData = (buf) => {
    const m = /DevTools listening on ws:\/\/127\.0\.0\.1:(\d+)\//.exec(String(buf));
    if (m) { dbgPort = Number(m[1]); clearTimeout(timer); resolve(); }
  };
  chrome.stderr.on("data", onData);
  chrome.stdout.on("data", onData);
});

async function runCase(label, query, outName, sendKeys = false, minBuckets = 4, terraFlow = false) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 800, height: 600, deviceScaleFactor: 1, mobile: false });
  const qp = new URLSearchParams(query);
  const expectedMode = qp.get("mode") || "demo";
  const expectedBackend = qp.get("backend") || "auto";
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?${query}` });
  await loaded;

  let st = null;
  for (let i = 0; i < 60; i++) {
    const r = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    st = r.result.value;
    if (st && st.error) throw new Error(`${label}: ${st.error}`);
    if (st && st.ready && st.mode === expectedMode && st.preferredBackend === expectedBackend && st.frames >= 4) break;
    await new Promise((r) => setTimeout(r, 150));
  }
  if (!st || !st.ready || st.mode !== expectedMode || st.preferredBackend !== expectedBackend) {
    throw new Error(`${label}: timed out waiting for ready status matching ${expectedMode}/${expectedBackend}`);
  }
  if (expectedBackend !== "auto" && st.backend !== expectedBackend) {
    throw new Error(`${label}: expected backend=${expectedBackend}, got actual=${st.backend}`);
  }
  const dispatchKeys = async (keys) => {
    for (const code of keys) {
      await cdp.send("Input.dispatchKeyEvent", { type: "keyDown", code, key: code.slice(3).toLowerCase(), windowsVirtualKeyCode: code.charCodeAt(3) });
      await new Promise((r) => setTimeout(r, 80));
      await cdp.send("Input.dispatchKeyEvent", { type: "keyUp", code, key: code.slice(3).toLowerCase(), windowsVirtualKeyCode: code.charCodeAt(3) });
    }
    const targetFrames = st.frames + 3;
    for (let i = 0; i < 40; i++) {
      const r = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
      st = r.result.value;
      if (st.frames >= targetFrames) break;
      await new Promise((r) => setTimeout(r, 100));
    }
  };
  let pngBuf = null;
  let extraNote = "";
  if (terraFlow) {
    // Capture shadows-ON screenshot BEFORE sending KeyH so PCF shadows are visually verified (B06).
    if (st.camMode !== 0 || st.dspPreset !== 1) {
      throw new Error(`${label}: expected initial cam=0 dsp=1 (shadows ON), got cam=${st.camMode} dsp=${st.dspPreset}`);
    }
    const shotOn = await cdp.send("Page.captureScreenshot", { format: "png" });
    pngBuf = Buffer.from(shotOn.data, "base64");
    await dispatchKeys(["KeyW", "KeyC", "KeyH"]);
    if (st.camMode !== 1 || st.dspPreset !== 0) {
      throw new Error(`${label}: KeyC/KeyH did not advance cam/shd (${st.camMode}/${st.dspPreset})`);
    }
    const shotOff = await cdp.send("Page.captureScreenshot", { format: "png" });
    const diffPx = countPngDiffPx(pngBuf, Buffer.from(shotOff.data, "base64"), 3);
    if (diffPx < 1000) throw new Error(`${label}: expected visual diff after KeyW/KeyC/KeyH, got ${diffPx} px`);
    await dispatchKeys(["KeyR"]);
    if (st.camMode !== 0 || st.dspPreset !== 1) {
      throw new Error(`${label}: KeyR did not reset cam=0 dsp=1 (got ${st.camMode}/${st.dspPreset})`);
    }
    extraNote = ` toggleDiff=${diffPx} reset=ok`;
  } else if (sendKeys) {
    const beforeCam = st.camMode;
    const beforeDsp = st.dspPreset;
    const keys = Array.isArray(sendKeys) ? sendKeys : ["KeyD", "KeyC", "KeyF"];
    await dispatchKeys(keys);
    if (st.camMode === beforeCam || st.dspPreset === beforeDsp) {
      throw new Error(`${label}: CDP key input did not advance cam/dsp (${beforeCam}->${st.camMode}, ${beforeDsp}->${st.dspPreset})`);
    }
  }
  if (!pngBuf) {
    const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
    pngBuf = Buffer.from(shot.data, "base64");
  }
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < minBuckets) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${st.backend} frames=${st.frames} cam=${st.camMode} dsp=${st.dspPreset} size=${stats.w}x${stats.h} centerColorBuckets=${stats.buckets}${extraNote} png=${outPng}`);
}

async function runAudioWorkletCase() {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  let readySt = null;
  for (let i = 0; i < 60; i++) {
    const rs = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    readySt = rs.result.value;
    if (readySt && readySt.error) throw new Error(`audio-worklet page error: ${readySt.error}`);
    if (readySt && readySt.ready && readySt.mode === "demo" && readySt.preferredBackend === "canvas2d") break;
    await new Promise((r) => setTimeout(r, 100));
  }
  if (!readySt || !readySt.ready || readySt.mode !== "demo") throw new Error("audio-worklet: timed out waiting for demo page ready");
  const hasNebula = Boolean(nebulaPath);
  const hasTerra = Boolean(terraPath);
  const expr = `(async () => {
    const hasNebula = ${hasNebula};
    const hasTerra = ${hasTerra};
    const wasmFile = hasNebula ? "./nebula_drift_web.wasm" : "./terra_bot_web.wasm";
    const stateFn = hasNebula ? "nebula_web_state_bytes" : "terra_web_state_bytes";
    const initFn = hasNebula ? "nebula_web_init" : "terra_web_init";
    const mixFn = hasNebula ? "nebula_web_mix_audio" : "terra_web_mix_audio";
    const res = await fetch(wasmFile);
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const stateBytes = e[stateFn]() >>> 0;
    const statePtr = e.blood_alloc(stateBytes, 16) >>> 0;
    if (!statePtr) throw new Error("blood_alloc failed for state");
    const frames = 4096;
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const pcmPtr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!pcmPtr) { e.blood_free(statePtr, stateBytes); throw new Error("blood_alloc failed for pcm"); }
    let left, right, srcPeak = 0;
    try {
      e[initFn](42, statePtr);
      e[mixFn](statePtr, 48000, pcmPtr, floats);
      const pcm = new Float32Array(e.memory.buffer, pcmPtr, floats);
      left = new Float32Array(frames);
      right = new Float32Array(frames);
      for (let i = 0; i < frames; i++) {
        const l = pcm[i * 2];
        const r = pcm[i * 2 + 1];
        left[i] = l;
        right[i] = r;
        const a = Math.max(Math.abs(l), Math.abs(r));
        if (a > srcPeak) srcPeak = a;
      }
    } finally {
      e.blood_free(pcmPtr, pcmBytes);
      e.blood_free(statePtr, stateBytes);
    }
    const ctx = new OfflineAudioContext(2, frames, 48000);
    await ctx.audioWorklet.addModule("./audio_worklet.js");
    const node = new AudioWorkletNode(ctx, "fletch-audio-processor", {
      numberOfInputs: 0,
      numberOfOutputs: 1,
      outputChannelCount: [2],
    });
    let procErr = null;
    node.onprocessorerror = (ev) => { procErr = String(ev?.message || "processorerror"); };
    node.connect(ctx.destination);
    let needCount = 0;
    const queued = await new Promise((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error("audio-worklet ack timeout")), 5000);
      node.port.onmessage = (ev) => {
        if (ev.data && ev.data.type === "need") needCount += 1;
        if (ev.data && ev.data.type === "ack") { clearTimeout(timer); resolve(ev.data.queued); }
      };
      node.port.postMessage({ type: "push", left, right, ack: true }, [left.buffer, right.buffer]);
    });
    node.port.postMessage({ type: "nack" });
    const rendered = await ctx.startRendering();
    node.port.postMessage({ type: "stop" });
    node.disconnect();
    if (procErr) throw new Error("audio-worklet processorerror: " + procErr);
    let peak = 0;
    const ol = rendered.getChannelData(0);
    const or = rendered.getChannelData(1);
    for (let i = 0; i < ol.length; i++) {
      const a = Math.max(Math.abs(ol[i]), Math.abs(or[i]));
      if (a > peak) peak = a;
    }
    const { mountNebulaWeb, mountTerraWeb } = await import("./bridge.mjs");
    let nebulaStarted = true;
    let terraStarted = true;
    if (hasNebula) {
      const offCanvas = document.createElement("canvas");
      offCanvas.width = 160; offCanvas.height = 120;
      const nm = await mountNebulaWeb({ wasmUrl: "./nebula_drift_web.wasm", canvas: offCanvas, width: 160, height: 120, preferredBackend: "webgl2" });
      nebulaStarted = await Promise.race([
        nm.startAudioStream(48000),
        new Promise((_, reject) => setTimeout(() => reject(new Error("mountNebulaWeb.startAudioStream timeout")), 5000)),
      ]);
      nm.stopAudioStream();
      nm.dispose();
    }
    if (hasTerra) {
      const offCanvasT = document.createElement("canvas");
      offCanvasT.width = 160; offCanvasT.height = 120;
      const tm = await mountTerraWeb({ wasmUrl: "./terra_bot_web.wasm", canvas: offCanvasT, width: 160, height: 120, preferredBackend: "webgl2" });
      terraStarted = await Promise.race([
        tm.startAudioStream(48000),
        new Promise((_, reject) => setTimeout(() => reject(new Error("mountTerraWeb.startAudioStream timeout")), 5000)),
      ]);
      tm.stopAudioStream();
      tm.dispose();
    }
    return { frames: rendered.length, channels: rendered.numberOfChannels, queued, needCount, srcPeak, peak, nebulaStarted, terraStarted };
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  cdp.close();
  if (r.exceptionDetails) {
    throw new Error(`audio-worklet exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (filteredIssues.length > 0) throw new Error(`audio-worklet issues: ${filteredIssues.join(" | ")}`);
  if (!v || v.frames !== 4096 || v.channels !== 2 || !(v.peak > 0.05) || v.needCount < 1 || v.nebulaStarted !== true || v.terraStarted !== true) {
    throw new Error(`audio-worklet unexpected output: ${JSON.stringify(v)}`);
  }
  console.log(`OK audio-worklet: frames=${v.frames} channels=${v.channels} queued=${v.queued} need=${v.needCount} nebulaStarted=${v.nebulaStarted} terraStarted=${v.terraStarted} srcPeak=${v.srcPeak.toFixed(4)} peak=${v.peak.toFixed(4)}`);
}

async function runGpuMeshCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  for (let i = 0; i < 60; i++) {
    const rs = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    if (rs.result.value && rs.result.value.ready) break;
    await new Promise((r) => setTimeout(r, 100));
  }
  const expr = `(async () => {
    const { createM15WebRenderer, allocM15Scratch, freeM15Scratch, readM15MeshDescs } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    canvas.style.border = "0";
    canvas.style.borderRadius = "0";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => { const p = e.blood_alloc(n, 16) >>> 0; if (!p) throw new Error("blood_alloc failed"); return { p, n }; };
    const md = must(8 * 32), mv = must(512 * 36), mi = must(1024 * 4), mc = must(4 * 4);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => {
      renderer.dispose();
      freeM15Scratch(e, s);
      for (const b of [md, mv, mi, mc]) e.blood_free(b.p, b.n);
    };
    window.__gpumeshCleanup = cleanup;
    try {
      const run = (cleanFlag, tick) => {
        const ok = e.fletch_web_build_gpumesh_frame(
          320, 240, tick, cleanFlag,
          s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
          s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
          s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
          s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
          md.p, 8, mv.p, 512, mi.p, 1024, mc.p, 4,
        ) >>> 0;
        if (ok !== 1) throw new Error("fletch_web_build_gpumesh_frame failed");
        const counts = Array.from(new Uint32Array(e.memory.buffer, mc.p, 4));
        const descs = readM15MeshDescs(e.memory, md.p, counts[0]);
        return { counts, descs };
      };
      // Frame 0: dirty upload (flags=3).
      const f0 = run(0, 0);
      renderer.syncMeshes(f0.descs, new Uint8Array(e.memory.buffer, mv.p, f0.counts[1] * 36), new Uint8Array(e.memory.buffer, mi.p, f0.counts[2] * 4));
      const r0 = renderer.renderPrepared(e, s);
      // Frame 1: clean retain (flags=2, 0 geometry bytes).
      const f1 = run(1, 4);
      renderer.syncMeshes(f1.descs, new Uint8Array(0), new Uint8Array(0));
      const r1 = renderer.renderPrepared(e, s);
      // Bounds-invalid syncMeshes must safely evict without throwing or crashing subsequent re-upload.
      renderer.syncMeshes([{ meshSlot: 1, gen: 99, vertOff: 9999, vertCount: 100, idxOff: 0, idxCount: 100, flags: 3, pad0: 0 }], new Uint8Array(4), new Uint8Array(4));
      // Re-upload valid dirty descriptors and render final frame for visual capture.
      const f2 = run(0, 8);
      renderer.syncMeshes(f2.descs, new Uint8Array(e.memory.buffer, mv.p, f2.counts[1] * 36), new Uint8Array(e.memory.buffer, mi.p, f2.counts[2] * 4));
      const r2 = renderer.renderPrepared(e, s);
      // Wait for compositor to present before screenshot (dispose happens afterward).
      await new Promise((res) => requestAnimationFrame(() => requestAnimationFrame(res)));
      return { backend: renderer.backend, c0: f0.counts, c1: f1.counts, v3: r2?.d?.v3Count, sh: r2?.ex?.shadowD3Count, d3x: r2?.ex?.d3ExCount, r0ok: Boolean(r0), r1ok: Boolean(r1) };
    } catch (err) {
      cleanup();
      window.__gpumeshCleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || v.backend !== backendName || v.v3 !== 0 || v.sh !== 1 || v.d3x !== 2 || !v.r0ok || !v.r1ok) {
    await cdp.send("Runtime.evaluate", { expression: "window.__gpumeshCleanup && window.__gpumeshCleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__gpumeshCleanup && window.__gpumeshCleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} c0=${v.c0.join("/")} c1=${v.c1.join("/")} v3=${v.v3} sh=${v.sh} d3x=${v.d3x} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

async function runHdrDioramaCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const expr = `(async () => {
    const { allocM15Scratch, freeM15Scratch, createM15WebRenderer } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320;
    canvas.height = 240;
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    canvas.style.border = "0";
    canvas.style.borderRadius = "0";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => { renderer.dispose(); freeM15Scratch(e, s); };
    window.__hdrCleanup = cleanup;
    try {
      const ok = e.fletch_web_build_hdr_diorama_frame(
        320, 240, 6,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
      ) >>> 0;
      if (ok !== 1) throw new Error("fletch_web_build_hdr_diorama_frame failed");
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return { backend: renderer.backend, rts: out?.ex?.rtCount, pfxs: out?.ex?.postfxCount, ok: Boolean(out) };
    } catch (err) {
      cleanup();
      window.__hdrCleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || !v.ok || v.backend !== backendName || v.rts !== 6 || v.pfxs !== 7) {
    await cdp.send("Runtime.evaluate", { expression: "window.__hdrCleanup && window.__hdrCleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__hdrCleanup && window.__hdrCleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} rts=${v.rts} pfxs=${v.pfxs} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

async function runM57DioramaCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const expr = `(async () => {
    const { allocM15Scratch, freeM15Scratch, readM15Ext3D, readM15Shader3DDescs, readM15Shader3DDraws, createM15WebRenderer } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320;
    canvas.height = 240;
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    canvas.style.border = "0";
    canvas.style.borderRadius = "0";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => ({ p: e.blood_alloc(n, 16) >>> 0, n });
    const ext3 = must(944);
    const cdesc = must(8 * 40);
    const cdraw = must(8 * 1552);
    const csrc = must(131072);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => {
      renderer.dispose();
      e.blood_free(ext3.p, ext3.n);
      e.blood_free(cdesc.p, cdesc.n);
      e.blood_free(cdraw.p, cdraw.n);
      e.blood_free(csrc.p, csrc.n);
      freeM15Scratch(e, s);
    };
    window.__m57Cleanup = cleanup;
    try {
      const ok = e.fletch_web_build_m57_diorama_frame(
        320, 240, 8,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
        ext3.p, cdesc.p, 8, cdraw.p, 8, csrc.p, 131072,
      ) >>> 0;
      if (ok !== 1) throw new Error("fletch_web_build_m57_diorama_frame failed");
      const eh = new Uint32Array(e.memory.buffer, s.ehdr.p, 16);
      const extBytes = readM15Ext3D(e.memory, ext3.p);
      const descs = readM15Shader3DDescs(e.memory, cdesc.p, eh[10]);
      const draws = readM15Shader3DDraws(e.memory, cdraw.p, eh[11]);
      const src = new Uint8Array(e.memory.buffer, csrc.p, eh[12]).slice();
      renderer.setExt3D(extBytes);
      renderer.syncShaders3D(descs, src, draws);
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return {
        backend: renderer.backend,
        hasExt3d: Boolean(out?.ex?.hasExt3d),
        csm: Boolean(out?.ex?.csmEnabled),
        c3dDescs: eh[10],
        c3dDraws: eh[11],
        ok: Boolean(out),
      };
    } catch (err) {
      cleanup();
      window.__m57Cleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || !v.ok || v.backend !== backendName || !v.hasExt3d || !v.csm || v.c3dDescs < 2 || v.c3dDraws < 2) {
    await cdp.send("Runtime.evaluate", { expression: "window.__m57Cleanup && window.__m57Cleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__m57Cleanup && window.__m57Cleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} ext3d=${v.hasExt3d} csm=${v.csm} c3d=${v.c3dDescs}/${v.c3dDraws} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

try {
  await runCase("webgpu", "mode=demo&backend=webgpu", "fletch-web-webgpu.png", false, 40);
  await runCase("webgl2", "mode=demo&backend=webgl2", "fletch-web-webgl2.png", false, 40);
  await runCase("canvas2d", "mode=demo&backend=canvas2d", "fletch-web-canvas2d.png", false, 4);
  await runCase("m15-webgpu", "mode=m15&backend=webgpu", "m15-webgpu.png", false, 40);
  await runCase("m15-webgl2", "mode=m15&backend=webgl2", "m15-webgl2.png", false, 40);
  await runGpuMeshCase("gpumesh-webgpu", "webgpu", "gpumesh-webgpu.png");
  await runGpuMeshCase("gpumesh-webgl2", "webgl2", "gpumesh-webgl2.png");
  await runHdrDioramaCase("hdr-diorama-webgpu", "webgpu", "fletch_hdr_diorama_webgpu.png");
  await runHdrDioramaCase("hdr-diorama-webgl2", "webgl2", "fletch_hdr_diorama_webgl2.png");
  await runM57DioramaCase("m57-diorama-webgpu", "webgpu", "fletch_m57_diorama_webgpu.png");
  await runM57DioramaCase("m57-diorama-webgl2", "webgl2", "fletch_m57_diorama_webgl2.png");
  if (nebulaPath) {
    await runCase("nebula-webgpu", "mode=nebula&backend=webgpu", "nebula-web-webgpu.png", true, 40);
    await runCase("nebula-webgl2", "mode=nebula&backend=webgl2", "nebula-web-webgl2.png", true, 40);
  }
  if (terraPath) {
    await runCase("terra-webgpu", "mode=terra&backend=webgpu", "terra-web-webgpu.png", false, 40, true);
    await runCase("terra-webgl2", "mode=terra&backend=webgl2", "terra-web-webgl2.png", false, 40, true);
  }
  if (nebulaPath || terraPath) {
    await runAudioWorkletCase();
  }
} finally {
  chrome.kill("SIGKILL");
  server.close();
  await new Promise((r) => setTimeout(r, 200));
  try { fs.rmSync(userDataDir, { recursive: true, force: true, maxRetries: 5, retryDelay: 100 }); } catch {}
}
