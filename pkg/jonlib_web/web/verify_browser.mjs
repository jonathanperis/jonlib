// Zero-dependency headless Chrome verifier for pkg/jonlib_web (WebGPU, WebGL2, Canvas2D).
// Usage: node pkg/jonlib_web/web/verify_browser.mjs <path-to-jonlib_web.wasm> [out-dir]
import { spawn } from "node:child_process";
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";
import zlib from "node:zlib";

const wasmPath = process.argv[2];
const outDir = process.argv[3] || "/tmp";
if (!wasmPath || !fs.existsSync(wasmPath)) {
  console.error("usage: node verify_browser.mjs <jonlib_web.wasm> [out-dir]");
  process.exit(2);
}

const chromeCandidates = [
  process.env.CHROME_BIN,
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  "/usr/bin/google-chrome",
  "/usr/bin/chromium",
  "/usr/bin/chromium-browser",
].filter(Boolean);
const chromeBin = chromeCandidates.find((p) => fs.existsSync(p));
if (!chromeBin) {
  console.error("Chrome/Chromium binary not found; set CHROME_BIN");
  process.exit(2);
}

const webDir = path.dirname(new URL(import.meta.url).pathname);
const mime = {
  ".html": "text/html; charset=utf-8",
  ".mjs": "text/javascript; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".wasm": "application/wasm",
  ".png": "image/png",
};

const server = http.createServer((req, res) => {
  const urlPath = (req.url || "/").split("?")[0];
  if (urlPath === "/favicon.ico") { res.writeHead(204); res.end(); return; }
  const filePath = urlPath === "/jonlib_web.wasm"
    ? wasmPath
    : path.join(webDir, urlPath === "/" ? "index.html" : urlPath);
  if (!fs.existsSync(filePath)) {
    res.writeHead(404);
    res.end("not found");
    return;
  }
  const ext = path.extname(filePath);
  res.writeHead(200, { "Content-Type": mime[ext] || "application/octet-stream" });
  fs.createReadStream(filePath).pipe(res);
});

await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
const port = server.address().port;

function pngColorStats(pngBuf) {
  // Minimal PNG IDAT decoder for 8-bit RGB/RGBA non-interlaced screenshots.
  let off = 8, w = 0, h = 0, ct = 6;
  const idats = [];
  while (off + 8 <= pngBuf.length) {
    const len = pngBuf.readUInt32BE(off);
    const type = pngBuf.toString("ascii", off + 4, off + 8);
    const data = pngBuf.subarray(off + 8, off + 8 + len);
    if (type === "IHDR") { w = data.readUInt32BE(0); h = data.readUInt32BE(4); ct = data[9]; }
    else if (type === "IDAT") idats.push(data);
    else if (type === "IEND") break;
    off += 12 + len;
  }
  const raw = zlib.inflateSync(Buffer.concat(idats));
  const bpp = ct === 6 ? 4 : 3;
  const stride = w * bpp;
  const colors = new Set();
  const prev = new Uint8Array(stride);
  const cur = new Uint8Array(stride);
  let pos = 0;
  for (let y = 0; y < h; y++) {
    const filt = raw[pos++];
    for (let x = 0; x < stride; x++) {
      const a = x >= bpp ? cur[x - bpp] : 0;
      const b = prev[x];
      const c = x >= bpp ? prev[x - bpp] : 0;
      const v = raw[pos++];
      if (filt === 0) cur[x] = v;
      else if (filt === 1) cur[x] = (v + a) & 255;
      else if (filt === 2) cur[x] = (v + b) & 255;
      else if (filt === 3) cur[x] = (v + ((a + b) >> 1)) & 255;
      else {
        const p = a + b - c;
        const pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
        const pr = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
        cur[x] = (v + pr) & 255;
      }
    }
    prev.set(cur);
    if (y >= 80 && y < h - 120 && (y & 3) === 0) {
      for (let x = 140; x < w - 140; x += 4) {
        const i = x * bpp;
        const key = ((cur[i] >> 2) << 12) | ((cur[i + 1] >> 2) << 6) | (cur[i + 2] >> 2);
        colors.add(key);
      }
    }
  }
  return { w, h, centerColorBuckets: colors.size };
}

class Cdp {
  constructor(wsUrl) {
    this.ws = new WebSocket(wsUrl);
    this.nextId = 1;
    this.pending = new Map();
    this.onEvent = null;
    this.ws.onmessage = (ev) => {
      const msg = JSON.parse(String(ev.data));
      if (msg.id && this.pending.has(msg.id)) {
        const { resolve, reject } = this.pending.get(msg.id);
        this.pending.delete(msg.id);
        if (msg.error) reject(new Error(JSON.stringify(msg.error)));
        else resolve(msg.result);
      } else if (msg.method && this.onEvent) {
        this.onEvent(msg.method, msg.params);
      }
    };
  }
  async ready() {
    if (this.ws.readyState === WebSocket.OPEN) return;
    await new Promise((resolve, reject) => {
      this.ws.onopen = resolve;
      this.ws.onerror = reject;
    });
  }
  send(method, params = {}, sessionId = undefined) {
    const id = this.nextId++;
    const payload = sessionId ? { id, method, params, sessionId } : { id, method, params };
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.ws.send(JSON.stringify(payload));
    });
  }
  close() { this.ws.close(); }
}

const tmpProf = fs.mkdtempSync(path.join(os.tmpdir(), "jonlib-chrome-"));
const chromeArgs = [
  "--headless=new",
  "--window-size=800,640",
  "--enable-unsafe-webgpu",
  "--ignore-gpu-blocklist",
  "--no-sandbox",
  "--disable-dev-shm-usage",
  "--remote-debugging-port=0",
  `--user-data-dir=${tmpProf}`,
  ...(process.platform === "darwin" ? ["--use-angle=metal"] : []),
  "about:blank",
];
const proc = spawn(chromeBin, chromeArgs, { stdio: ["ignore", "pipe", "pipe"] });
let wsUrl = "";
try {
  wsUrl = await new Promise((resolve, reject) => {
    const timer = setTimeout(() => reject(new Error("Chrome DevTools URL timeout")), 15000);
    let buf = "";
    proc.stderr.on("data", (d) => {
      buf += String(d);
      const m = buf.match(/DevTools listening on (ws:\/\/[^\s]+)/);
      if (m) { clearTimeout(timer); resolve(m[1]); }
    });
    proc.once("exit", (code) => { clearTimeout(timer); reject(new Error(`Chrome exited ${code}: ${buf}`)); });
  });

  const cdp = new Cdp(wsUrl);
  cdp.onEvent = (method, params) => {
    if (method === "Runtime.consoleAPICalled" && (params.type === "error" || params.type === "warning")) {
      console.error(`[browser ${params.type}]`, params.args.map((a) => a.value ?? a.description).join(" "));
    } else if (method === "Runtime.exceptionThrown") {
      console.error("[browser exception]", params.exceptionDetails.text);
    } else if (method === "Log.entryAdded") {
      console.error(`[browser log ${params.entry.level}]`, params.entry.text);
    }
  };
  await cdp.ready();
  const { targetId } = await cdp.send("Target.createTarget", { url: "about:blank" });
  const { sessionId } = await cdp.send("Target.attachToTarget", { targetId, flatten: true });
  await cdp.send("Page.enable", {}, sessionId);
  await cdp.send("Runtime.enable", {}, sessionId);
  await cdp.send("Log.enable", {}, sessionId);

  const modes = ["webgpu", "webgl2", "canvas2d"];
  const results = [];
  for (const mode of modes) {
    const url = `http://127.0.0.1:${port}/index.html?backend=${mode}`;
    await cdp.send("Page.navigate", { url }, sessionId);
    let status = null;
    for (let attempt = 0; attempt < 100; attempt++) {
      await new Promise((r) => setTimeout(r, 100));
      const ev = await cdp.send("Runtime.evaluate", {
        expression: "window.__jonlibStatus || null",
        returnByValue: true,
      }, sessionId);
      status = ev.result && ev.result.value;
      if (status && (status.error || status.frames >= 4)) break;
    }
    if (!status) throw new Error(`${mode}: no __jonlibStatus`);
    if (status.error) {
      results.push({ mode, ok: false, error: status.error });
      console.error(`FAIL ${mode}: ${status.error}`);
      continue;
    }
    const shot = await cdp.send("Page.captureScreenshot", { format: "png" }, sessionId);
    const pngBuf = Buffer.from(shot.data, "base64");
    const pngFile = path.join(outDir, `jonlib-web-${mode}.png`);
    fs.writeFileSync(pngFile, pngBuf);
    const stats = pngColorStats(pngBuf);
    const minBuckets = mode === "canvas2d" ? 3 : 20;
    const ok = status.ready && status.backend === mode && stats.centerColorBuckets >= minBuckets;
    results.push({ mode, ok, actual: status.backend, frames: status.frames, png: pngFile, ...stats });
    console.log(`${ok ? "OK" : "FAIL"} ${mode}: actual=${status.backend} frames=${status.frames} size=${stats.w}x${stats.h} centerColorBuckets=${stats.centerColorBuckets} png=${pngFile}`);
  }
  cdp.close();
  const failed = results.filter((r) => !r.ok);
  if (failed.length > 0) process.exitCode = 1;
} finally {
  proc.kill("SIGKILL");
  server.close();
  fs.rmSync(tmpProf, { recursive: true, force: true });
}
