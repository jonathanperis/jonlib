// Zero-bundler browser host presenting fletch_web's Wasm32 command stream via
// WebGPU -> WebGL2 -> Canvas2D software fallback, plus WebAudio stereo PCM and DOM input.

const MAX_V3 = 4096;
const MAX_I3 = 8192;
const MAX_C3 = 64;
const MAX_V2 = 4096;
const MAX_I2 = 8192;
const MAX_C2 = 64;
const TEX_W = 16;
const TEX_H = 16;
const TEX_BYTES = TEX_W * TEX_H * 4;
const UNIFORMS_3D_BYTES = 400;
const FRAME_DESC_BYTES = 48;

const WGSL_COMMON = `
struct Vary {
  @builtin(position) pos: vec4f,
  @location(0) uv: vec2f,
  @location(1) col: vec4f,
};

fn unpack_rgba(c: u32) -> vec4f {
  return vec4f(
    f32(c & 255u),
    f32((c >> 8u) & 255u),
    f32((c >> 16u) & 255u),
    f32((c >> 24u) & 255u),
  ) * (1.0 / 255.0);
}
`;

const WGSL_3D = WGSL_COMMON + `
struct U3D {
  mvp: mat4x4f,
  camera_pos: vec4f,
  ambient: vec4f,
  mat_albedo: vec4f,
  mat_pbr: vec4f,
  mat_emissive: vec4f,
  l0_pos_kind: vec4f, l0_dir_range: vec4f, l0_color_int: vec4f, l0_cone: vec4f,
  l1_pos_kind: vec4f, l1_dir_range: vec4f, l1_color_int: vec4f, l1_cone: vec4f,
  l2_pos_kind: vec4f, l2_dir_range: vec4f, l2_color_int: vec4f, l2_cone: vec4f,
  l3_pos_kind: vec4f, l3_dir_range: vec4f, l3_color_int: vec4f, l3_cone: vec4f,
};

@group(0) @binding(0) var<uniform> u3: U3D;
@group(0) @binding(1) var samp: sampler;
@group(0) @binding(2) var tex: texture_2d<f32>;

fn eval_light(
  wpos: vec3f, nn: vec3f, vdir: vec3f, base_rgb: vec3f,
  diff_factor: f32, spec_tint: vec3f, shininess: f32, mat_spec: f32,
  pos_kind: vec4f, dir_range: vec4f, color_int: vec4f, cone_p: vec4f,
) -> vec3f {
  let kind = i32(pos_kind.w + 0.5);
  if (kind == 0) { return vec3f(0.0); }
  var lvec = vec3f(0.0);
  var atten = 0.0;
  if (kind == 1) {
    let ll = length(dir_range.xyz);
    lvec = select(vec3f(0.0), dir_range.xyz / ll, ll > 1e-8);
    atten = 1.0;
  } else {
    let to_l = pos_kind.xyz - wpos;
    let dist = length(to_l);
    if (dist <= 0.0001) { return vec3f(0.0); }
    lvec = to_l / dist;
    let norm = select(1.0, clamp(1.0 - dist / dir_range.w, 0.0, 1.0), dir_range.w > 0.001);
    let d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      let al = length(dir_range.xyz);
      let axis = select(vec3f(0.0), dir_range.xyz / al, al > 1e-8);
      let ct = dot(-lvec, axis);
      let span = max(cone_p.x - cone_p.y, 0.0001);
      atten = d_att * clamp((ct - cone_p.y) / span, 0.0, 1.0);
    } else {
      atten = d_att;
    }
  }
  if (atten <= 0.0) { return vec3f(0.0); }
  let ndl = max(dot(nn, lvec), 0.0);
  var spec = 0.0;
  if (ndl > 0.0 && mat_spec > 0.0) {
    let hv = lvec + vdir;
    let hl = length(hv);
    let hn = select(vec3f(0.0), hv / hl, hl > 1e-8);
    let ndh = max(dot(nn, hn), 0.0);
    if (ndh > 0.0) { spec = pow(ndh, shininess) * mat_spec; }
  }
  return (base_rgb * diff_factor * ndl + spec_tint * spec) * color_int.xyz * (color_int.w * atten);
}

@vertex fn vs_3d(
  @location(0) p: vec3f,
  @location(1) n: vec3f,
  @location(2) uv: vec2f,
  @location(3) rgba: u32,
) -> Vary {
  var out: Vary;
  out.pos = u3.mvp * vec4f(p, 1.0);
  out.uv = uv;
  let vc = unpack_rgba(rgba);
  let base_rgb = vc.rgb * u3.mat_albedo.rgb;
  let base_a = vc.a * u3.mat_albedo.a;
  let nlen = length(n);
  let nn = select(vec3f(0.0), n / nlen, nlen > 1e-8);
  let vd = u3.camera_pos.xyz - p;
  let vlen = length(vd);
  let vdir = select(vec3f(0.0), vd / vlen, vlen > 1e-8);
  let metal = clamp(u3.mat_pbr.x, 0.0, 1.0);
  let smoothness = clamp(1.0 - u3.mat_pbr.y, 0.0, 1.0);
  let shininess = 4.0 + 124.0 * smoothness * smoothness;
  let diff_factor = 1.0 - 0.5 * metal;
  let spec_tint = vec3f(1.0) + (base_rgb - vec3f(1.0)) * metal;
  var lit = base_rgb * (u3.ambient.rgb * u3.ambient.w);
  lit += eval_light(p, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l0_pos_kind, u3.l0_dir_range, u3.l0_color_int, u3.l0_cone);
  lit += eval_light(p, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l1_pos_kind, u3.l1_dir_range, u3.l1_color_int, u3.l1_cone);
  lit += eval_light(p, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l2_pos_kind, u3.l2_dir_range, u3.l2_color_int, u3.l2_cone);
  lit += eval_light(p, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l3_pos_kind, u3.l3_dir_range, u3.l3_color_int, u3.l3_cone);
  lit += u3.mat_emissive.rgb * u3.mat_pbr.w;
  out.col = vec4f(clamp(lit, vec3f(0.0), vec3f(1.0)), clamp(base_a, 0.0, 1.0));
  return out;
}

@fragment fn fs_main(in: Vary) -> @location(0) vec4f {
  let col = textureSample(tex, samp, in.uv) * in.col;
  if (col.a <= 0.0) { discard; }
  return col;
}
`;

const WGSL_2D = WGSL_COMMON + `
struct U2D {
  viewport: vec4f,
};

@group(0) @binding(0) var<uniform> u2: U2D;
@group(0) @binding(1) var samp: sampler;
@group(0) @binding(2) var tex: texture_2d<f32>;

@vertex fn vs_2d(
  @location(0) p: vec2f,
  @location(1) uv: vec2f,
  @location(2) rgba: u32,
) -> Vary {
  var out: Vary;
  let nx = (p.x / u2.viewport.x) * 2.0 - 1.0;
  let ny = 1.0 - (p.y / u2.viewport.y) * 2.0;
  out.pos = vec4f(nx, ny, 0.0, 1.0);
  out.uv = uv;
  out.col = unpack_rgba(rgba);
  return out;
}

@fragment fn fs_main(in: Vary) -> @location(0) vec4f {
  let col = textureSample(tex, samp, in.uv) * in.col;
  if (col.a <= 0.0) { discard; }
  return col;
}
`;

const GLSL_VS_3D = `#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
uniform vec4 u_data[25];
out vec2 v_uv;
out vec4 v_col;
vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {
  int kind = int(pk.w + 0.5);
  if (kind == 0) return vec3(0.0);
  vec3 lvec = vec3(0.0);
  float atten = 0.0;
  if (kind == 1) {
    float ll = length(dr.xyz);
    lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);
    atten = 1.0;
  } else {
    vec3 toL = pk.xyz - wpos;
    float dist = length(toL);
    if (dist <= 0.0001) return vec3(0.0);
    lvec = toL / dist;
    float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;
    float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      float al = length(dr.xyz);
      vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);
      float ct = dot(-lvec, axis);
      float span = max(cp.x - cp.y, 0.0001);
      atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);
    } else {
      atten = dAtt;
    }
  }
  if (atten <= 0.0) return vec3(0.0);
  float ndl = max(dot(nn, lvec), 0.0);
  float spec = 0.0;
  if (ndl > 0.0 && matSpec > 0.0) {
    vec3 hv = lvec + vdir;
    float hl = length(hv);
    vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);
    float ndh = max(dot(nn, hn), 0.0);
    if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;
  }
  return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (ci.w * atten);
}
void main() {
  mat4 mvp = mat4(u_data[0], u_data[1], u_data[2], u_data[3]);
  vec4 clip = mvp * vec4(a_pos, 1.0);
  clip.z = clip.z * 2.0 - clip.w;
  gl_Position = clip;
  v_uv = a_uv;
  vec3 baseRgb = a_col.rgb * u_data[6].rgb;
  float baseA = a_col.a * u_data[6].a;
  float nl = length(a_nrm);
  vec3 nn = (nl > 1e-8) ? (a_nrm / nl) : vec3(0.0);
  vec3 vd = u_data[4].xyz - a_pos;
  float vl = length(vd);
  vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);
  float metal = clamp(u_data[7].x, 0.0, 1.0);
  float sm = clamp(1.0 - u_data[7].y, 0.0, 1.0);
  float shininess = 4.0 + 124.0 * sm * sm;
  float diffFactor = 1.0 - 0.5 * metal;
  vec3 specTint = vec3(1.0) + (baseRgb - vec3(1.0)) * metal;
  vec3 lit = baseRgb * (u_data[5].rgb * u_data[5].w);
  for (int i = 0; i < 4; i++) {
    int b = 9 + i * 4;
    lit += evalLight(a_pos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u_data[7].z, u_data[b], u_data[b+1], u_data[b+2], u_data[b+3]);
  }
  lit += u_data[8].rgb * u_data[7].w;
  v_col = vec4(clamp(lit, 0.0, 1.0), clamp(baseA, 0.0, 1.0));
}`;

const GLSL_VS_2D = `#version 300 es
precision highp float;
layout(location=0) in vec2 a_pos;
layout(location=1) in vec2 a_uv;
layout(location=2) in vec4 a_col;
uniform vec2 u_viewport;
out vec2 v_uv;
out vec4 v_col;
void main() {
  float nx = (a_pos.x / u_viewport.x) * 2.0 - 1.0;
  float ny = 1.0 - (a_pos.y / u_viewport.y) * 2.0;
  gl_Position = vec4(nx, ny, 0.0, 1.0);
  v_uv = a_uv;
  v_col = a_col;
}`;

const GLSL_FS = `#version 300 es
precision mediump float;
in vec2 v_uv;
in vec4 v_col;
uniform sampler2D u_tex;
out vec4 o_col;
void main() {
  o_col = texture(u_tex, v_uv) * v_col;
  if (o_col.a <= 0.0) discard;
}`;

function makeMemViews(memory) {
  let buf = null, u8 = null, u32 = null, i32 = null, f32 = null;
  return () => {
    if (memory.buffer !== buf) {
      buf = memory.buffer;
      u8 = new Uint8Array(buf);
      u32 = new Uint32Array(buf);
      i32 = new Int32Array(buf);
      f32 = new Float32Array(buf);
    }
    return { buf, u8, u32, i32, f32 };
  };
}

function inRange(first, count, limit) {
  return first >= 0 && count >= 0 && first <= limit && count <= limit - first;
}

function validTexDims(tw, th, off, totalBytes) {
  if (tw <= 0 || th <= 0 || tw > 4096 || th > 4096) return false;
  const n = tw * th * 4;
  return inRange(off, n, totalBytes);
}

function allocScratch(e) {
  const allocated = [];
  const must = (k, bytes) => {
    const p = e.blood_alloc(bytes, 16) >>> 0;
    if (!p) {
      for (const blk of allocated) e.blood_free(blk.p, blk.bytes);
      throw new Error(`blood_alloc failed for ${k}`);
    }
    allocated.push({ p, bytes });
    return p;
  };
  return {
    v3: must("v3", MAX_V3 * 36),
    i3: must("i3", MAX_I3 * 4),
    c3: must("c3", MAX_C3 * 16),
    u3: must("u3", UNIFORMS_3D_BYTES),
    v2: must("v2", MAX_V2 * 20),
    i2: must("i2", MAX_I2 * 4),
    c2: must("c2", MAX_C2 * 16),
    tex: must("tex", TEX_BYTES),
    desc: must("desc", FRAME_DESC_BYTES),
  };
}

function freeScratch(e, p) {
  e.blood_free(p.v3, MAX_V3 * 36);
  e.blood_free(p.i3, MAX_I3 * 4);
  e.blood_free(p.c3, MAX_C3 * 16);
  e.blood_free(p.u3, UNIFORMS_3D_BYTES);
  e.blood_free(p.v2, MAX_V2 * 20);
  e.blood_free(p.i2, MAX_I2 * 4);
  e.blood_free(p.c2, MAX_C2 * 16);
  e.blood_free(p.tex, TEX_BYTES);
  e.blood_free(p.desc, FRAME_DESC_BYTES);
}

function readDesc(mem, ptr) {
  const u = new Uint32Array(mem.buffer, ptr, 12);
  return {
    v2Count: u[0], i2Count: u[1], c2Count: u[2],
    v3Count: u[3], i3Count: u[4], c3Count: u[5],
    texW: u[6], texH: u[7], clearRgba: u[8],
    width: u[9], height: u[10],
  };
}

function unpackClear(c) {
  return {
    r: (c & 255) / 255,
    g: ((c >>> 8) & 255) / 255,
    b: ((c >>> 16) & 255) / 255,
    a: ((c >>> 24) & 255) / 255,
  };
}

async function createWebGpuBackend(canvas, width, height) {
  if (!navigator.gpu) return null;
  const adapter = await navigator.gpu.requestAdapter();
  if (!adapter) return null;
  const device = await adapter.requestDevice();
  const ctx = canvas.getContext("webgpu");
  if (!ctx) { device.destroy(); return null; }
  const format = navigator.gpu.getPreferredCanvasFormat();
  ctx.configure({ device, format, alphaMode: "opaque" });

  const mod3 = device.createShaderModule({ code: WGSL_3D });
  const mod2 = device.createShaderModule({ code: WGSL_2D });
  const bgl3 = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: {} },
      { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: {} },
    ],
  });
  const bgl2 = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: {} },
      { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: {} },
    ],
  });

  const blendAlpha = {
    color: { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha", operation: "add" },
    alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" },
  };
  const pipe3d = device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bgl3] }),
    vertex: {
      module: mod3,
      entryPoint: "vs_3d",
      buffers: [{
        arrayStride: 36,
        attributes: [
          { shaderLocation: 0, offset: 0, format: "float32x3" },
          { shaderLocation: 1, offset: 12, format: "float32x3" },
          { shaderLocation: 2, offset: 24, format: "float32x2" },
          { shaderLocation: 3, offset: 32, format: "uint32" },
        ],
      }],
    },
    fragment: { module: mod3, entryPoint: "fs_main", targets: [{ format, blend: blendAlpha }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
    depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
  });
  const pipe2d = device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bgl2] }),
    vertex: {
      module: mod2,
      entryPoint: "vs_2d",
      buffers: [{
        arrayStride: 20,
        attributes: [
          { shaderLocation: 0, offset: 0, format: "float32x2" },
          { shaderLocation: 1, offset: 8, format: "float32x2" },
          { shaderLocation: 2, offset: 16, format: "uint32" },
        ],
      }],
    },
    fragment: { module: mod2, entryPoint: "fs_main", targets: [{ format, blend: blendAlpha }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
  });

  const vb3 = device.createBuffer({ size: MAX_V3 * 36, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  const ib3 = device.createBuffer({ size: MAX_I3 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
  const ub3 = device.createBuffer({ size: UNIFORMS_3D_BYTES, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const vb2 = device.createBuffer({ size: MAX_V2 * 20, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  const ib2 = device.createBuffer({ size: MAX_I2 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
  const ub2 = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const depthTex = device.createTexture({ size: [width, height], format: "depth24plus", usage: GPUTextureUsage.RENDER_ATTACHMENT });
  const sampler = device.createSampler({ magFilter: "nearest", minFilter: "nearest", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
  const whiteTex = device.createTexture({ size: [1, 1], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
  device.queue.writeTexture({ texture: whiteTex }, new Uint8Array([255, 255, 255, 255]), { bytesPerRow: 4 }, [1, 1]);
  const checkerTex = device.createTexture({ size: [TEX_W, TEX_H], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });

  const bg3White = device.createBindGroup({ layout: bgl3, entries: [{ binding: 0, resource: { buffer: ub3 } }, { binding: 1, resource: sampler }, { binding: 2, resource: whiteTex.createView() }] });
  const bg3Tex = device.createBindGroup({ layout: bgl3, entries: [{ binding: 0, resource: { buffer: ub3 } }, { binding: 1, resource: sampler }, { binding: 2, resource: checkerTex.createView() }] });
  const bg2White = device.createBindGroup({ layout: bgl2, entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampler }, { binding: 2, resource: whiteTex.createView() }] });
  const bg2Tex = device.createBindGroup({ layout: bgl2, entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampler }, { binding: 2, resource: checkerTex.createView() }] });

  return {
    name: "webgpu",
    render(e, p, tick) {
      const ok = e.fletch_web_build_gpu_scene(width, height, tick >>> 0, p.v3, MAX_V3, p.i3, MAX_I3, p.c3, MAX_C3, p.u3, p.v2, MAX_V2, p.i2, MAX_I2, p.c2, MAX_C2, p.tex, TEX_BYTES, p.desc);
      if (!ok) return;
      const d = readDesc(e.memory, p.desc);
      device.queue.writeTexture({ texture: checkerTex }, new Uint8Array(e.memory.buffer, p.tex, TEX_BYTES), { bytesPerRow: TEX_W * 4 }, [TEX_W, TEX_H]);
      if (d.v3Count > 0) device.queue.writeBuffer(vb3, 0, new Uint8Array(e.memory.buffer, p.v3, d.v3Count * 36));
      if (d.i3Count > 0) device.queue.writeBuffer(ib3, 0, new Uint8Array(e.memory.buffer, p.i3, d.i3Count * 4));
      device.queue.writeBuffer(ub3, 0, new Uint8Array(e.memory.buffer, p.u3, UNIFORMS_3D_BYTES));
      if (d.v2Count > 0) device.queue.writeBuffer(vb2, 0, new Uint8Array(e.memory.buffer, p.v2, d.v2Count * 20));
      if (d.i2Count > 0) device.queue.writeBuffer(ib2, 0, new Uint8Array(e.memory.buffer, p.i2, d.i2Count * 4));
      device.queue.writeBuffer(ub2, 0, new Float32Array([width, height, 0, 0]));

      const enc = device.createCommandEncoder();
      const view = ctx.getCurrentTexture().createView();
      const pass3 = enc.beginRenderPass({
        colorAttachments: [{ view, loadOp: "clear", storeOp: "store", clearValue: unpackClear(d.clearRgba) }],
        depthStencilAttachment: { view: depthTex.createView(), depthLoadOp: "clear", depthStoreOp: "store", depthClearValue: 1.0 },
      });
      pass3.setPipeline(pipe3d);
      pass3.setVertexBuffer(0, vb3);
      pass3.setIndexBuffer(ib3, "uint32");
      const c3 = new Uint32Array(e.memory.buffer, p.c3, d.c3Count * 4);
      for (let i = 0; i < d.c3Count; i++) {
        pass3.setBindGroup(0, c3[i * 4 + 3] !== 0 ? bg3Tex : bg3White);
        pass3.drawIndexed(c3[i * 4 + 1], 1, c3[i * 4], 0, 0);
      }
      pass3.end();

      const pass2 = enc.beginRenderPass({
        colorAttachments: [{ view, loadOp: "load", storeOp: "store" }],
      });
      pass2.setPipeline(pipe2d);
      pass2.setVertexBuffer(0, vb2);
      pass2.setIndexBuffer(ib2, "uint32");
      const c2 = new Uint32Array(e.memory.buffer, p.c2, d.c2Count * 4);
      for (let i = 0; i < d.c2Count; i++) {
        pass2.setBindGroup(0, c2[i * 4 + 3] !== 0 ? bg2Tex : bg2White);
        pass2.drawIndexed(c2[i * 4 + 1], 1, c2[i * 4], 0, 0);
      }
      pass2.end();
      device.queue.submit([enc.finish()]);
    },
    dispose() {
      vb3.destroy(); ib3.destroy(); ub3.destroy();
      vb2.destroy(); ib2.destroy(); ub2.destroy();
      depthTex.destroy(); whiteTex.destroy(); checkerTex.destroy();
      device.destroy();
    },
  };
}

function compileGlProgram(gl, vsSrc, fsSrc) {
  const vs = gl.createShader(gl.VERTEX_SHADER);
  gl.shaderSource(vs, vsSrc); gl.compileShader(vs);
  if (!gl.getShaderParameter(vs, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(vs));
  const fs = gl.createShader(gl.FRAGMENT_SHADER);
  gl.shaderSource(fs, fsSrc); gl.compileShader(fs);
  if (!gl.getShaderParameter(fs, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(fs));
  const prog = gl.createProgram();
  gl.attachShader(prog, vs); gl.attachShader(prog, fs); gl.linkProgram(prog);
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog));
  gl.deleteShader(vs); gl.deleteShader(fs);
  return prog;
}

function createWebGl2Backend(canvas, width, height) {
  const gl = canvas.getContext("webgl2", { antialias: false, depth: true });
  if (!gl) return null;
  const prog3 = compileGlProgram(gl, GLSL_VS_3D, GLSL_FS);
  const prog2 = compileGlProgram(gl, GLSL_VS_2D, GLSL_FS);
  const uDataLoc = gl.getUniformLocation(prog3, "u_data");
  const uTex3Loc = gl.getUniformLocation(prog3, "u_tex");
  const uVpLoc = gl.getUniformLocation(prog2, "u_viewport");
  const uTex2Loc = gl.getUniformLocation(prog2, "u_tex");

  const vao3 = gl.createVertexArray();
  const vb3 = gl.createBuffer();
  const ib3 = gl.createBuffer();
  gl.bindVertexArray(vao3);
  gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
  gl.bufferData(gl.ARRAY_BUFFER, MAX_V3 * 36, gl.DYNAMIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, 36, 24);
  gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 36, 32);
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, MAX_I3 * 4, gl.DYNAMIC_DRAW);

  const vao2 = gl.createVertexArray();
  const vb2 = gl.createBuffer();
  const ib2 = gl.createBuffer();
  gl.bindVertexArray(vao2);
  gl.bindBuffer(gl.ARRAY_BUFFER, vb2);
  gl.bufferData(gl.ARRAY_BUFFER, MAX_V2 * 20, gl.DYNAMIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 20, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 20, 8);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, 16);
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib2);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, MAX_I2 * 4, gl.DYNAMIC_DRAW);
  gl.bindVertexArray(null);

  function mkTex(tw, th, bytes) {
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, tw, th, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes);
    return t;
  }
  const whiteTex = mkTex(1, 1, new Uint8Array([255, 255, 255, 255]));
  const checkerTex = mkTex(TEX_W, TEX_H, new Uint8Array(TEX_BYTES));

  return {
    name: "webgl2",
    render(e, p, tick) {
      const ok = e.fletch_web_build_gpu_scene(width, height, tick >>> 0, p.v3, MAX_V3, p.i3, MAX_I3, p.c3, MAX_C3, p.u3, p.v2, MAX_V2, p.i2, MAX_I2, p.c2, MAX_C2, p.tex, TEX_BYTES, p.desc);
      if (!ok) return;
      const d = readDesc(e.memory, p.desc);
      const c = unpackClear(d.clearRgba);
      gl.viewport(0, 0, width, height);
      gl.enable(gl.BLEND);
      gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      gl.clearColor(c.r, c.g, c.b, c.a);
      gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, checkerTex);
      gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, TEX_W, TEX_H, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(e.memory.buffer, p.tex, TEX_BYTES));

      gl.enable(gl.DEPTH_TEST);
      gl.depthFunc(gl.LESS);
      gl.useProgram(prog3);
      gl.uniform4fv(uDataLoc, new Float32Array(e.memory.buffer, p.u3, 100));
      gl.uniform1i(uTex3Loc, 0);
      gl.bindVertexArray(vao3);
      gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
      if (d.v3Count > 0) gl.bufferSubData(gl.ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, p.v3, d.v3Count * 36));
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);
      if (d.i3Count > 0) gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, p.i3, d.i3Count * 4));
      const c3 = new Uint32Array(e.memory.buffer, p.c3, d.c3Count * 4);
      for (let i = 0; i < d.c3Count; i++) {
        gl.bindTexture(gl.TEXTURE_2D, c3[i * 4 + 3] !== 0 ? checkerTex : whiteTex);
        gl.drawElements(gl.TRIANGLES, c3[i * 4 + 1], gl.UNSIGNED_INT, c3[i * 4] * 4);
      }

      gl.disable(gl.DEPTH_TEST);
      gl.useProgram(prog2);
      gl.uniform2f(uVpLoc, width, height);
      gl.uniform1i(uTex2Loc, 0);
      gl.bindVertexArray(vao2);
      gl.bindBuffer(gl.ARRAY_BUFFER, vb2);
      if (d.v2Count > 0) gl.bufferSubData(gl.ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, p.v2, d.v2Count * 20));
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib2);
      if (d.i2Count > 0) gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, p.i2, d.i2Count * 4));
      const c2 = new Uint32Array(e.memory.buffer, p.c2, d.c2Count * 4);
      for (let i = 0; i < d.c2Count; i++) {
        gl.bindTexture(gl.TEXTURE_2D, c2[i * 4 + 3] !== 0 ? checkerTex : whiteTex);
        gl.drawElements(gl.TRIANGLES, c2[i * 4 + 1], gl.UNSIGNED_INT, c2[i * 4] * 4);
      }
      gl.bindVertexArray(null);
    },
    dispose() {
      gl.deleteProgram(prog3); gl.deleteProgram(prog2);
      gl.deleteBuffer(vb3); gl.deleteBuffer(ib3); gl.deleteVertexArray(vao3);
      gl.deleteBuffer(vb2); gl.deleteBuffer(ib2); gl.deleteVertexArray(vao2);
      gl.deleteTexture(whiteTex);
      gl.deleteTexture(checkerTex);
    },
  };
}

function createCanvas2dBackend(canvas, width, height, e) {
  const ctx = canvas.getContext("2d");
  const byteLen = width * height * 4;
  let fbPtr = e.blood_alloc(byteLen, 16) >>> 0;
  if (!fbPtr) throw new Error("blood_alloc failed for framebuffer");
  return {
    name: "canvas2d",
    render(_e, _p, tick) {
      e.fletch_web_render_demo_rgba(width, height, tick >>> 0, fbPtr, byteLen);
      const view = new Uint8ClampedArray(e.memory.buffer, fbPtr, byteLen);
      ctx.putImageData(new ImageData(new Uint8ClampedArray(view), width, height), 0, 0);
    },
    dispose() {
      if (fbPtr) { e.blood_free(fbPtr, byteLen); fbPtr = 0; }
    },
  };
}

export function createAudioStreamer(getAudioCtx, renderInterleavedFn, fallbackFn, onAudioStop = null) {
  let node = null;
  let loadedCtx = null;
  let loadingCtx = null;
  let loadPromise = null;
  let startPromise = null;
  let active = false;
  let disposed = false;
  let epoch = 0;
  let activeRate = 48000;
  let consecutiveErrors = 0;
  const chunkFrames = 4096;

  let fellBack = false;
  let activeFallbackRate = 48000;
  let activeCtxRef = null;
  function stop(isDispose = false) {
    epoch += 1;
    active = false;
    consecutiveErrors = 0;
    if (isDispose) disposed = true;
    startPromise = null;
    if (node) {
      const old = node;
      node = null;
      old.port.onmessage = null;
      old.onprocessorerror = null;
      try { old.port.postMessage({ type: "stop" }); } catch {}
      try { old.disconnect(); } catch {}
    }
    if (isDispose) {
      activeCtxRef = null;
      loadedCtx = null;
      loadingCtx = null;
      loadPromise = null;
    } else if (typeof onAudioStop === "function") {
      try { onAudioStop(); } catch {}
    }
  }
  function triggerFallback(rateHint) {
    if (fellBack || disposed) return;
    if (activeCtxRef && activeCtxRef.state === "closed") return;
    fellBack = true;
    try {
      fallbackFn(Math.round(rateHint || activeFallbackRate || 48000));
    } catch {}
  }

  function pushChunk(sampleRate) {
    if (!node || !active || disposed) return false;
    let interleaved = null;
    try {
      interleaved = renderInterleavedFn(chunkFrames, sampleRate);
    } catch {
      consecutiveErrors += 1;
      if (consecutiveErrors >= 4) { const r = activeRate; stop(false); triggerFallback(r); return false; }
      try { node.port.postMessage({ type: "nack" }); } catch {
        const r = activeRate; stop(false); triggerFallback(r); return false;
      }
      return false;
    }
    if (!interleaved || interleaved.length < chunkFrames * 2) {
      consecutiveErrors += 1;
      if (consecutiveErrors >= 4) { const r = activeRate; stop(false); triggerFallback(r); return false; }
      try { node.port.postMessage({ type: "nack" }); } catch {
        const r = activeRate; stop(false); triggerFallback(r); return false;
      }
      return false;
    }
    consecutiveErrors = 0;
    const left = new Float32Array(chunkFrames);
    const right = new Float32Array(chunkFrames);
    for (let i = 0; i < chunkFrames; i++) {
      left[i] = interleaved[i * 2];
      right[i] = interleaved[i * 2 + 1];
    }
    try {
      node.port.postMessage({ type: "push", left, right }, [left.buffer, right.buffer]);
      return true;
    } catch {
      // Clear worklet needPending latch immediately via stop+fallback so audio never stalls silent (B01).
      const r = activeRate;
      stop(false);
      triggerFallback(r);
      return false;
    }
  }

  function ensureModule(ctx) {
    if (loadedCtx === ctx) return Promise.resolve();
    if (loadPromise && loadingCtx === ctx) return loadPromise;
    loadingCtx = ctx;
    const p = ctx.audioWorklet
      .addModule(new URL("./audio_worklet.js", import.meta.url).href)
      .then(() => { if (!disposed) loadedCtx = ctx; })
      .finally(() => {
        if (loadPromise === p) {
          loadPromise = null;
          loadingCtx = null;
        }
      });
    loadPromise = p;
    return p;
  }

  return {
    isStreaming: () => active,
    start(sampleRate = 48000) {
      if (disposed) return Promise.resolve(false);
      if (active) return Promise.resolve(true);
      if (startPromise) return startPromise;
      const myEpoch = ++epoch;
      consecutiveErrors = 0;
      fellBack = false;
      let run = null;
      run = (async () => {
        try {
          const ctx = getAudioCtx(sampleRate);
          activeCtxRef = ctx;
          if (!ctx || ctx.state === "closed") return false;
          if ((ctx.state === "suspended" || ctx.state === "interrupted") && typeof ctx.resume === "function") {
            await ctx.resume();
          }
          if (myEpoch !== epoch || disposed || ctx.state === "closed") return false;
          if (!ctx.audioWorklet || typeof AudioWorkletNode !== "function") {
            triggerFallback(ctx.sampleRate || sampleRate);
            return false;
          }
          try {
            await ensureModule(ctx);
          } catch {
            if (myEpoch === epoch && !disposed && ctx.state !== "closed") {
              triggerFallback(ctx.sampleRate || sampleRate);
            }
            return false;
          }
          if (myEpoch !== epoch || disposed || ctx.state === "closed") return false;
          let created = null;
          try {
            created = new AudioWorkletNode(ctx, "fletch-audio-processor", {
              numberOfInputs: 0,
              numberOfOutputs: 1,
              outputChannelCount: [2],
            });
          } catch {
            if (myEpoch === epoch && !disposed && ctx.state !== "closed") {
              triggerFallback(ctx.sampleRate || sampleRate);
            }
            return false;
          }
          if (myEpoch !== epoch || disposed || ctx.state === "closed") {
            try { created.port.postMessage({ type: "stop" }); } catch {}
            try { created.disconnect(); } catch {}
            return false;
          }
          activeRate = Math.round(ctx.sampleRate || sampleRate);
          activeFallbackRate = activeRate;
          created.onprocessorerror = () => {
            if (myEpoch !== epoch || disposed) return;
            const r = activeRate;
            stop(false);
            triggerFallback(r);
          };
          node = created;
          active = true;
          node.port.onmessage = (ev) => {
            if (ev.data && ev.data.type === "need" && active && !disposed) {
              pushChunk(activeRate);
            }
          };
          try {
            node.connect(ctx.destination);
            if (!pushChunk(activeRate) || !pushChunk(activeRate) || !active) {
              if (active) { const r = activeRate; stop(false); triggerFallback(r); }
              return false;
            }
          } catch {
            const r = activeRate;
            stop(false);
            triggerFallback(r);
            return false;
          }
          return true;
        } finally {
          if (startPromise === run) startPromise = null;
        }
      })();
      startPromise = run;
      return run;
    },
    stop,
  };
}

export async function mountFletchWeb({
  wasmUrl,
  canvas,
  width = 320,
  height = 240,
  preferredBackend = "auto",
  onAudioStop = null,
}) {
  const res = await fetch(wasmUrl);
  if (!res.ok) throw new Error(`fetch ${wasmUrl} failed (${res.status})`);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const scratch = allocScratch(e);

  let backend = null;
  try {
    if (preferredBackend === "auto" || preferredBackend === "webgpu") {
      backend = await createWebGpuBackend(canvas, width, height);
      if (!backend && preferredBackend === "webgpu") throw new Error("WebGPU requested but unavailable");
    }
    if (!backend && (preferredBackend === "auto" || preferredBackend === "webgl2")) {
      backend = createWebGl2Backend(canvas, width, height);
      if (!backend && preferredBackend === "webgl2") throw new Error("WebGL2 requested but unavailable");
    }
    if (!backend && (preferredBackend === "auto" || preferredBackend === "canvas2d")) {
      backend = createCanvas2dBackend(canvas, width, height, e);
    }
    if (!backend) throw new Error(`requested backend "${preferredBackend}" unavailable`);
  } catch (err) {
    freeScratch(e, scratch);
    throw err;
  }

  const inputState = { keys: new Set(), mouseX: 0, mouseY: 0, mouseDown: false, touchDown: false, gamepads: [], touches: new Map() };
  const onKeyDown = (ev) => inputState.keys.add(ev.code);
  const onKeyUp = (ev) => inputState.keys.delete(ev.code);
  const onBlur = () => { inputState.keys.clear(); inputState.mouseDown = false; inputState.touchDown = false; inputState.touches.clear(); };
  const onMouseMove = (ev) => {
    const r = canvas.getBoundingClientRect();
    inputState.mouseX = ev.clientX - r.left;
    inputState.mouseY = ev.clientY - r.top;
  };
  const onMouseDown = () => { inputState.mouseDown = true; };
  const onMouseUp = () => { inputState.mouseDown = false; };
  const updateTouches = (ev, active) => {
    const r = canvas.getBoundingClientRect();
    const list = ev.changedTouches || [];
    for (let i = 0; i < list.length; i++) {
      const t = list[i];
      if (!active) {
        inputState.touches.delete(t.identifier);
      } else if (inputState.touches.has(t.identifier) || inputState.touches.size < 10) {
        const tx = t.clientX - r.left;
        const ty = t.clientY - r.top;
        inputState.touches.set(t.identifier, { id: t.identifier | 0, x: Number.isFinite(tx) ? tx : 0, y: Number.isFinite(ty) ? ty : 0 });
      }
    }
    const first = inputState.touches.values().next().value;
    if (first) {
      inputState.mouseX = first.x;
      inputState.mouseY = first.y;
    }
    inputState.touchDown = inputState.touches.size > 0;
  };
  const onTouchStart = (ev) => { if (ev.cancelable) ev.preventDefault(); updateTouches(ev, true); };
  const onTouchMove = (ev) => { if (ev.cancelable) ev.preventDefault(); updateTouches(ev, true); };
  const onTouchEnd = (ev) => { updateTouches(ev, false); };
  const onTouchCancel = (ev) => { updateTouches(ev, false); };
  window.addEventListener("keydown", onKeyDown);
  window.addEventListener("keyup", onKeyUp);
  window.addEventListener("blur", onBlur);
  canvas.addEventListener("mousemove", onMouseMove);
  canvas.addEventListener("mousedown", onMouseDown);
  window.addEventListener("mouseup", onMouseUp);
  canvas.addEventListener("touchstart", onTouchStart, { passive: false });
  canvas.addEventListener("touchmove", onTouchMove, { passive: false });
  canvas.addEventListener("touchend", onTouchEnd);
  canvas.addEventListener("touchcancel", onTouchCancel);

  let tick = 0;
  let rafId = 0;
  let audioCtx = null;
  let disposed = false;
  let tonePhase = 0;

  function renderFrame() {
    if (disposed) return;
    if (typeof navigator.getGamepads === "function") {
      inputState.gamepads = Array.from(navigator.getGamepads()).filter(Boolean);
    }
    backend.render(e, scratch, tick >>> 0);
    if (disposed) return;
    tick = (tick + 1) >>> 0;
    rafId = requestAnimationFrame(renderFrame);
  }

  function mixTestToneInterleaved(frames = 4096, sampleRate = 48000, freqHz = 440, continuous = false) {
    if (disposed) return null;
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const pcmPtr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!pcmPtr) throw new Error("blood_alloc failed for PCM buffer");
    try {
      if (continuous && typeof e.fletch_web_mix_sine_stereo_phase === "function") {
        tonePhase = e.fletch_web_mix_sine_stereo_phase(sampleRate, freqHz, tonePhase, pcmPtr, floats);
      } else {
        e.fletch_web_mix_sine_stereo(sampleRate, freqHz, pcmPtr, floats);
      }
      return new Float32Array(new Float32Array(e.memory.buffer, pcmPtr, floats));
    } finally {
      e.blood_free(pcmPtr, pcmBytes);
    }
  }

  function playTestTone(freqHz = 440, sampleRate = 48000, frames = 4800) {
    if (disposed) return;
    if (!audioCtx) audioCtx = new AudioContext({ sampleRate });
    const interleaved = mixTestToneInterleaved(frames, sampleRate, freqHz, false);
    if (!interleaved) return;
    const buf = audioCtx.createBuffer(2, frames, sampleRate);
    const left = buf.getChannelData(0);
    const right = buf.getChannelData(1);
    for (let i = 0; i < frames; i++) {
      left[i] = interleaved[i * 2];
      right[i] = interleaved[i * 2 + 1];
    }
    const src = audioCtx.createBufferSource();
    src.buffer = buf;
    src.connect(audioCtx.destination);
    src.start();
  }

  const audioStreamer = createAudioStreamer(
    (sr) => {
      if (!audioCtx) audioCtx = new AudioContext({ sampleRate: sr });
      return audioCtx;
    },
    (frames, sr) => mixTestToneInterleaved(frames, sr, 440, true),
    (sr) => playTestTone(440, sr, 4800),
    onAudioStop,
  );

  const dispose = () => {
    if (disposed) return;
    disposed = true;
    cancelAnimationFrame(rafId);
    audioStreamer.stop(true);
    window.removeEventListener("keydown", onKeyDown);
    window.removeEventListener("keyup", onKeyUp);
    window.removeEventListener("blur", onBlur);
    canvas.removeEventListener("mousemove", onMouseMove);
    canvas.removeEventListener("mousedown", onMouseDown);
    window.removeEventListener("mouseup", onMouseUp);
    canvas.removeEventListener("touchstart", onTouchStart);
    canvas.removeEventListener("touchmove", onTouchMove);
    canvas.removeEventListener("touchend", onTouchEnd);
    canvas.removeEventListener("touchcancel", onTouchCancel);
    backend.dispose();
    freeScratch(e, scratch);
    if (audioCtx) { try { Promise.resolve(audioCtx.close()).catch(() => {}); } catch {} audioCtx = null; }
  };
  try {
    renderFrame();
  } catch (err) {
    dispose();
    throw err;
  }
  return {
    backend: backend.name,
    input: inputState,
    playTestTone,
    startAudioStream: (sr = 48000) => audioStreamer.start(sr),
    stopAudioStream: () => { tonePhase = 0; audioStreamer.stop(); },
    isAudioStreaming: () => audioStreamer.isStreaming(),
    dispose,
  };
}

// =====================================================================
// M10 Interactive Wasm32 Game Runtime (multi-material 3D + dynamic textures)
// =====================================================================

const NEB_INPUT_BYTES = 32;

const COMPACT_DEMO_LIMITS = {
  maxV3: 16384, maxI3: 49152, maxD3: 64, maxU3: 64,
  maxV2: 8192, maxI2: 24576, maxD2: 128,
  maxTd: 32, maxTp: 262144,
  maxSd3: 32, maxD3x: 64, maxInst: 64,
  maxD2x: 128, maxRtd: 8, maxPfx: 16,
};

function allocNebulaScratch(e) {
  const allocated = [];
  const must = (bytes) => {
    const p = e.blood_alloc(bytes, 16) >>> 0;
    if (!p) throw new Error(`blood_alloc(${bytes}) failed`);
    allocated.push({ p, bytes });
    return { p, bytes };
  };
  try {
    const stateBytes = e.nebula_web_state_bytes() >>> 0;
    const state = must(stateBytes);
    const input = must(NEB_INPUT_BYTES);
    const m15 = allocM15Scratch(e, COMPACT_DEMO_LIMITS);
    return { state, input, ...m15 };
  } catch (err) {
    for (const blk of allocated) e.blood_free(blk.p, blk.bytes);
    throw err;
  }
}

function freeNebulaScratch(e, s) {
  for (const k of Object.keys(s)) {
    if (s[k] && s[k].p) e.blood_free(s[k].p, s[k].bytes);
  }
}

function readSceneHdr(memory, ptr) {
  const u = new Uint32Array(memory.buffer, ptr, 16);
  return {
    v3Count: u[0], i3Count: u[1], d3Count: u[2], u3Count: u[3],
    v2Count: u[4], i2Count: u[5], d2Count: u[6],
    texCount: u[7], texBytes: u[8], clearRgba: u[9],
    width: u[10], height: u[11],
    score: u[12], shieldPct: u[13], camMode: u[14], dspPreset: u[15],
  };
}

function callNebulaFrame(e, s, dt, width, height) {
  const lim = s.lim || M15_DEFAULT_LIMITS;
  return e.nebula_web_frame(
    s.state.p, s.input.p, dt, width >>> 0, height >>> 0,
    s.v3.p, lim.maxV3, s.i3.p, lim.maxI3, s.d3.p, lim.maxD3, s.u3.p, lim.maxU3,
    s.v2.p, lim.maxV2, s.i2.p, lim.maxI2, s.d2.p, lim.maxD2,
    s.td.p, lim.maxTd, s.tp.p, lim.maxTp, s.hdr.p,
    s.sd3.p, lim.maxSd3, s.d3x.p, lim.maxD3x, s.inst.p, lim.maxInst,
    s.d2x.p, lim.maxD2x, s.rtd.p, lim.maxRtd, s.pfx.p, lim.maxPfx,
    s.env.p, s.sky.p, s.ehdr.p,
  ) >>> 0;
}

export async function mountNebulaWeb({
  wasmUrl,
  canvas,
  width = 640,
  height = 480,
  preferredBackend = "auto",
  onFrame = null,
  onAudioStop = null,
}) {
  const res = await fetch(wasmUrl);
  if (!res.ok) throw new Error(`fetch ${wasmUrl} failed (${res.status})`);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const s = allocNebulaScratch(e);
  let backend = null;
  try {
    e.nebula_web_init(42, s.state.p);
    if (preferredBackend === "auto" || preferredBackend === "webgpu") {
      backend = await createM15WebGpuBackend(canvas, width, height);
      if (!backend && preferredBackend === "webgpu") throw new Error("WebGPU requested but unavailable for nebula_drift_web");
    }
    if (!backend && (preferredBackend === "auto" || preferredBackend === "webgl2")) {
      backend = createM15WebGl2Backend(canvas, width, height);
      if (!backend && preferredBackend === "webgl2") throw new Error("WebGL2 requested but unavailable for nebula_drift_web");
    }
    if (!backend) throw new Error("neither WebGPU nor WebGL2 available for nebula_drift_web");
  } catch (err) {
    freeNebulaScratch(e, s);
    throw err;
  }

  let keyMask = 0;
  let pressedMask = 0;
  const keyBit = (code) => {
    switch (code) {
      case "KeyA": case "ArrowLeft": return 1;
      case "KeyD": case "ArrowRight": return 2;
      case "KeyW": case "ArrowUp": return 4;
      case "KeyS": case "ArrowDown": return 8;
      case "Space": return 16;
      case "KeyC": return 32;
      case "KeyF": return 64;
      case "KeyR": return 128;
      default: return 0;
    }
  };
  const onKeyDown = (ev) => {
    if (ev.metaKey || ev.ctrlKey || ev.altKey) return;
    const b = keyBit(ev.code);
    if (b) {
      if ((keyMask & b) === 0) pressedMask |= b;
      keyMask |= b;
      if (ev.code.startsWith("Arrow") || ev.code === "Space") ev.preventDefault();
    }
  };
  const onKeyUp = (ev) => {
    const b = keyBit(ev.code);
    if (b) keyMask &= ~b;
  };
  const onBlur = () => {
    keyMask = 0;
    pressedMask = 0;
    touchDown = false;
    touchSteerMask = 0;
  };
  let touchDown = false;
  let touchSteerMask = 0;
  let touchX = 0;
  let touchY = 0;
  const onNebTouch = (ev, active) => {
    if (ev.cancelable) ev.preventDefault();
    const r = canvas.getBoundingClientRect();
    const t = ev.touches && ev.touches.length > 0 ? ev.touches[0] : null;
    if (t && (active || ev.touches.length > 0)) {
      touchDown = true;
      const tx = t.clientX - r.left;
      const ty = t.clientY - r.top;
      touchX = Number.isFinite(tx) ? tx : 0;
      touchY = Number.isFinite(ty) ? ty : 0;
      const steer = Math.max(-1, Math.min(1, ((touchX / Math.max(r.width, 1)) * 2 - 1)));
      if (steer < -0.25) touchSteerMask = 1;
      else if (steer > 0.25) touchSteerMask = 2;
      else touchSteerMask = 0;
    } else {
      touchDown = false;
      touchSteerMask = 0;
    }
  };
  const onTouchStart = (ev) => onNebTouch(ev, true);
  const onTouchMove = (ev) => onNebTouch(ev, true);
  const onTouchEnd = (ev) => onNebTouch(ev, false);
  const onTouchCancel = (ev) => onNebTouch(ev, false);
  window.addEventListener("keydown", onKeyDown);
  window.addEventListener("keyup", onKeyUp);
  window.addEventListener("blur", onBlur);
  canvas.addEventListener("touchstart", onTouchStart, { passive: false });
  canvas.addEventListener("touchmove", onTouchMove, { passive: false });
  canvas.addEventListener("touchend", onTouchEnd);
  canvas.addEventListener("touchcancel", onTouchCancel);

  let lastTs = performance.now();
  let rafId = 0;
  let audioCtx = null;
  let getInputViews = null;
  let disposed = false;

  function stepFrame(ts) {
    if (disposed) return;
    const dt = Math.min(Math.max((ts - lastTs) / 1000, 0.004), 0.05);
    lastTs = ts;
    let gpX = 0, gpY = 0, gpBtns = 0;
    if (typeof navigator.getGamepads === "function") {
      const pads = navigator.getGamepads();
      const pad = pads ? Array.from(pads).find((p) => p && p.connected !== false) : null;
      if (pad) {
        gpX = Math.abs(pad.axes[0] || 0) > 0.15 ? pad.axes[0] : 0;
        gpY = Math.abs(pad.axes[1] || 0) > 0.15 ? pad.axes[1] : 0;
        if (pad.buttons[0] && pad.buttons[0].pressed) gpBtns |= 1;
      }
    }
    if (!getInputViews) getInputViews = makeMemViews(e.memory);
    const mv = getInputViews();
    const io = s.input.p >>> 2;
    mv.u32[io + 0] = (keyMask | touchSteerMask) >>> 0;
    mv.u32[io + 1] = pressedMask;
    mv.f32[io + 2] = touchX; mv.f32[io + 3] = touchY;
    mv.u32[io + 4] = touchDown ? 1 : 0;
    mv.f32[io + 5] = gpX; mv.f32[io + 6] = gpY;
    mv.u32[io + 7] = gpBtns;
    pressedMask = 0;

    if (callNebulaFrame(e, s, dt, width, height)) {
      const out = backend.renderPrepared(e, s);
      if (out && onFrame) onFrame(out.d);
    }
    if (disposed) return;
    rafId = requestAnimationFrame(stepFrame);
  }

  function mixMusicInterleaved(frames = 4096, sampleRate = 48000) {
    if (disposed) return null;
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const ptr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!ptr) return null;
    try {
      e.nebula_web_mix_audio(s.state.p, sampleRate, ptr, floats);
      return new Float32Array(new Float32Array(e.memory.buffer, ptr, floats));
    } finally {
      e.blood_free(ptr, pcmBytes);
    }
  }

  function playMusicSlice(frames = 24000, sampleRate = 48000) {
    if (disposed) return;
    if (!audioCtx) audioCtx = new AudioContext({ sampleRate });
    const pcm = mixMusicInterleaved(frames, sampleRate);
    if (!pcm) return;
    const buf = audioCtx.createBuffer(2, frames, sampleRate);
    const l = buf.getChannelData(0), r = buf.getChannelData(1);
    for (let i = 0; i < frames; i++) { l[i] = pcm[i * 2]; r[i] = pcm[i * 2 + 1]; }
    const src = audioCtx.createBufferSource();
    src.buffer = buf;
    src.connect(audioCtx.destination);
    src.start();
  }

  const audioStreamer = createAudioStreamer(
    (sr) => {
      if (!audioCtx) audioCtx = new AudioContext({ sampleRate: sr });
      return audioCtx;
    },
    (frames, sr) => mixMusicInterleaved(frames, sr),
    (sr) => playMusicSlice(24000, sr),
    onAudioStop,
  );

  const dispose = () => {
    if (disposed) return;
    disposed = true;
    cancelAnimationFrame(rafId);
    audioStreamer.stop(true);
    window.removeEventListener("keydown", onKeyDown);
    window.removeEventListener("keyup", onKeyUp);
    window.removeEventListener("blur", onBlur);
    canvas.removeEventListener("touchstart", onTouchStart);
    canvas.removeEventListener("touchmove", onTouchMove);
    canvas.removeEventListener("touchend", onTouchEnd);
    canvas.removeEventListener("touchcancel", onTouchCancel);
    backend.dispose();
    freeNebulaScratch(e, s);
    if (audioCtx) { try { Promise.resolve(audioCtx.close()).catch(() => {}); } catch {} audioCtx = null; }
  };
  try {
    stepFrame(lastTs);
  } catch (err) {
    dispose();
    throw err;
  }
  return {
    backend: backend.name,
    playMusicSlice,
    startAudioStream: (sr = 48000) => audioStreamer.start(sr),
    stopAudioStream: () => audioStreamer.stop(),
    isAudioStreaming: () => audioStreamer.isStreaming(),
    dispose,
  };
}

function allocTerraScratch(e) {
  const allocated = [];
  const must = (bytes) => {
    const p = e.blood_alloc(bytes, 16) >>> 0;
    if (!p) throw new Error(`blood_alloc(${bytes}) failed`);
    allocated.push({ p, bytes });
    return { p, bytes };
  };
  try {
    const stateBytes = e.terra_web_state_bytes() >>> 0;
    const state = must(stateBytes);
    const input = must(NEB_INPUT_BYTES);
    const m15 = allocM15Scratch(e, COMPACT_DEMO_LIMITS);
    return { state, input, ...m15 };
  } catch (err) {
    for (const blk of allocated) e.blood_free(blk.p, blk.bytes);
    throw err;
  }
}

function callTerraFrame(e, s, dt, width, height) {
  const lim = s.lim || M15_DEFAULT_LIMITS;
  return e.terra_web_frame(
    s.state.p, s.input.p, dt, width >>> 0, height >>> 0,
    s.v3.p, lim.maxV3, s.i3.p, lim.maxI3, s.d3.p, lim.maxD3, s.u3.p, lim.maxU3,
    s.v2.p, lim.maxV2, s.i2.p, lim.maxI2, s.d2.p, lim.maxD2,
    s.td.p, lim.maxTd, s.tp.p, lim.maxTp, s.hdr.p,
    s.sd3.p, lim.maxSd3, s.d3x.p, lim.maxD3x, s.inst.p, lim.maxInst,
    s.d2x.p, lim.maxD2x, s.rtd.p, lim.maxRtd, s.pfx.p, lim.maxPfx,
    s.env.p, s.sky.p, s.ehdr.p,
  ) >>> 0;
}

export async function mountTerraWeb({
  wasmUrl,
  canvas,
  width = 640,
  height = 480,
  preferredBackend = "auto",
  onFrame = null,
  onAudioStop = null,
}) {
  const res = await fetch(wasmUrl);
  if (!res.ok) throw new Error(`fetch ${wasmUrl} failed (${res.status})`);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const s = allocTerraScratch(e);
  let backend = null;
  try {
    e.terra_web_init(42, s.state.p);
    if (preferredBackend === "auto" || preferredBackend === "webgpu") {
      backend = await createM15WebGpuBackend(canvas, width, height);
      if (!backend && preferredBackend === "webgpu") throw new Error("WebGPU requested but unavailable for terra_bot_web");
    }
    if (!backend && (preferredBackend === "auto" || preferredBackend === "webgl2")) {
      backend = createM15WebGl2Backend(canvas, width, height);
      if (!backend && preferredBackend === "webgl2") throw new Error("WebGL2 requested but unavailable for terra_bot_web");
    }
    if (!backend) throw new Error("neither WebGPU nor WebGL2 available for terra_bot_web");
  } catch (err) {
    freeNebulaScratch(e, s);
    throw err;
  }

  let keyMask = 0;
  let pressedMask = 0;
  let prevGpCam = false;
  let prevGpShd = false;
  const keyBit = (code) => {
    switch (code) {
      case "KeyA": case "ArrowLeft": return 1;
      case "KeyD": case "ArrowRight": return 2;
      case "KeyW": case "ArrowUp": return 4;
      case "KeyS": case "ArrowDown": return 8;
      case "KeyQ": return 16;
      case "KeyE": return 32;
      case "KeyC": return 64;
      case "KeyH": return 128;
      case "KeyR": return 256;
      default: return 0;
    }
  };
  const onKeyDown = (ev) => {
    if (ev.metaKey || ev.ctrlKey || ev.altKey) return;
    const b = keyBit(ev.code);
    if (b) {
      if ((keyMask & b) === 0) pressedMask |= b;
      keyMask |= b;
      if (ev.code.startsWith("Arrow")) ev.preventDefault();
    }
  };
  const onKeyUp = (ev) => {
    const b = keyBit(ev.code);
    if (b) keyMask &= ~b;
  };
  const onBlur = () => {
    keyMask = 0;
    pressedMask = 0;
    tTouchDown = false;
  };
  let tTouchDown = false;
  let tTouchX = 0;
  let tTouchY = 0;
  const onTerraTouch = (ev, active) => {
    if (ev.cancelable) ev.preventDefault();
    const r = canvas.getBoundingClientRect();
    const t = ev.touches && ev.touches.length > 0 ? ev.touches[0] : null;
    if (t && (active || ev.touches.length > 0)) {
      tTouchDown = true;
      const tx = t.clientX - r.left;
      const ty = t.clientY - r.top;
      tTouchX = Number.isFinite(tx) ? tx : 0;
      tTouchY = Number.isFinite(ty) ? ty : 0;
    } else {
      tTouchDown = false;
    }
  };
  const onTTouchStart = (ev) => onTerraTouch(ev, true);
  const onTTouchMove = (ev) => onTerraTouch(ev, true);
  const onTTouchEnd = (ev) => onTerraTouch(ev, false);
  const onTTouchCancel = (ev) => onTerraTouch(ev, false);
  window.addEventListener("keydown", onKeyDown);
  window.addEventListener("keyup", onKeyUp);
  window.addEventListener("blur", onBlur);
  canvas.addEventListener("touchstart", onTTouchStart, { passive: false });
  canvas.addEventListener("touchmove", onTTouchMove, { passive: false });
  canvas.addEventListener("touchend", onTTouchEnd);
  canvas.addEventListener("touchcancel", onTTouchCancel);

  let lastTs = performance.now();
  let rafId = 0;
  let audioCtx = null;
  let getInputViews = null;
  let disposed = false;

  function stepFrame(ts) {
    if (disposed) return;
    const dt = Math.min(Math.max((ts - lastTs) / 1000, 0.004), 0.05);
    lastTs = ts;
    let gpX = 0, gpY = 0, gpBtns = 0;
    let frameKeyMask = keyMask;
    let framePressedMask = pressedMask;
    if (typeof navigator.getGamepads === "function") {
      const pads = navigator.getGamepads();
      const pad = pads ? Array.from(pads).find((p) => p && p.connected !== false) : null;
      if (pad) {
        gpX = Math.abs(pad.axes[0] || 0) > 0.15 ? pad.axes[0] : 0;
        gpY = Math.abs(pad.axes[1] || 0) > 0.15 ? pad.axes[1] : 0;
        const rx = pad.axes[2] || 0;
        if (rx < -0.15) frameKeyMask |= 16;
        else if (rx > 0.15) frameKeyMask |= 32;
        const camDown = Boolean(pad.buttons[3] && pad.buttons[3].pressed);
        const shdDown = Boolean(pad.buttons[1] && pad.buttons[1].pressed);
        if (camDown && !prevGpCam) framePressedMask |= 64;
        if (shdDown && !prevGpShd) framePressedMask |= 128;
        prevGpCam = camDown;
        prevGpShd = shdDown;
      } else {
        prevGpCam = false;
        prevGpShd = false;
      }
    }
    if (!getInputViews) getInputViews = makeMemViews(e.memory);
    const mv = getInputViews();
    const io = s.input.p >>> 2;
    mv.u32[io + 0] = frameKeyMask;
    mv.u32[io + 1] = framePressedMask;
    mv.f32[io + 2] = tTouchX; mv.f32[io + 3] = tTouchY;
    mv.u32[io + 4] = tTouchDown ? 1 : 0;
    mv.f32[io + 5] = gpX; mv.f32[io + 6] = gpY;
    mv.u32[io + 7] = gpBtns;
    pressedMask = 0;

    if (callTerraFrame(e, s, dt, width, height)) {
      const out = backend.renderPrepared(e, s);
      if (out && onFrame) onFrame(out.d);
    }
    if (disposed) return;
    rafId = requestAnimationFrame(stepFrame);
  }

  function mixTerraInterleaved(frames = 4096, sampleRate = 48000) {
    if (disposed) return null;
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const ptr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!ptr) return null;
    try {
      e.terra_web_mix_audio(s.state.p, sampleRate, ptr, floats);
      return new Float32Array(new Float32Array(e.memory.buffer, ptr, floats));
    } finally {
      e.blood_free(ptr, pcmBytes);
    }
  }

  function playTerraSlice(frames = 24000, sampleRate = 48000) {
    if (disposed) return;
    if (!audioCtx) audioCtx = new AudioContext({ sampleRate });
    const pcm = mixTerraInterleaved(frames, sampleRate);
    if (!pcm) return;
    const buf = audioCtx.createBuffer(2, frames, sampleRate);
    const l = buf.getChannelData(0), r = buf.getChannelData(1);
    for (let i = 0; i < frames; i++) { l[i] = pcm[i * 2]; r[i] = pcm[i * 2 + 1]; }
    const src = audioCtx.createBufferSource();
    src.buffer = buf;
    src.connect(audioCtx.destination);
    src.start();
  }

  const audioStreamer = createAudioStreamer(
    (sr) => {
      if (!audioCtx) audioCtx = new AudioContext({ sampleRate: sr });
      return audioCtx;
    },
    (frames, sr) => mixTerraInterleaved(frames, sr),
    (sr) => playTerraSlice(24000, sr),
    onAudioStop,
  );

  const dispose = () => {
    if (disposed) return;
    disposed = true;
    cancelAnimationFrame(rafId);
    audioStreamer.stop(true);
    window.removeEventListener("keydown", onKeyDown);
    window.removeEventListener("keyup", onKeyUp);
    window.removeEventListener("blur", onBlur);
    canvas.removeEventListener("touchstart", onTTouchStart);
    canvas.removeEventListener("touchmove", onTTouchMove);
    canvas.removeEventListener("touchend", onTTouchEnd);
    canvas.removeEventListener("touchcancel", onTTouchCancel);
    backend.dispose();
    freeNebulaScratch(e, s);
    if (audioCtx) { try { Promise.resolve(audioCtx.close()).catch(() => {}); } catch {} audioCtx = null; }
  };
  try {
    stepFrame(lastTs);
  } catch (err) {
    dispose();
    throw err;
  }
  return {
    backend: backend.name,
    playMusicSlice: playTerraSlice,
    startAudioStream: (sr = 48000) => audioStreamer.start(sr),
    stopAudioStream: () => audioStreamer.stop(),
    isAudioStreaming: () => audioStreamer.isStreaming(),
    dispose,
  };
}

// =====================================================================
// M15 Full Modern GPU Parity (PCF Shadows, IBL, Skybox, Instancing,
// Offscreen GPU RenderTexture2D, Blend/Scissor, and 7 GPU PostFX Presets)
// =====================================================================

const M15_MAX_V3 = 16384;
const M15_MAX_I3 = 49152;
const M15_MAX_D3 = 256;
const M15_MAX_U3 = 256;
const M15_U3_STRIDE = 512;
const M15_MAX_V2 = 8192;
const M15_MAX_I2 = 24576;
const M15_MAX_D2 = 128;
const M15_MAX_TD = 64;
const M15_MAX_TP = 4194304;
const M15_MAX_SD3 = 128;
const M15_MAX_D3X = 256;
const M15_MAX_INST = 512;
const M15_MAX_D2X = 128;
const M15_MAX_RTD = 16;
const M15_MAX_PFX = 16;
const M15_ENV_BYTES = 144;
const M15_ENV_BUF_BYTES = 160;
const M15_EXT3D_BYTES = 944;
const M15_EXT3D_BUF_BYTES = 960;
const M15_EXT3D_STRIDE = 1024;
const M15_C3D_HEADER_BYTES = 48;
const M15_C3D_SCENE_BYTES = 480;
const M15_C3D_SCENE_STRIDE = 512;
const M15_C3D_PARAMS_BYTES = 1024;
const M15_C3D_DESC_BYTES = 40;
const M15_C3D_DRAW_BYTES = 1552;
const M15_SKY_BYTES = 80;
const M15_VP_STRIDE = 256;
const M15_PFX_STRIDE = 256;

const WGSL_M15_COMMON = WGSL_COMMON + `
struct EnvU {
  light_vp: mat4x4f,
  shadow_params: vec4f,
  sky_zenith: vec4f,
  sky_horizon: vec4f,
  sky_ground: vec4f,
  sun_dir_ibl: vec4f,
};

fn eval_sky_rgb(dir: vec3f, env: EnvU, hdr_max: f32) -> vec3f {
  let dl = length(dir);
  let d = select(vec3f(0.0), dir / dl, dl > 1e-8);
  let up = clamp(d.y, 0.0, 1.0);
  let dn = clamp(-d.y, 0.0, 1.0);
  let mid = 1.0 - up - dn;
  var col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;
  let sun_glow = env.sun_dir_ibl.w;
  if (sun_glow > 0.0) {
    let sl = length(env.sun_dir_ibl.xyz);
    let sdir = select(vec3f(0.0, 1.0, 0.0), env.sun_dir_ibl.xyz / sl, sl > 1e-8);
    let sd = max(dot(d, sdir), 0.0);
    let g2 = sd * sd;
    let g8 = g2 * g2 * g2 * g2;
    let g32 = g8 * g8 * g8 * g8;
    col += vec3f(1.0, 0.96, 0.85) * (g32 * sun_glow);
  }
  return clamp(col, vec3f(0.0), vec3f(hdr_max));
}
`;

const WGSL_M15_SHADOW = WGSL_M15_COMMON + `
@group(0) @binding(0) var<uniform> env: EnvU;

@vertex fn vs_shadow(@location(0) p: vec3f) -> @builtin(position) vec4f {
  return env.light_vp * vec4f(p, 1.0);
}

@vertex fn vs_shadow_inst(
  @location(0) p: vec3f,
  @location(4) mx: vec4f,
  @location(5) my: vec4f,
  @location(6) mz: vec4f,
  @location(7) mw: vec4f,
  @location(8) _tint: vec4f,
) -> @builtin(position) vec4f {
  let modm = mat4x4f(mx, my, mz, mw);
  return env.light_vp * (modm * vec4f(p, 1.0));
}
`;

const WGSL_M15_3D = WGSL_M15_COMMON + `
struct U3D {
  mvp: mat4x4f,
  camera_pos: vec4f,
  ambient: vec4f,
  mat_albedo: vec4f,
  mat_pbr: vec4f,
  mat_emissive: vec4f,
  l0_pos_kind: vec4f, l0_dir_range: vec4f, l0_color_int: vec4f, l0_cone: vec4f,
  l1_pos_kind: vec4f, l1_dir_range: vec4f, l1_color_int: vec4f, l1_cone: vec4f,
  l2_pos_kind: vec4f, l2_dir_range: vec4f, l2_color_int: vec4f, l2_cone: vec4f,
  l3_pos_kind: vec4f, l3_dir_range: vec4f, l3_color_int: vec4f, l3_cone: vec4f,
};

struct Vary3D {
  @builtin(position) pos: vec4f,
  @location(0) wpos: vec3f,
  @location(1) wnrm: vec3f,
  @location(2) uv: vec2f,
  @location(3) other: vec3f,
  @location(4) dir0: vec3f,
  @location(5) base_rgb: vec3f,
  @location(6) alpha: f32,
};

@group(0) @binding(0) var<uniform> u3: U3D;
@group(1) @binding(0) var samp: sampler;
@group(1) @binding(1) var tex: texture_2d<f32>;
@group(1) @binding(2) var normal_tex: texture_2d<f32>;
@group(1) @binding(3) var mr_tex: texture_2d<f32>;
@group(1) @binding(4) var em_tex: texture_2d<f32>;
@group(1) @binding(5) var samp_norm: sampler;
@group(1) @binding(6) var samp_mr: sampler;
@group(1) @binding(7) var samp_em: sampler;
struct Ext3D {
  pbr_ext: vec4f,
  sss_color_wrap: vec4f,
  fog_color_mode: vec4f,
  fog_params: vec4f,
  fog_height: vec4f,
  light_vp1: mat4x4f,
  csm_params: vec4f,
  extra_meta: vec4f,
  extra_lights: array<vec4f, 48>,
};

@group(2) @binding(0) var<uniform> env: EnvU;
@group(2) @binding(1) var shadow_tex: texture_depth_2d;
@group(2) @binding(2) var<uniform> ext: Ext3D;

fn ext_is_active(e: Ext3D) -> bool {
  return e.pbr_ext.x > 0.5 || e.pbr_ext.y > 0.0 || e.pbr_ext.w > 0.0
    || e.fog_color_mode.w > 0.5 || e.extra_meta.x > 0.5
    || e.csm_params.x > 0.5 || e.csm_params.z > 0.0;
}

fn ggx_ndf(ndh: f32, a2: f32) -> f32 {
  let d = ndh * ndh * (a2 - 1.0) + 1.0;
  return a2 / max(3.14159265 * d * d, 1e-6);
}

fn smith_ggx(ndv: f32, ndl: f32, k: f32) -> f32 {
  let gv = ndv / max(ndv * (1.0 - k) + k, 1e-6);
  let gl = ndl / max(ndl * (1.0 - k) + k, 1e-6);
  return gv * gl;
}

fn srgb_to_linear3(c: vec3f) -> vec3f {
  let x = clamp(c, vec3f(0.0), vec3f(1.0));
  let lo = x / 12.92;
  let hi = pow((x + vec3f(0.055)) / 1.055, vec3f(2.4));
  return select(hi, lo, x <= vec3f(0.04045));
}

fn eval_ggx_light(
  wpos: vec3f, nn: vec3f, vdir: vec3f, base_rgb: vec3f,
  metal: f32, rough: f32,
  pos_kind: vec4f, dir_range: vec4f, color_int: vec4f, cone_p: vec4f,
) -> vec3f {
  let kind = i32(pos_kind.w + 0.5);
  if (kind == 0) { return vec3f(0.0); }
  var lvec = vec3f(0.0);
  var atten = 0.0;
  if (kind == 1) {
    let ll = length(dir_range.xyz);
    lvec = select(vec3f(0.0), dir_range.xyz / ll, ll > 1e-8);
    atten = 1.0;
  } else {
    let to_l = pos_kind.xyz - wpos;
    let dist = length(to_l);
    if (dist <= 0.0001) { return vec3f(0.0); }
    lvec = to_l / dist;
    let norm = select(1.0, clamp(1.0 - dist / dir_range.w, 0.0, 1.0), dir_range.w > 0.001);
    let d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      let al = length(dir_range.xyz);
      let axis = select(vec3f(0.0), dir_range.xyz / al, al > 1e-8);
      let ct = dot(-lvec, axis);
      let span = max(cone_p.x - cone_p.y, 0.0001);
      atten = d_att * clamp((ct - cone_p.y) / span, 0.0, 1.0);
    } else {
      atten = d_att;
    }
  }
  if (atten <= 0.0) { return vec3f(0.0); }
  let ndl = max(dot(nn, lvec), 0.0);
  let ndv = max(dot(nn, vdir), 0.001);
  let r = clamp(rough, 0.04, 1.0);
  let a = r * r;
  let a2 = a * a;
  let k = ((r + 1.0) * (r + 1.0)) * 0.125;
  let ior_s = clamp(ext.extra_meta.y, 0.0, 2.0);
  let f0 = mix(vec3f(0.04 * ior_s), base_rgb, metal);
  var diff = vec3f(0.0);
  var spec = vec3f(0.0);
  if (ndl > 0.0) {
    let hv = lvec + vdir;
    let hl = length(hv);
    let hn = select(nn, hv / hl, hl > 1e-8);
    let ndh = max(dot(nn, hn), 0.0);
    let hdv = max(dot(hn, vdir), 0.0);
    let om = 1.0 - hdv;
    let om2 = om * om;
    let sch = om2 * om2 * om;
    let fr = f0 + (vec3f(1.0) - f0) * sch;
    let kd = (vec3f(1.0) - fr) * (1.0 - metal);
    diff = kd * base_rgb * ndl;
    let denom = max(4.0 * ndv * ndl, 1e-4);
    spec = fr * (ggx_ndf(ndh, a2) * smith_ggx(ndv, ndl, k) / denom) * ndl;
    if (ext.pbr_ext.y > 0.0) {
      let cr = clamp(ext.pbr_ext.z, 0.04, 1.0);
      let ca2 = cr * cr * cr * cr;
      let ck = ((cr + 1.0) * (cr + 1.0)) * 0.125;
      let cf = (0.04 + 0.96 * sch) * clamp(ext.pbr_ext.y, 0.0, 1.0);
      let cs = (ggx_ndf(ndh, ca2) * smith_ggx(ndv, ndl, ck) / denom) * cf * ndl;
      spec = spec * (1.0 - cf * 0.5) + vec3f(cs);
    }
  }
  var sss = vec3f(0.0);
  if (ext.pbr_ext.w > 0.0) {
    let wrap = clamp(ext.sss_color_wrap.w, 0.0, 1.0);
    let wndl = clamp((dot(nn, lvec) + wrap) / (1.0 + wrap), 0.0, 1.0);
    let back = max(dot(vdir, -lvec), 0.0);
    let sa = (wndl * 0.5 + back * back * 0.5) * clamp(ext.pbr_ext.w, 0.0, 2.0) * (1.0 - metal);
    sss = srgb_to_linear3(ext.sss_color_wrap.xyz) * base_rgb * sa;
  }
  return (diff + spec + sss) * color_int.xyz * (color_int.w * atten);
}

fn vogel_sample(i: i32, total: i32, rot: f32) -> vec2f {
  let r = sqrt((f32(i) + 0.5) / f32(total));
  let th = f32(i) * 2.39996323 + rot;
  return vec2f(cos(th) * r, sin(th) * r);
}

fn apply_fog_3d(col: vec3f, wpos: vec3f, cam_pos: vec3f, hdr_max: f32) -> vec3f {
  let mode = ext.fog_color_mode.w;
  if (mode < 0.5 || ext.fog_height.z <= 0.0) { return col; }
  let dist = length(wpos - cam_pos);
  var fd = 0.0;
  if (mode < 1.5) {
    fd = clamp((dist - ext.fog_params.x) / max(ext.fog_params.y - ext.fog_params.x, 0.0001), 0.0, 1.0);
  } else if (mode < 2.5) {
    fd = clamp(1.0 - exp(-ext.fog_params.z * dist), 0.0, 1.0);
  } else {
    let d = ext.fog_params.z * dist;
    fd = clamp(1.0 - exp(-(d * d)), 0.0, 1.0);
  }
  var fh = 0.0;
  if (ext.fog_height.y > 0.0 && ext.fog_params.w > 0.0) {
    let dy = max(wpos.y - ext.fog_height.x, 0.0);
    fh = clamp(exp(-dy * ext.fog_params.w) * ext.fog_height.y * (1.0 - exp(-dist * 0.08)), 0.0, 1.0);
  }
  let ff = clamp(max(fd, fh), 0.0, ext.fog_height.z);
  var fcol = ext.fog_color_mode.xyz;
  if (ext.fog_height.w > 0.0) {
    fcol = mix(fcol, eval_sky_rgb(wpos - cam_pos, env, hdr_max), ext.fog_height.w);
  }
  return mix(col, fcol, ff);
}

fn eval_light(
  wpos: vec3f, nn: vec3f, vdir: vec3f, base_rgb: vec3f,
  diff_factor: f32, spec_tint: vec3f, shininess: f32, mat_spec: f32,
  pos_kind: vec4f, dir_range: vec4f, color_int: vec4f, cone_p: vec4f,
) -> vec3f {
  let kind = i32(pos_kind.w + 0.5);
  if (kind == 0) { return vec3f(0.0); }
  var lvec = vec3f(0.0);
  var atten = 0.0;
  if (kind == 1) {
    let ll = length(dir_range.xyz);
    lvec = select(vec3f(0.0), dir_range.xyz / ll, ll > 1e-8);
    atten = 1.0;
  } else {
    let to_l = pos_kind.xyz - wpos;
    let dist = length(to_l);
    if (dist <= 0.0001) { return vec3f(0.0); }
    lvec = to_l / dist;
    let norm = select(1.0, clamp(1.0 - dist / dir_range.w, 0.0, 1.0), dir_range.w > 0.001);
    let d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      let al = length(dir_range.xyz);
      let axis = select(vec3f(0.0), dir_range.xyz / al, al > 1e-8);
      let ct = dot(-lvec, axis);
      let span = max(cone_p.x - cone_p.y, 0.0001);
      atten = d_att * clamp((ct - cone_p.y) / span, 0.0, 1.0);
    } else {
      atten = d_att;
    }
  }
  if (atten <= 0.0) { return vec3f(0.0); }
  let ndl = max(dot(nn, lvec), 0.0);
  var spec = 0.0;
  if (ndl > 0.0 && mat_spec > 0.0) {
    let hv = lvec + vdir;
    let hl = length(hv);
    let hn = select(vec3f(0.0), hv / hl, hl > 1e-8);
    let ndh = max(dot(nn, hn), 0.0);
    if (ndh > 0.0) { spec = pow(ndh, shininess) * mat_spec; }
  }
  return (base_rgb * diff_factor * ndl + spec_tint * spec) * color_int.xyz * (color_int.w * atten);
}

fn shade_3d_vert(wpos: vec3f, n: vec3f, uv: vec2f, vcol: vec4f) -> Vary3D {
  var out: Vary3D;
  out.pos = u3.mvp * vec4f(wpos, 1.0);
  out.wpos = wpos;
  let nlen = length(n);
  let nn = select(vec3f(0.0), n / nlen, nlen > 1e-8);
  out.wnrm = nn;
  out.uv = uv;
  let vd = u3.camera_pos.xyz - wpos;
  let vlen = length(vd);
  let vdir = select(vec3f(0.0), vd / vlen, vlen > 1e-8);
  let base_rgb = vcol.rgb * u3.mat_albedo.rgb;
  let base_a = vcol.a * u3.mat_albedo.a;
  let metal = clamp(u3.mat_pbr.x, 0.0, 1.0);
  let sm = clamp(1.0 - u3.mat_pbr.y, 0.0, 1.0);
  let shininess = 4.0 + 124.0 * sm * sm;
  let diff_factor = 1.0 - 0.5 * metal;
  let spec_tint = vec3f(1.0) + (base_rgb - vec3f(1.0)) * metal;
  let vs_pbr_flags = i32(u3.camera_pos.w + 0.5);
  if (vs_pbr_flags != 0 || ext_is_active(ext)) {
    out.other = vec3f(0.0);
    out.dir0 = vec3f(0.0);
  } else {
    var other = base_rgb * (u3.ambient.rgb * u3.ambient.w);
    let dir0 = eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l0_pos_kind, u3.l0_dir_range, u3.l0_color_int, u3.l0_cone);
    other += eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l1_pos_kind, u3.l1_dir_range, u3.l1_color_int, u3.l1_cone);
    other += eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l2_pos_kind, u3.l2_dir_range, u3.l2_color_int, u3.l2_cone);
    other += eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u3.mat_pbr.z, u3.l3_pos_kind, u3.l3_dir_range, u3.l3_color_int, u3.l3_cone);
    other += u3.mat_emissive.rgb * u3.mat_pbr.w;
    if (env.shadow_params.x < 0.5) {
      let sum = other + dir0;
      let hdr_max_v = select(1.0, 65504.0, u3.l3_cone.w > 0.5);
      out.other = select(clamp(sum, vec3f(0.0), vec3f(hdr_max_v)), sum, (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) || u3.l3_cone.w > 0.5);
      out.dir0 = vec3f(0.0);
    } else {
      out.other = other;
      out.dir0 = dir0;
    }
  }
  out.base_rgb = base_rgb;
  out.alpha = clamp(base_a, 0.0, 1.0);
  return out;
}

@vertex fn vs_3d(
  @location(0) p: vec3f,
  @location(1) n: vec3f,
  @location(2) uv: vec2f,
  @location(3) rgba: u32,
) -> Vary3D {
  return shade_3d_vert(p, n, uv, unpack_rgba(rgba));
}

@vertex fn vs_3d_inst(
  @location(0) p: vec3f,
  @location(1) n: vec3f,
  @location(2) uv: vec2f,
  @location(3) rgba: u32,
  @location(4) mx: vec4f,
  @location(5) my: vec4f,
  @location(6) mz: vec4f,
  @location(7) mw: vec4f,
  @location(8) tint: vec4f,
) -> Vary3D {
  let modm = mat4x4f(mx, my, mz, mw);
  let wpos = (modm * vec4f(p, 1.0)).xyz;
  let wn = (modm * vec4f(n, 0.0)).xyz;
  return shade_3d_vert(wpos, wn, uv, unpack_rgba(rgba) * tint);
}

@fragment fn fs_3d(in: Vary3D) -> @location(0) vec4f {
  var sh = 1.0;
  if (env.shadow_params.x > 0.5) {
    let use_csm = ext.csm_params.x > 0.5;
    let cam_dist = length(in.wpos - u3.camera_pos.xyz);
    let use_c1 = use_csm && (cam_dist > ext.csm_params.y);
    var lvp = env.light_vp;
    if (use_c1) { lvp = ext.light_vp1; }
    let lc = lvp * vec4f(in.wpos, 1.0);
    if (lc.w > 1e-6) {
      let ndc = lc.xyz / lc.w;
      let ux_loc = ndc.x * 0.5 + 0.5;
      let uvy = 0.5 - ndc.y * 0.5;
      if (ndc.z >= 0.0 && ndc.z <= 1.0 && ux_loc >= 0.0 && ux_loc <= 1.0 && uvy >= 0.0 && uvy <= 1.0) {
        let dims = vec2i(textureDimensions(shadow_tex));
        let casc_w = select(dims.x, dims.x / 2, use_csm);
        let x0 = select(0, casc_w, use_csm && use_c1);
        let x1 = x0 + max(casc_w - 1, 0);
        let bias = select(env.shadow_params.y, ext.csm_params.w, use_c1);
        if (ext.csm_params.z > 0.0) {
          let h = fract(sin(in.wpos.x * 12.9898 + in.wpos.z * 78.233) * 43758.5453);
          let rot = h * 6.2831853;
          let sr = ext.csm_params.z;
          var bsum = 0.0;
          var bcnt = 0.0;
          for (var bi = 0; bi < 8; bi++) {
            let off = vogel_sample(bi, 8, rot);
            let tx = clamp(i32(floor((ux_loc + off.x * sr * env.shadow_params.w) * f32(casc_w))) + x0, x0, x1);
            let ty = clamp(i32(floor((uvy + off.y * sr * env.shadow_params.w) * f32(dims.y))), 0, dims.y - 1);
            let md = textureLoad(shadow_tex, vec2i(tx, ty), 0);
            if (ndc.z - bias > md) { bsum += md; bcnt += 1.0; }
          }
          if (bcnt > 0.0) {
            let avgb = bsum / bcnt;
            let pen = clamp((ndc.z - avgb) / max(avgb, 0.02), 0.15, 1.5) * ext.csm_params.z;
            var occ = 0.0;
            for (var pi = 0; pi < 16; pi++) {
              let off = vogel_sample(pi, 16, rot);
              let tx = clamp(i32(floor((ux_loc + off.x * pen * env.shadow_params.w) * f32(casc_w))) + x0, x0, x1);
              let ty = clamp(i32(floor((uvy + off.y * pen * env.shadow_params.w) * f32(dims.y))), 0, dims.y - 1);
              let md = textureLoad(shadow_tex, vec2i(tx, ty), 0);
              if (ndc.z - bias > md) { occ += 1.0; }
            }
            sh = 1.0 - (occ / 16.0) * env.shadow_params.z;
          }
        } else {
          let base = vec2i(i32(floor(ux_loc * f32(casc_w))) + x0, i32(floor(uvy * f32(dims.y))));
          var occ = 0.0;
          for (var dy = -1; dy <= 1; dy++) {
            for (var dx = -1; dx <= 1; dx++) {
              let sc = vec2i(clamp(base.x + dx, x0, x1), clamp(base.y + dy, 0, dims.y - 1));
              let md = textureLoad(shadow_tex, sc, 0);
              if (ndc.z - bias > md) { occ += 1.0; }
            }
          }
          sh = 1.0 - (occ / 9.0) * env.shadow_params.z;
        }
      }
    }
  }
  let pbr_flags = i32(u3.camera_pos.w + 0.5);
  let ext_on = ext_is_active(ext);
  let ggx_on = ext.pbr_ext.x > 0.5 || ext.pbr_ext.y > 0.0 || ext.pbr_ext.w > 0.0;
  if (pbr_flags != 0 || ext_on) {
    let alb = textureSample(tex, samp, in.uv);
    let base_rgb = select(in.base_rgb, srgb_to_linear3(in.base_rgb), ggx_on) * alb.xyz;
    let nlen = length(in.wnrm);
    var nn = select(vec3f(0.0, 1.0, 0.0), in.wnrm / nlen, nlen > 1e-8);
    if ((pbr_flags & 1) != 0) {
      let dp1 = dpdx(in.wpos);
      let dp2 = dpdy(in.wpos);
      let duv1 = dpdx(in.uv);
      let duv2 = dpdy(in.uv);
      let det = duv1.x * duv2.y - duv2.x * duv1.y;
      var t = vec3f(0.0);
      var b = vec3f(0.0);
      if (abs(det) > 1e-8) {
        let inv_d = 1.0 / det;
        let tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;
        let br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;
        t = tr - nn * dot(nn, tr);
        b = br - nn * dot(nn, br);
        let tl = length(t);
        let bl = length(b);
        t = select(vec3f(0.0), t / tl, tl > 1e-8);
        b = select(vec3f(0.0), b / bl, bl > 1e-8);
      }
      if (dot(t, t) <= 1e-8 || dot(b, b) <= 1e-8) {
        let up = select(vec3f(1.0, 0.0, 0.0), vec3f(0.0, 1.0, 0.0), abs(nn.y) < 0.999);
        t = normalize(cross(up, nn));
        b = cross(nn, t);
      }
      var nm = textureSample(normal_tex, samp_norm, in.uv).xyz * 2.0 - vec3f(1.0);
      nm = vec3f(nm.x * u3.mat_emissive.w, nm.y * u3.mat_emissive.w, nm.z);
      let ml = length(nm);
      nm = select(vec3f(0.0, 0.0, 1.0), nm / ml, ml > 1e-8);
      let pn = t * nm.x + b * nm.y + nn * nm.z;
      let pl = length(pn);
      if (pl > 1e-8) { nn = pn / pl; }
    }
    var eff_metal = clamp(u3.mat_pbr.x, 0.0, 1.0);
    var eff_rough = clamp(u3.mat_pbr.y, 0.04, 1.0);
    var ao = 1.0;
    if ((pbr_flags & 2) != 0) {
      let mr = textureSample(mr_tex, samp_mr, in.uv).xyz;
      if ((pbr_flags & 8) != 0) {
        ao = 1.0 + (mr.x - 1.0) * u3.l3_cone.z;
      }
      eff_rough = clamp(u3.mat_pbr.y * mr.y, 0.04, 1.0);
      eff_metal = clamp(u3.mat_pbr.x * mr.z, 0.0, 1.0);
    }
    let sm = clamp(1.0 - eff_rough, 0.0, 1.0);
    let shininess = 4.0 + 124.0 * sm * sm;
    let diff_f = 1.0 - 0.5 * eff_metal;
    let spec_tint = vec3f(1.0) + (base_rgb - vec3f(1.0)) * eff_metal;
    let vd = u3.camera_pos.xyz - in.wpos;
    let vl = length(vd);
    let vdir = select(vec3f(0.0, 0.0, 1.0), vd / vl, vl > 1e-8);
    var lit_pbr = base_rgb * (u3.ambient.xyz * u3.ambient.w * ao);
    let extra_cnt = min(i32(ext.extra_meta.x + 0.5), 12);
    if (ggx_on) {
      lit_pbr += eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u3.l0_pos_kind, u3.l0_dir_range, u3.l0_color_int, u3.l0_cone) * sh;
      lit_pbr += eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u3.l1_pos_kind, u3.l1_dir_range, u3.l1_color_int, u3.l1_cone);
      lit_pbr += eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u3.l2_pos_kind, u3.l2_dir_range, u3.l2_color_int, u3.l2_cone);
      lit_pbr += eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, u3.l3_pos_kind, u3.l3_dir_range, u3.l3_color_int, u3.l3_cone);
      for (var ei = 0; ei < 12; ei++) {
        if (ei >= extra_cnt) { break; }
        let b = ei * 4;
        lit_pbr += eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext.extra_lights[b], ext.extra_lights[b + 1], ext.extra_lights[b + 2], ext.extra_lights[b + 3]);
      }
    } else {
      lit_pbr += eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u3.mat_pbr.z, u3.l0_pos_kind, u3.l0_dir_range, u3.l0_color_int, u3.l0_cone) * sh;
      lit_pbr += eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u3.mat_pbr.z, u3.l1_pos_kind, u3.l1_dir_range, u3.l1_color_int, u3.l1_cone);
      lit_pbr += eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u3.mat_pbr.z, u3.l2_pos_kind, u3.l2_dir_range, u3.l2_color_int, u3.l2_cone);
      lit_pbr += eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u3.mat_pbr.z, u3.l3_pos_kind, u3.l3_dir_range, u3.l3_color_int, u3.l3_cone);
      for (var ei = 0; ei < 12; ei++) {
        if (ei >= extra_cnt) { break; }
        let b = ei * 4;
        lit_pbr += eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u3.mat_pbr.z, ext.extra_lights[b], ext.extra_lights[b + 1], ext.extra_lights[b + 2], ext.extra_lights[b + 3]);
      }
    }
    let hdr_max_p = select(1.0, 65504.0, u3.l3_cone.w > 0.5);
    if (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) {
      let hemi = eval_sky_rgb(nn, env, hdr_max_p);
      let refl = nn * (2.0 * dot(nn, vdir)) - vdir;
      let env_s = eval_sky_rgb(refl, env, hdr_max_p);
      let cc_boost = select(0.0, ext.pbr_ext.y * (1.0 - ext.pbr_ext.z) * 0.5, ext.pbr_ext.y > 0.0);
      let sw = (0.25 + 0.75 * eff_metal) * sm + cc_boost;
      lit_pbr += (base_rgb * hemi * 0.5 * ao + env_s * sw) * env.sky_horizon.w;
    }
    var em = select(u3.mat_emissive.xyz, srgb_to_linear3(u3.mat_emissive.xyz), ggx_on) * u3.mat_pbr.w;
    if ((pbr_flags & 4) != 0) {
      em *= textureSample(em_tex, samp_em, in.uv).xyz;
    }
    lit_pbr += em;
    lit_pbr = apply_fog_3d(lit_pbr, in.wpos, u3.camera_pos.xyz, hdr_max_p);
    let out_pbr = vec4f(clamp(lit_pbr, vec3f(0.0), vec3f(hdr_max_p)), clamp(in.alpha * alb.w, 0.0, 1.0));
    if (out_pbr.a <= 0.0) { discard; }
    return out_pbr;
  }
  let hdr_max = select(1.0, 65504.0, u3.l3_cone.w > 0.5);
  var lit = in.other + in.dir0 * sh;
  if (env.sky_zenith.w > 0.5 && env.sky_horizon.w > 0.0) {
    let nlen = length(in.wnrm);
    let wn = select(vec3f(0.0, 1.0, 0.0), in.wnrm / nlen, nlen > 1e-8);
    let hemi = eval_sky_rgb(wn, env, hdr_max);
    let vd = u3.camera_pos.xyz - in.wpos;
    let vl = length(vd);
    let vdir = select(vec3f(0.0, 0.0, 1.0), vd / vl, vl > 1e-8);
    let refl = wn * (2.0 * dot(wn, vdir)) - vdir;
    let env_s = eval_sky_rgb(refl, env, hdr_max);
    let metal = clamp(u3.mat_pbr.x, 0.0, 1.0);
    let sm = clamp(1.0 - u3.mat_pbr.y, 0.0, 1.0);
    let spec_w = (0.25 + 0.75 * metal) * sm;
    lit += (in.base_rgb * hemi * 0.5 + env_s * spec_w) * env.sky_horizon.w;
  }
  let out_col = textureSample(tex, samp, in.uv) * vec4f(clamp(lit, vec3f(0.0), vec3f(hdr_max)), in.alpha);
  if (out_col.a <= 0.0) { discard; }
  return out_col;
}
`;

const WGSL_M15_SKYBOX = WGSL_M15_COMMON + `
struct SkyU {
  inv_vp: mat4x4f,
  cam_pos: vec4f,
};
struct SkyVary {
  @builtin(position) pos: vec4f,
  @location(0) ndc: vec2f,
};

@group(0) @binding(0) var<uniform> su: SkyU;
@group(0) @binding(1) var<uniform> env: EnvU;

@vertex fn vs_sky(@builtin(vertex_index) vid: u32) -> SkyVary {
  let x = select(-1.0, 3.0, vid == 1u);
  let y = select(-1.0, 3.0, vid == 2u);
  var out: SkyVary;
  out.pos = vec4f(x, y, 1.0, 1.0);
  out.ndc = vec2f(x, y);
  return out;
}

@fragment fn fs_sky(in: SkyVary) -> @location(0) vec4f {
  let far_h = su.inv_vp * vec4f(in.ndc.x, in.ndc.y, 1.0, 1.0);
  let far_p = select(vec3f(0.0, 1.0, 0.0), far_h.xyz / far_h.w, abs(far_h.w) > 1e-6);
  let dir = far_p - su.cam_pos.xyz;
  let hdr_max = select(1.0, 65504.0, su.cam_pos.w > 1.5);
  return vec4f(eval_sky_rgb(dir, env, hdr_max), 1.0);
}
`;

const WGSL_M15_POSTFX = `
struct PfxU {
  vp: vec4f,    // (vpW, vpH, dstW, dstH)
  cfg: vec4f,   // (kind, time, 0, 0)
  p: vec4f,     // (p0, p1, p2, p3)
  tint: vec4f,  // (tintR, tintG, tintB, 1.0)
};
struct PfxVary {
  @builtin(position) pos: vec4f,
  @location(0) uv: vec2f,
};

@group(0) @binding(0) var<uniform> pfx: PfxU;
@group(1) @binding(0) var samp: sampler;
@group(1) @binding(1) var src_tex: texture_2d<f32>;
@group(1) @binding(2) var depth_tex: texture_depth_2d;

fn luma_rgb(c: vec3f) -> f32 {
  return c.r * 0.299 + c.g * 0.587 + c.b * 0.114;
}

fn sample_clamped(uv: vec2f) -> vec4f {
  return textureSampleLevel(src_tex, samp, clamp(uv, vec2f(0.0), vec2f(1.0)), 0.0);
}

fn sample_depth_clamped(uv: vec2f) -> f32 {
  let dims = vec2i(textureDimensions(depth_tex));
  let cuv = clamp(uv, vec2f(0.0), vec2f(1.0));
  let sc = clamp(vec2i(floor(cuv * vec2f(dims))), vec2i(0), max(dims - vec2i(1), vec2i(0)));
  return textureLoad(depth_tex, sc, 0);
}

fn agx_poly(x: vec3f) -> vec3f {
  let x2 = x * x;
  let x4 = x2 * x2;
  return x4 * x2 * 15.5 - x4 * x * 40.14 + x4 * 31.96 - x2 * x * 6.868 + x2 * 0.4298 + x * 0.1191 - vec3f(0.00232);
}

fn dk_prefilter(c: vec3f, thr: f32, knee: f32) -> vec3f {
  if (thr <= 0.0) { return max(c, vec3f(0.0)); }
  let br = max(c.r, max(c.g, c.b));
  let kn = max(knee, 0.0001);
  let soft = clamp(br - thr + kn, 0.0, 2.0 * kn);
  let sc = (soft * soft) / (4.0 * kn);
  let contrib = max(sc, br - thr) / max(br, 0.0001);
  return max(c, vec3f(0.0)) * max(contrib, 0.0);
}

fn ao_tap(d0: f32, ds: f32, bias: f32) -> f32 {
  let diff = d0 - ds;
  let ok = diff > bias && diff < 0.25;
  return select(0.0, clamp((diff - bias) * 16.0, 0.0, 1.0), ok);
}

fn bloom_tap(uv: vec2f, thr: f32) -> vec3f {
  let s = sample_clamped(uv).rgb;
  let lum = luma_rgb(s);
  let w = clamp((lum - thr) / max(1.0 - thr, 0.001), 0.0, 1.0);
  return s * w;
}

@vertex fn vs_pfx(@location(0) pos: vec2f, @location(1) uv: vec2f) -> PfxVary {
  var out: PfxVary;
  let nx = (pos.x / pfx.vp.x) * 2.0 - 1.0;
  let ny = 1.0 - (pos.y / pfx.vp.y) * 2.0;
  out.pos = vec4f(nx, ny, 0.0, 1.0);
  out.uv = uv;
  return out;
}

@fragment fn fs_pfx(in: PfxVary) -> @location(0) vec4f {
  let u = in.uv.x;
  let v = in.uv.y;
  let fw = max(pfx.vp.z, 1.0);
  let fh = max(pfx.vp.w, 1.0);
  let py = v * fh;
  let kind = i32(pfx.cfg.x + 0.5);
  let time = pfx.cfg.y;
  let tr = pfx.tint.rgb;
  var col = vec4f(0.0, 0.0, 0.0, 1.0);
  switch (kind) {
    case 0: {
      let c = sample_clamped(in.uv);
      col = vec4f(c.rgb * tr, c.a);
    }
    case 1: {
      let base = sample_clamped(in.uv);
      let tx = pfx.p.z / fw;
      let ty = pfx.p.z / fh;
      let s0 = bloom_tap(vec2f(u + tx, v), pfx.p.x);
      let s1 = bloom_tap(vec2f(u - tx, v), pfx.p.x);
      let s2 = bloom_tap(vec2f(u, v + ty), pfx.p.x);
      let s3 = bloom_tap(vec2f(u, v - ty), pfx.p.x);
      let k = pfx.p.y * 0.25;
      col = vec4f(base.rgb + (s0 + s1 + s2 + s3) * k, base.a);
    }
    case 2: {
      let dx = u * 2.0 - 1.0;
      let dy = v * 2.0 - 1.0;
      let r2 = dx * dx + dy * dy;
      let w = 1.0 + pfx.p.y * r2;
      let cu = dx * w * 0.5 + 0.5;
      let cv = dy * w * 0.5 + 0.5;
      let oob = cu < 0.0 || cu > 1.0 || cv < 0.0 || cv > 1.0;
      let src = sample_clamped(vec2f(cu, cv));
      let scan = 1.0 - pfx.p.x * (0.5 + 0.5 * sin(py * 3.14159265));
      let vig = clamp(1.0 - pfx.p.z * r2 * 0.5, 0.0, 1.0);
      let rgb = select(src.rgb * (scan * vig) * tr, vec3f(0.0), oob);
      col = vec4f(rgb, src.a);
    }
    case 3: {
      let dx = pfx.p.x / fw;
      let c = sample_clamped(in.uv);
      let rr = sample_clamped(vec2f(u + dx, v)).r;
      let bb = sample_clamped(vec2f(u - dx, v)).b;
      col = vec4f(rr * tr.r, c.g * tr.g, bb * tr.b, c.a);
    }
    case 4: {
      let src = sample_clamped(in.uv);
      let er = (src.r * pfx.p.x - 0.5) * pfx.p.y + 0.5;
      let eg = (src.g * pfx.p.x - 0.5) * pfx.p.y + 0.5;
      let eb = (src.b * pfx.p.x - 0.5) * pfx.p.y + 0.5;
      let e = vec3f(er, eg, eb);
      let lum = luma_rgb(e);
      let s = vec3f(lum) + (e - vec3f(lum)) * pfx.p.z;
      let dx = u * 2.0 - 1.0;
      let dy = v * 2.0 - 1.0;
      let vig = clamp(1.0 - pfx.p.w * (dx * dx + dy * dy) * 0.5, 0.0, 1.0);
      col = vec4f(s * tr * vig, src.a);
    }
    case 5: {
      let ax = pfx.p.x / fw;
      let ay = pfx.p.x / fh;
      let ox = sin(v * pfx.p.y + time * pfx.p.z) * ax;
      let oy = cos(u * pfx.p.y + time * pfx.p.z * 0.8) * ay;
      let c = sample_clamped(vec2f(u + ox, v + oy));
      col = vec4f(c.rgb * tr, c.a);
    }
    case 6: {
      let tx = 1.0 / fw;
      let ty = 1.0 / fh;
      let c0 = sample_clamped(in.uv);
      let ll = sample_clamped(vec2f(u - tx, v)).rgb;
      let rr = sample_clamped(vec2f(u + tx, v)).rgb;
      let uu = sample_clamped(vec2f(u, v - ty)).rgb;
      let dd = sample_clamped(vec2f(u, v + ty)).rgb;
      let g = clamp((abs(luma_rgb(rr) - luma_rgb(ll)) + abs(luma_rgb(dd) - luma_rgb(uu))) * pfx.p.x, 0.0, 1.0);
      col = vec4f(tr * g, c0.a);
    }
    case 7: {
      let src = sample_clamped(in.uv);
      let c = max(src.rgb * pfx.p.x, vec3f(0.0));
      let ins = vec3f(
        c.r * 0.84247906 + c.g * 0.07843360 + c.b * 0.07922375,
        c.r * 0.04232824 + c.g * 0.87846864 + c.b * 0.07916613,
        c.r * 0.04237565 + c.g * 0.07843360 + c.b * 0.87914297);
      let lv = clamp((log2(max(ins, vec3f(0.0000000001))) + vec3f(12.47393)) / 16.5, vec3f(0.0), vec3f(1.0));
      let sig = agx_poly(lv);
      let outs = vec3f(
        sig.r * 1.19687901 - sig.g * 0.09802088 - sig.b * 0.09902974,
        -sig.r * 0.05289685 + sig.g * 1.15190313 - sig.b * 0.09896118,
        -sig.r * 0.05297164 - sig.g * 0.09804345 + sig.b * 1.15107367);
      let pun = pow(max(outs, vec3f(0.00001)), vec3f(pfx.p.w));
      let lum = pun.r * 0.2126 + pun.g * 0.7152 + pun.b * 0.0722;
      let sat = clamp(mix(vec3f(lum), pun, pfx.p.y) * tr, vec3f(0.0), vec3f(1.0));
      let inv_g = 1.0 / max(pfx.p.z, 0.1);
      col = vec4f(clamp(pow(max(sat, vec3f(0.00001)), vec3f(inv_g)), vec3f(0.0), vec3f(1.0)), src.a);
    }
    case 8: {
      let h = vec2f(pfx.p.z / fw, pfx.p.z / fh);
      let c0 = sample_clamped(in.uv).rgb * 4.0;
      let c1 = sample_clamped(in.uv + vec2f(-h.x, -h.y)).rgb;
      let c2 = sample_clamped(in.uv + vec2f(h.x, -h.y)).rgb;
      let c3 = sample_clamped(in.uv + vec2f(-h.x, h.y)).rgb;
      let c4 = sample_clamped(in.uv + vec2f(h.x, h.y)).rgb;
      let avg = (c0 + c1 + c2 + c3 + c4) * 0.125;
      col = vec4f(dk_prefilter(avg, pfx.p.x, pfx.p.y), 1.0);
    }
    case 9: {
      let h = vec2f(pfx.p.y / fw, pfx.p.y / fh);
      var s = sample_clamped(in.uv + vec2f(-h.x * 2.0, 0.0)).rgb;
      s += sample_clamped(in.uv + vec2f(-h.x, h.y)).rgb * 2.0;
      s += sample_clamped(in.uv + vec2f(0.0, h.y * 2.0)).rgb;
      s += sample_clamped(in.uv + vec2f(h.x, h.y)).rgb * 2.0;
      s += sample_clamped(in.uv + vec2f(h.x * 2.0, 0.0)).rgb;
      s += sample_clamped(in.uv + vec2f(h.x, -h.y)).rgb * 2.0;
      s += sample_clamped(in.uv + vec2f(0.0, -h.y * 2.0)).rgb;
      s += sample_clamped(in.uv + vec2f(-h.x, -h.y)).rgb * 2.0;
      col = vec4f((s * (pfx.p.x / 12.0)) * tr, 1.0);
    }
    case 10: {
      let c0 = sample_clamped(in.uv);
      let d0 = sample_depth_clamped(in.uv);
      let rng = max(pfx.p.y, 0.001);
      let d_coc = clamp(abs(d0 - pfx.p.x) / rng, 0.0, 1.0);
      let t_coc = clamp(abs(v - 0.5) * 2.0 - 0.18, 0.0, 1.0) / 0.82;
      let coc = clamp(mix(d_coc, max(d_coc * 0.5, t_coc), pfx.p.w), 0.0, 1.0);
      let rad = coc * pfx.p.z;
      if (rad <= 0.15) {
        col = c0;
      } else {
        let tx = rad / fw;
        let ty = rad / fh;
        var acc = c0.rgb;
        var wsum = 1.0;
        let uv1 = in.uv + vec2f(tx * 0.5, 0.0); let w1 = 0.25 + clamp(abs(sample_depth_clamped(uv1) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv1).rgb * w1; wsum += w1;
        let uv2 = in.uv + vec2f(-tx * 0.5, 0.0); let w2 = 0.25 + clamp(abs(sample_depth_clamped(uv2) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv2).rgb * w2; wsum += w2;
        let uv3 = in.uv + vec2f(0.0, ty * 0.5); let w3 = 0.25 + clamp(abs(sample_depth_clamped(uv3) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv3).rgb * w3; wsum += w3;
        let uv4 = in.uv + vec2f(0.0, -ty * 0.5); let w4 = 0.25 + clamp(abs(sample_depth_clamped(uv4) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv4).rgb * w4; wsum += w4;
        let uv5 = in.uv + vec2f(tx * 0.707, ty * 0.707); let w5 = 0.25 + clamp(abs(sample_depth_clamped(uv5) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv5).rgb * w5; wsum += w5;
        let uv6 = in.uv + vec2f(-tx * 0.707, ty * 0.707); let w6 = 0.25 + clamp(abs(sample_depth_clamped(uv6) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv6).rgb * w6; wsum += w6;
        let uv7 = in.uv + vec2f(tx * 0.707, -ty * 0.707); let w7 = 0.25 + clamp(abs(sample_depth_clamped(uv7) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv7).rgb * w7; wsum += w7;
        let uv8 = in.uv + vec2f(-tx * 0.707, -ty * 0.707); let w8 = 0.25 + clamp(abs(sample_depth_clamped(uv8) - pfx.p.x) / rng, 0.0, 1.0); acc += sample_clamped(uv8).rgb * w8; wsum += w8;
        col = vec4f(acc / max(wsum, 0.001), c0.a);
      }
    }
    case 11: {
      let c0 = sample_clamped(in.uv);
      let d0 = sample_depth_clamped(in.uv);
      if (d0 >= 0.9999) {
        col = c0;
      } else {
        let tx = pfx.p.x / fw;
        let ty = pfx.p.x / fh;
        var occ = ao_tap(d0, sample_depth_clamped(in.uv + vec2f(tx, 0.0)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(-tx, 0.0)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(0.0, ty)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(0.0, -ty)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(tx * 0.707, ty * 0.707)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(-tx * 0.707, ty * 0.707)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(tx * 0.707, -ty * 0.707)), pfx.p.y);
        occ += ao_tap(d0, sample_depth_clamped(in.uv + vec2f(-tx * 0.707, -ty * 0.707)), pfx.p.y);
        let ao = clamp(1.0 - (occ * 0.125) * pfx.p.z, 0.0, 1.0);
        let sdir = vec2f(tr.r * 2.0 - 1.0, tr.g * 2.0 - 1.0);
        let sx = sdir.x * (tx * 0.5);
        let sy = sdir.y * (ty * 0.5);
        var cs = ao_tap(d0, sample_depth_clamped(in.uv + vec2f(sx * 1.0, sy * 1.0)), pfx.p.y * 1.5);
        cs = max(cs, ao_tap(d0, sample_depth_clamped(in.uv + vec2f(sx * 2.0, sy * 2.0)), pfx.p.y * 1.5));
        cs = max(cs, ao_tap(d0, sample_depth_clamped(in.uv + vec2f(sx * 3.0, sy * 3.0)), pfx.p.y * 1.5));
        cs = max(cs, ao_tap(d0, sample_depth_clamped(in.uv + vec2f(sx * 4.0, sy * 4.0)), pfx.p.y * 1.5));
        cs = max(cs, ao_tap(d0, sample_depth_clamped(in.uv + vec2f(sx * 5.0, sy * 5.0)), pfx.p.y * 1.5));
        cs = max(cs, ao_tap(d0, sample_depth_clamped(in.uv + vec2f(sx * 6.0, sy * 6.0)), pfx.p.y * 1.5));
        let csh = clamp(1.0 - cs * pfx.p.w * 0.65, 0.0, 1.0);
        col = vec4f(c0.rgb * (ao * csh), c0.a);
      }
    }
    case 12: {
      let c0 = sample_clamped(in.uv);
      let d0 = sample_depth_clamped(in.uv);
      let dist = max(d0 - pfx.p.y, 0.0);
      let fog = 1.0 - exp(-dist * pfx.p.x);
      let sun = vec2f(0.5, 0.18);
      let step_uv = (sun - in.uv) * 0.125;
      var open_sum = 0.0;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 1.0) >= 0.995) * 0.95;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 2.0) >= 0.995) * 0.85;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 3.0) >= 0.995) * 0.75;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 4.0) >= 0.995) * 0.65;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 5.0) >= 0.995) * 0.55;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 6.0) >= 0.995) * 0.45;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 7.0) >= 0.995) * 0.35;
      open_sum += select(0.0, 1.0, sample_depth_clamped(in.uv + step_uv * 8.0) >= 0.995) * 0.25;
      let dsun = length(in.uv - sun);
      let scatter = exp(-dsun * pfx.p.w);
      let shaft = (open_sum * 0.125) * scatter * pfx.p.z * (0.25 + 0.75 * d0);
      col = vec4f(mix(c0.rgb, tr, clamp(fog, 0.0, 1.0)) + tr * shaft, c0.a);
    }
    case 13: {
      let tx = 1.0 / fw;
      let ty = 1.0 / fh;
      let src = sample_clamped(in.uv);
      let e = src.rgb;
      let b = sample_clamped(in.uv + vec2f(0.0, -ty)).rgb;
      let d = sample_clamped(in.uv + vec2f(-tx, 0.0)).rgb;
      let f = sample_clamped(in.uv + vec2f(tx, 0.0)).rgb;
      let h = sample_clamped(in.uv + vec2f(0.0, ty)).rgb;
      let mn = min(min(b, d), min(e, min(f, h)));
      let mx = max(max(b, d), max(e, max(f, h)));
      let head = max(vec3f(1.0) - mx, vec3f(0.0));
      let amp = sqrt(clamp(min(mn, head) / max(mx, vec3f(0.0001)), vec3f(0.0), vec3f(1.0)));
      let peak = -1.0 / mix(8.0, 5.0, clamp(pfx.p.x, 0.0, 1.0));
      let w = amp * peak;
      let num = e + (b + d + f + h) * w;
      let den = max(vec3f(1.0) + w * 4.0, vec3f(0.0001));
      col = vec4f((num / den) * tr, src.a);
    }
    case 14: {
      let c0 = sample_clamped(in.uv);
      let d0 = sample_depth_clamped(in.uv);
      if (d0 >= 0.9995 || pfx.p.x <= 0.0) {
        col = c0;
      } else {
        let tx = 1.0 / fw;
        let ty = 1.0 / fh;
        let dl = sample_depth_clamped(in.uv + vec2f(-tx, 0.0));
        let dr = sample_depth_clamped(in.uv + vec2f(tx, 0.0));
        let du = sample_depth_clamped(in.uv + vec2f(0.0, -ty));
        let dd = sample_depth_clamped(in.uv + vec2f(0.0, ty));
        let gx = (dr - dl) * 0.5;
        let gy = (dd - du) * 0.5;
        let sn = normalize(vec3f(gx * 24.0, gy * 24.0, -1.0));
        let up_w = clamp(-sn.y * 4.0 + 0.65, 0.0, 1.0);
        let raw_rd = vec2f(-2.0 * sn.z * sn.x, -2.0 * sn.z * sn.y - 0.15);
        let rd_len = length(raw_rd);
        let safe_len = max(rd_len, 0.0001);
        let rdir = select(vec2f(0.0, -1.0), raw_rd / safe_len, rd_len > 0.0001);
        let step_px = max(pfx.p.y, 4.0) * 0.125;
        let ray_dz = max((gx * rdir.x + gy * rdir.y) * step_px * 0.55, 0.0);
        let suv1 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 1.0); let rd1 = d0 + ray_dz * 1.0; let sd1 = sample_depth_clamped(suv1); let ok1 = suv1.x > 0.01 && suv1.x < 0.99 && suv1.y > 0.01 && suv1.y < 0.99 && sd1 < 0.999 && sd1 < (rd1 - 0.0005) && (rd1 - sd1) < pfx.p.z && (d0 - sd1) < pfx.p.z;
        let suv2 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 2.0); let rd2 = d0 + ray_dz * 2.0; let sd2 = sample_depth_clamped(suv2); let ok2 = suv2.x > 0.01 && suv2.x < 0.99 && suv2.y > 0.01 && suv2.y < 0.99 && sd2 < 0.999 && sd2 < (rd2 - 0.0005) && (rd2 - sd2) < pfx.p.z && (d0 - sd2) < pfx.p.z;
        let suv3 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 3.0); let rd3 = d0 + ray_dz * 3.0; let sd3 = sample_depth_clamped(suv3); let ok3 = suv3.x > 0.01 && suv3.x < 0.99 && suv3.y > 0.01 && suv3.y < 0.99 && sd3 < 0.999 && sd3 < (rd3 - 0.0005) && (rd3 - sd3) < pfx.p.z && (d0 - sd3) < pfx.p.z;
        let suv4 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 4.0); let rd4 = d0 + ray_dz * 4.0; let sd4 = sample_depth_clamped(suv4); let ok4 = suv4.x > 0.01 && suv4.x < 0.99 && suv4.y > 0.01 && suv4.y < 0.99 && sd4 < 0.999 && sd4 < (rd4 - 0.0005) && (rd4 - sd4) < pfx.p.z && (d0 - sd4) < pfx.p.z;
        let suv5 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 5.0); let rd5 = d0 + ray_dz * 5.0; let sd5 = sample_depth_clamped(suv5); let ok5 = suv5.x > 0.01 && suv5.x < 0.99 && suv5.y > 0.01 && suv5.y < 0.99 && sd5 < 0.999 && sd5 < (rd5 - 0.0005) && (rd5 - sd5) < pfx.p.z && (d0 - sd5) < pfx.p.z;
        let suv6 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 6.0); let rd6 = d0 + ray_dz * 6.0; let sd6 = sample_depth_clamped(suv6); let ok6 = suv6.x > 0.01 && suv6.x < 0.99 && suv6.y > 0.01 && suv6.y < 0.99 && sd6 < 0.999 && sd6 < (rd6 - 0.0005) && (rd6 - sd6) < pfx.p.z && (d0 - sd6) < pfx.p.z;
        let suv7 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 7.0); let rd7 = d0 + ray_dz * 7.0; let sd7 = sample_depth_clamped(suv7); let ok7 = suv7.x > 0.01 && suv7.x < 0.99 && suv7.y > 0.01 && suv7.y < 0.99 && sd7 < 0.999 && sd7 < (rd7 - 0.0005) && (rd7 - sd7) < pfx.p.z && (d0 - sd7) < pfx.p.z;
        let suv8 = in.uv + vec2f(rdir.x * tx, rdir.y * ty) * (step_px * 8.0); let rd8 = d0 + ray_dz * 8.0; let sd8 = sample_depth_clamped(suv8); let ok8 = suv8.x > 0.01 && suv8.x < 0.99 && suv8.y > 0.01 && suv8.y < 0.99 && sd8 < 0.999 && sd8 < (rd8 - 0.0005) && (rd8 - sd8) < pfx.p.z && (d0 - sd8) < pfx.p.z;
        var hit_uv = in.uv; var hit_f = 0.0;
        if (ok1) { hit_uv = suv1; hit_f = 8.0 / 9.0; }
        else if (ok2) { hit_uv = suv2; hit_f = 7.0 / 9.0; }
        else if (ok3) { hit_uv = suv3; hit_f = 6.0 / 9.0; }
        else if (ok4) { hit_uv = suv4; hit_f = 5.0 / 9.0; }
        else if (ok5) { hit_uv = suv5; hit_f = 4.0 / 9.0; }
        else if (ok6) { hit_uv = suv6; hit_f = 3.0 / 9.0; }
        else if (ok7) { hit_uv = suv7; hit_f = 2.0 / 9.0; }
        else if (ok8) { hit_uv = suv8; hit_f = 1.0 / 9.0; }
        let ex = min(hit_uv.x, 1.0 - hit_uv.x);
        let ey = min(hit_uv.y, 1.0 - hit_uv.y);
        let ef = clamp(min(ex, ey) * pfx.p.w * 4.0, 0.0, 1.0);
        let hw = clamp(hit_f * ef * up_w * pfx.p.x, 0.0, 1.0);
        let hc = sample_clamped(hit_uv).rgb * tr;
        col = vec4f(mix(c0.rgb, hc, hw), c0.a);
      }
    }
    default: {
      col = sample_clamped(in.uv);
    }
  }
  let out_max = select(1.0, 65504.0, kind >= 8);
  return vec4f(clamp(col.rgb, vec3f(0.0), vec3f(out_max)), clamp(col.a, 0.0, 1.0));
}
`;

const GLSL_M15_SKY_HELPER = `
vec3 evalSkyRgb(vec3 dir, vec4 skyZenith, vec4 skyHorizon, vec4 skyGround, vec4 sunDirIbl, float hdrMax) {
  float dl = length(dir);
  vec3 d = (dl > 1e-8) ? (dir / dl) : vec3(0.0);
  float up = clamp(d.y, 0.0, 1.0);
  float dn = clamp(-d.y, 0.0, 1.0);
  float mid = 1.0 - up - dn;
  vec3 col = skyHorizon.xyz * mid + skyZenith.xyz * up + skyGround.xyz * dn;
  float sunGlow = sunDirIbl.w;
  if (sunGlow > 0.0) {
    float sl = length(sunDirIbl.xyz);
    vec3 sdir = (sl > 1e-8) ? (sunDirIbl.xyz / sl) : vec3(0.0, 1.0, 0.0);
    float sd = max(dot(d, sdir), 0.0);
    float g2 = sd * sd;
    float g8 = g2 * g2 * g2 * g2;
    float g32 = g8 * g8 * g8 * g8;
    col += vec3(1.0, 0.96, 0.85) * (g32 * sunGlow);
  }
  return clamp(col, 0.0, hdrMax);
}
`;

const GLSL_M15_VS_SHADOW = `#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
uniform vec4 u_env[9];
void main() {
  mat4 lvp = mat4(u_env[0], u_env[1], u_env[2], u_env[3]);
  vec4 lc = lvp * vec4(a_pos, 1.0);
  lc.z = lc.z * 2.0 - lc.w;
  gl_Position = lc;
}`;

const GLSL_M15_VS_SHADOW_INST = `#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=4) in vec4 a_mx;
layout(location=5) in vec4 a_my;
layout(location=6) in vec4 a_mz;
layout(location=7) in vec4 a_mw;
layout(location=8) in vec4 a_tint;
uniform vec4 u_env[9];
void main() {
  mat4 modm = mat4(a_mx, a_my, a_mz, a_mw);
  mat4 lvp = mat4(u_env[0], u_env[1], u_env[2], u_env[3]);
  vec4 lc = lvp * (modm * vec4(a_pos, 1.0));
  lc.z = lc.z * 2.0 - lc.w;
  gl_Position = lc;
}`;

const GLSL_M15_FS_SHADOW = `#version 300 es
precision mediump float;
out vec4 o_col;
void main() { o_col = vec4(1.0); }`;

const GLSL_M15_VS_3D_BODY = `
uniform vec4 u_data[25];
uniform vec4 u_env[9];
uniform vec4 u_ext[59];
uniform float u_flip_y;
bool extIsActive() {
  return u_ext[0].x > 0.5 || u_ext[0].y > 0.0 || u_ext[0].w > 0.0
    || u_ext[2].w > 0.5 || u_ext[10].x > 0.5
    || u_ext[9].x > 0.5 || u_ext[9].z > 0.0;
}
out vec3 v_wpos;
out vec3 v_wnrm;
out vec2 v_uv;
out vec3 v_other;
out vec3 v_dir0;
out vec3 v_base_rgb;
out float v_alpha;
vec3 evalLight(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {
  int kind = int(pk.w + 0.5);
  if (kind == 0) return vec3(0.0);
  vec3 lvec = vec3(0.0);
  float atten = 0.0;
  if (kind == 1) {
    float ll = length(dr.xyz);
    lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);
    atten = 1.0;
  } else {
    vec3 toL = pk.xyz - wpos;
    float dist = length(toL);
    if (dist <= 0.0001) return vec3(0.0);
    lvec = toL / dist;
    float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;
    float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      float al = length(dr.xyz);
      vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);
      float ct = dot(-lvec, axis);
      float span = max(cp.x - cp.y, 0.0001);
      atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);
    } else {
      atten = dAtt;
    }
  }
  if (atten <= 0.0) return vec3(0.0);
  float ndl = max(dot(nn, lvec), 0.0);
  float spec = 0.0;
  if (ndl > 0.0 && matSpec > 0.0) {
    vec3 hv = lvec + vdir;
    float hl = length(hv);
    vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);
    float ndh = max(dot(nn, hn), 0.0);
    if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;
  }
  return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (ci.w * atten);
}
void shadeVert(vec3 wpos, vec3 n, vec2 uv, vec4 vcol) {
  mat4 mvp = mat4(u_data[0], u_data[1], u_data[2], u_data[3]);
  vec4 clip = mvp * vec4(wpos, 1.0);
  clip.z = clip.z * 2.0 - clip.w;
  clip.y *= u_flip_y;
  gl_Position = clip;
  v_wpos = wpos;
  float nl = length(n);
  vec3 nn = (nl > 1e-8) ? (n / nl) : vec3(0.0);
  v_wnrm = nn;
  v_uv = uv;
  vec3 vd = u_data[4].xyz - wpos;
  float vl = length(vd);
  vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0);
  vec3 baseRgb = vcol.rgb * u_data[6].rgb;
  float baseA = vcol.a * u_data[6].a;
  float metal = clamp(u_data[7].x, 0.0, 1.0);
  float sm = clamp(1.0 - u_data[7].y, 0.0, 1.0);
  float shininess = 4.0 + 124.0 * sm * sm;
  float diffFactor = 1.0 - 0.5 * metal;
  vec3 specTint = vec3(1.0) + (baseRgb - vec3(1.0)) * metal;
  int vsPbrFlags = int(u_data[4].w + 0.5);
  if (vsPbrFlags != 0 || extIsActive()) {
    v_other = vec3(0.0);
    v_dir0 = vec3(0.0);
  } else {
    vec3 other = baseRgb * (u_data[5].rgb * u_data[5].w);
    vec3 dir0 = evalLight(wpos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u_data[7].z, u_data[9], u_data[10], u_data[11], u_data[12]);
    for (int i = 1; i < 4; i++) {
      int b = 9 + i * 4;
      other += evalLight(wpos, nn, vdir, baseRgb, diffFactor, specTint, shininess, u_data[7].z, u_data[b], u_data[b+1], u_data[b+2], u_data[b+3]);
    }
    other += u_data[8].rgb * u_data[7].w;
    if (u_env[4].x < 0.5) {
      vec3 sum = other + dir0;
      float hdrMaxV = (u_data[24].w > 0.5) ? 65504.0 : 1.0;
      v_other = ((u_env[5].w > 0.5 && u_env[6].w > 0.0) || u_data[24].w > 0.5) ? sum : clamp(sum, 0.0, hdrMaxV);
      v_dir0 = vec3(0.0);
    } else {
      v_other = other;
      v_dir0 = dir0;
    }
  }
  v_base_rgb = baseRgb;
  v_alpha = clamp(baseA, 0.0, 1.0);
}`;

const GLSL_M15_VS_3D = `#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
` + GLSL_M15_VS_3D_BODY + `
void main() { shadeVert(a_pos, a_nrm, a_uv, a_col); }`;

const GLSL_M15_VS_3D_INST = `#version 300 es
precision highp float;
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec2 a_uv;
layout(location=3) in vec4 a_col;
layout(location=4) in vec4 a_mx;
layout(location=5) in vec4 a_my;
layout(location=6) in vec4 a_mz;
layout(location=7) in vec4 a_mw;
layout(location=8) in vec4 a_tint;
` + GLSL_M15_VS_3D_BODY + `
void main() {
  mat4 modm = mat4(a_mx, a_my, a_mz, a_mw);
  vec3 wpos = (modm * vec4(a_pos, 1.0)).xyz;
  vec3 wn = (modm * vec4(a_nrm, 0.0)).xyz;
  shadeVert(wpos, wn, a_uv, a_col * a_tint);
}`;

const GLSL_M15_FS_3D = `#version 300 es
precision highp float;
in vec3 v_wpos;
in vec3 v_wnrm;
in vec2 v_uv;
in vec3 v_other;
in vec3 v_dir0;
in vec3 v_base_rgb;
in float v_alpha;
uniform vec4 u_data[25];
uniform vec4 u_env[9];
uniform vec4 u_ext[59];
uniform sampler2D u_tex;
uniform sampler2D u_shadow_tex;
uniform sampler2D u_normal_tex;
uniform sampler2D u_mr_tex;
uniform sampler2D u_em_tex;
out vec4 o_col;
` + GLSL_M15_SKY_HELPER + `
vec3 evalLightFs(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float diffFactor, vec3 specTint, float shininess, float matSpec, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {
  int kind = int(pk.w + 0.5);
  if (kind == 0) return vec3(0.0);
  vec3 lvec = vec3(0.0);
  float atten = 0.0;
  if (kind == 1) {
    float ll = length(dr.xyz);
    lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);
    atten = 1.0;
  } else {
    vec3 toL = pk.xyz - wpos;
    float dist = length(toL);
    if (dist <= 0.0001) return vec3(0.0);
    lvec = toL / dist;
    float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;
    float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      float al = length(dr.xyz);
      vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);
      float ct = dot(-lvec, axis);
      float span = max(cp.x - cp.y, 0.0001);
      atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);
    } else {
      atten = dAtt;
    }
  }
  if (atten <= 0.0) return vec3(0.0);
  float ndl = max(dot(nn, lvec), 0.0);
  float spec = 0.0;
  if (ndl > 0.0 && matSpec > 0.0) {
    vec3 hv = lvec + vdir;
    float hl = length(hv);
    vec3 hn = (hl > 1e-8) ? (hv / hl) : vec3(0.0);
    float ndh = max(dot(nn, hn), 0.0);
    if (ndh > 0.0) spec = pow(ndh, shininess) * matSpec;
  }
  return (baseRgb * diffFactor * ndl + specTint * spec) * ci.xyz * (ci.w * atten);
}
bool extIsActiveFs() {
  return u_ext[0].x > 0.5 || u_ext[0].y > 0.0 || u_ext[0].w > 0.0
    || u_ext[2].w > 0.5 || u_ext[10].x > 0.5
    || u_ext[9].x > 0.5 || u_ext[9].z > 0.0;
}
float ggxNdf(float ndh, float a2) {
  float d = ndh * ndh * (a2 - 1.0) + 1.0;
  return a2 / max(3.14159265 * d * d, 1e-6);
}
float smithGgx(float ndv, float ndl, float k) {
  return (ndv / max(ndv * (1.0 - k) + k, 1e-6)) * (ndl / max(ndl * (1.0 - k) + k, 1e-6));
}
vec3 srgbToLin3(vec3 c) {
  vec3 cl = clamp(c, 0.0, 1.0);
  return mix(cl / 12.92, pow((cl + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), cl));
}
vec3 evalGgxLightFs(vec3 wpos, vec3 nn, vec3 vdir, vec3 baseRgb, float metal, float rough, vec4 pk, vec4 dr, vec4 ci, vec4 cp) {
  int kind = int(pk.w + 0.5);
  if (kind == 0) return vec3(0.0);
  vec3 lvec = vec3(0.0);
  float atten = 0.0;
  if (kind == 1) {
    float ll = length(dr.xyz);
    lvec = (ll > 1e-8) ? (dr.xyz / ll) : vec3(0.0);
    atten = 1.0;
  } else {
    vec3 toL = pk.xyz - wpos;
    float dist = length(toL);
    if (dist <= 0.0001) return vec3(0.0);
    lvec = toL / dist;
    float norm = (dr.w > 0.001) ? clamp(1.0 - dist / dr.w, 0.0, 1.0) : 1.0;
    float dAtt = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
    if (kind == 3) {
      float al = length(dr.xyz);
      vec3 axis = (al > 1e-8) ? (dr.xyz / al) : vec3(0.0);
      float ct = dot(-lvec, axis);
      float span = max(cp.x - cp.y, 0.0001);
      atten = dAtt * clamp((ct - cp.y) / span, 0.0, 1.0);
    } else {
      atten = dAtt;
    }
  }
  if (atten <= 0.0) return vec3(0.0);
  float ndl = max(dot(nn, lvec), 0.0);
  float ndv = max(dot(nn, vdir), 0.001);
  float r = clamp(rough, 0.04, 1.0);
  float a = r * r;
  float a2 = a * a;
  float k = ((r + 1.0) * (r + 1.0)) * 0.125;
  float iorS = clamp(u_ext[10].y, 0.0, 2.0);
  vec3 f0 = mix(vec3(0.04 * iorS), baseRgb, metal);
  vec3 diff = vec3(0.0);
  vec3 spec = vec3(0.0);
  if (ndl > 0.0) {
    vec3 hv = lvec + vdir;
    float hl = length(hv);
    vec3 hn = (hl > 1e-8) ? (hv / hl) : nn;
    float ndh = max(dot(nn, hn), 0.0);
    float hdv = max(dot(hn, vdir), 0.0);
    float om = 1.0 - hdv; float om2 = om * om; float sch = om2 * om2 * om;
    vec3 fr = f0 + (1.0 - f0) * sch;
    vec3 kd = (vec3(1.0) - fr) * (1.0 - metal);
    diff = kd * baseRgb * ndl;
    float denom = max(4.0 * ndv * ndl, 1e-4);
    spec = fr * (ggxNdf(ndh, a2) * smithGgx(ndv, ndl, k) / denom) * ndl;
    if (u_ext[0].y > 0.0) {
      float cr = clamp(u_ext[0].z, 0.04, 1.0);
      float ca2 = cr * cr * cr * cr;
      float ck = ((cr + 1.0) * (cr + 1.0)) * 0.125;
      float cf = (0.04 + 0.96 * sch) * clamp(u_ext[0].y, 0.0, 1.0);
      float cs = (ggxNdf(ndh, ca2) * smithGgx(ndv, ndl, ck) / denom) * cf * ndl;
      spec = spec * (1.0 - cf * 0.5) + vec3(cs);
    }
  }
  vec3 sss = vec3(0.0);
  if (u_ext[0].w > 0.0) {
    float wrap = clamp(u_ext[1].w, 0.0, 1.0);
    float wndl = clamp((dot(nn, lvec) + wrap) / (1.0 + wrap), 0.0, 1.0);
    float back = max(dot(vdir, -lvec), 0.0);
    float sa = (wndl * 0.5 + back * back * 0.5) * clamp(u_ext[0].w, 0.0, 2.0) * (1.0 - metal);
    sss = srgbToLin3(u_ext[1].xyz) * baseRgb * sa;
  }
  return (diff + spec + sss) * ci.xyz * (ci.w * atten);
}
vec2 vogelSample(int i, int total, float rot) {
  float r = sqrt((float(i) + 0.5) / float(total));
  float th = float(i) * 2.39996323 + rot;
  return vec2(cos(th) * r, sin(th) * r);
}
vec3 applyFog3d(vec3 col, vec3 wpos, vec3 camPos, float hdrMax) {
  float mode = u_ext[2].w;
  if (mode < 0.5 || u_ext[4].z <= 0.0) return col;
  float dist = length(wpos - camPos);
  float fd = 0.0;
  if (mode < 1.5) fd = clamp((dist - u_ext[3].x) / max(u_ext[3].y - u_ext[3].x, 0.0001), 0.0, 1.0);
  else if (mode < 2.5) fd = clamp(1.0 - exp(-u_ext[3].z * dist), 0.0, 1.0);
  else { float d = u_ext[3].z * dist; fd = clamp(1.0 - exp(-(d * d)), 0.0, 1.0); }
  float fh = 0.0;
  if (u_ext[4].y > 0.0 && u_ext[3].w > 0.0) {
    float dy = max(wpos.y - u_ext[4].x, 0.0);
    fh = clamp(exp(-dy * u_ext[3].w) * u_ext[4].y * (1.0 - exp(-dist * 0.08)), 0.0, 1.0);
  }
  float ff = clamp(max(fd, fh), 0.0, u_ext[4].z);
  vec3 fcol = u_ext[2].xyz;
  if (u_ext[4].w > 0.0) {
    fcol = mix(fcol, evalSkyRgb(wpos - camPos, u_env[5], u_env[6], u_env[7], u_env[8], hdrMax), u_ext[4].w);
  }
  return mix(col, fcol, ff);
}
void main() {
  float sh = 1.0;
  if (u_env[4].x > 0.5) {
    bool useCsm = u_ext[9].x > 0.5;
    float camDist = length(v_wpos - u_data[4].xyz);
    bool useC1 = useCsm && (camDist > u_ext[9].y);
    mat4 lvp = useC1 ? mat4(u_ext[5], u_ext[6], u_ext[7], u_ext[8]) : mat4(u_env[0], u_env[1], u_env[2], u_env[3]);
    vec4 lc = lvp * vec4(v_wpos, 1.0);
    if (lc.w > 1e-6) {
      vec3 ndc = lc.xyz / lc.w;
      float uxLoc = ndc.x * 0.5 + 0.5;
      float uvy = ndc.y * 0.5 + 0.5;
      if (ndc.z >= 0.0 && ndc.z <= 1.0 && uxLoc >= 0.0 && uxLoc <= 1.0 && uvy >= 0.0 && uvy <= 1.0) {
        float invSz = u_env[4].w;
        float bias = useC1 ? u_ext[9].w : u_env[4].y;
        float halfTx = useCsm ? (0.25 * invSz) : (0.5 * invSz);
        float uMin = useCsm ? (useC1 ? (0.5 + halfTx) : halfTx) : halfTx;
        float uMax = useCsm ? (useC1 ? (1.0 - halfTx) : (0.5 - halfTx)) : (1.0 - halfTx);
        float uvx = useCsm ? ((useC1 ? 0.5 : 0.0) + uxLoc * 0.5) : uxLoc;
        float uScale = useCsm ? 0.5 : 1.0;
        if (u_ext[9].z > 0.0) {
          float h = fract(sin(v_wpos.x * 12.9898 + v_wpos.z * 78.233) * 43758.5453);
          float rot = h * 6.2831853;
          float sr = u_ext[9].z * invSz;
          float bsum = 0.0; float bcnt = 0.0;
          for (int bi = 0; bi < 8; bi++) {
            vec2 off = vogelSample(bi, 8, rot);
            float md = texture(u_shadow_tex, vec2(clamp(uvx + off.x * sr * uScale, uMin, uMax), clamp(uvy + off.y * sr, 0.0, 1.0))).r;
            if (ndc.z - bias > md) { bsum += md; bcnt += 1.0; }
          }
          if (bcnt > 0.0) {
            float avgb = bsum / bcnt;
            float pen = clamp((ndc.z - avgb) / max(avgb, 0.02), 0.15, 1.5) * u_ext[9].z * invSz;
            float occ = 0.0;
            for (int pi = 0; pi < 16; pi++) {
              vec2 off = vogelSample(pi, 16, rot);
              float md = texture(u_shadow_tex, vec2(clamp(uvx + off.x * pen * uScale, uMin, uMax), clamp(uvy + off.y * pen, 0.0, 1.0))).r;
              if (ndc.z - bias > md) occ += 1.0;
            }
            sh = 1.0 - (occ / 16.0) * u_env[4].z;
          }
        } else {
          float occ = 0.0;
          for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
              float md = texture(u_shadow_tex, vec2(clamp(uvx + float(dx) * invSz * uScale, uMin, uMax), clamp(uvy + float(dy) * invSz, 0.0, 1.0))).r;
              if (ndc.z - bias > md) occ += 1.0;
            }
          }
          sh = 1.0 - (occ / 9.0) * u_env[4].z;
        }
      }
    }
  }
  int pbrFlags = int(u_data[4].w + 0.5);
  bool extOn = extIsActiveFs();
  bool ggxOn = u_ext[0].x > 0.5 || u_ext[0].y > 0.0 || u_ext[0].w > 0.0;
  if (pbrFlags != 0 || extOn) {
    vec4 alb = texture(u_tex, v_uv);
    vec3 baseRgb = (ggxOn ? srgbToLin3(v_base_rgb) : v_base_rgb) * alb.xyz;
    float nl = length(v_wnrm);
    vec3 nn = (nl > 1e-8) ? (v_wnrm / nl) : vec3(0.0, 1.0, 0.0);
    if ((pbrFlags & 1) != 0) {
      vec3 dp1 = dFdx(v_wpos);
      vec3 dp2 = dFdy(v_wpos);
      vec2 duv1 = dFdx(v_uv);
      vec2 duv2 = dFdy(v_uv);
      float det = duv1.x * duv2.y - duv2.x * duv1.y;
      vec3 t = vec3(0.0);
      vec3 b = vec3(0.0);
      if (abs(det) > 1e-8) {
        float invD = 1.0 / det;
        vec3 tr = (dp1 * duv2.y - dp2 * duv1.y) * invD;
        vec3 br = (dp2 * duv1.x - dp1 * duv2.x) * invD;
        t = tr - nn * dot(nn, tr);
        b = br - nn * dot(nn, br);
        float tl = length(t);
        float bl = length(b);
        t = (tl > 1e-8) ? (t / tl) : vec3(0.0);
        b = (bl > 1e-8) ? (b / bl) : vec3(0.0);
      }
      if (dot(t, t) <= 1e-8 || dot(b, b) <= 1e-8) {
        vec3 up = (abs(nn.y) < 0.999) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        t = normalize(cross(up, nn));
        b = cross(nn, t);
      }
      vec3 nm = texture(u_normal_tex, v_uv).xyz * 2.0 - 1.0;
      nm.xy *= u_data[8].w;
      float ml = length(nm);
      nm = (ml > 1e-8) ? (nm / ml) : vec3(0.0, 0.0, 1.0);
      vec3 pn = t * nm.x + b * nm.y + nn * nm.z;
      float pl = length(pn);
      if (pl > 1e-8) nn = pn / pl;
    }
    float effMetal = clamp(u_data[7].x, 0.0, 1.0);
    float effRough = clamp(u_data[7].y, 0.04, 1.0);
    float ao = 1.0;
    if ((pbrFlags & 2) != 0) {
      vec3 mr = texture(u_mr_tex, v_uv).xyz;
      if ((pbrFlags & 8) != 0) {
        ao = 1.0 + (mr.x - 1.0) * u_data[24].z;
      }
      effRough = clamp(u_data[7].y * mr.y, 0.04, 1.0);
      effMetal = clamp(u_data[7].x * mr.z, 0.0, 1.0);
    }
    float sm = clamp(1.0 - effRough, 0.0, 1.0);
    float shininess = 4.0 + 124.0 * sm * sm;
    float diffF = 1.0 - 0.5 * effMetal;
    vec3 specTint = vec3(1.0) + (baseRgb - vec3(1.0)) * effMetal;
    vec3 vd = u_data[4].xyz - v_wpos;
    float vl = length(vd);
    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0, 0.0, 1.0);
    vec3 litPbr = baseRgb * (u_data[5].xyz * u_data[5].w * ao);
    int extraCnt = min(int(u_ext[10].x + 0.5), 12);
    if (ggxOn) {
      litPbr += evalGgxLightFs(v_wpos, nn, vdir, baseRgb, effMetal, effRough, u_data[9], u_data[10], u_data[11], u_data[12]) * sh;
      for (int i = 1; i < 4; i++) {
        int bi = 9 + i * 4;
        litPbr += evalGgxLightFs(v_wpos, nn, vdir, baseRgb, effMetal, effRough, u_data[bi], u_data[bi+1], u_data[bi+2], u_data[bi+3]);
      }
      for (int ei = 0; ei < 12; ei++) {
        if (ei >= extraCnt) break;
        int eb = 11 + ei * 4;
        litPbr += evalGgxLightFs(v_wpos, nn, vdir, baseRgb, effMetal, effRough, u_ext[eb], u_ext[eb+1], u_ext[eb+2], u_ext[eb+3]);
      }
    } else {
      litPbr += evalLightFs(v_wpos, nn, vdir, baseRgb, diffF, specTint, shininess, u_data[7].z, u_data[9], u_data[10], u_data[11], u_data[12]) * sh;
      for (int i = 1; i < 4; i++) {
        int bi = 9 + i * 4;
        litPbr += evalLightFs(v_wpos, nn, vdir, baseRgb, diffF, specTint, shininess, u_data[7].z, u_data[bi], u_data[bi+1], u_data[bi+2], u_data[bi+3]);
      }
      for (int ei = 0; ei < 12; ei++) {
        if (ei >= extraCnt) break;
        int eb = 11 + ei * 4;
        litPbr += evalLightFs(v_wpos, nn, vdir, baseRgb, diffF, specTint, shininess, u_data[7].z, u_ext[eb], u_ext[eb+1], u_ext[eb+2], u_ext[eb+3]);
      }
    }
    float hdrMaxP = (u_data[24].w > 0.5) ? 65504.0 : 1.0;
    if (u_env[5].w > 0.5 && u_env[6].w > 0.0) {
      vec3 hemi = evalSkyRgb(nn, u_env[5], u_env[6], u_env[7], u_env[8], hdrMaxP);
      vec3 refl = nn * (2.0 * dot(nn, vdir)) - vdir;
      vec3 envS = evalSkyRgb(refl, u_env[5], u_env[6], u_env[7], u_env[8], hdrMaxP);
      float ccBoost = (u_ext[0].y > 0.0) ? (u_ext[0].y * (1.0 - u_ext[0].z) * 0.5) : 0.0;
      float sw = (0.25 + 0.75 * effMetal) * sm + ccBoost;
      litPbr += (baseRgb * hemi * 0.5 * ao + envS * sw) * u_env[6].w;
    }
    vec3 em = (ggxOn ? srgbToLin3(u_data[8].xyz) : u_data[8].xyz) * u_data[7].w;
    if ((pbrFlags & 4) != 0) {
      em *= texture(u_em_tex, v_uv).xyz;
    }
    litPbr += em;
    litPbr = applyFog3d(litPbr, v_wpos, u_data[4].xyz, hdrMaxP);
    vec4 outPbr = vec4(clamp(litPbr, 0.0, hdrMaxP), clamp(v_alpha * alb.w, 0.0, 1.0));
    if (outPbr.a <= 0.0) discard;
    o_col = outPbr;
    return;
  }
  float hdrMax = (u_data[24].w > 0.5) ? 65504.0 : 1.0;
  vec3 lit = v_other + v_dir0 * sh;
  if (u_env[5].w > 0.5 && u_env[6].w > 0.0) {
    float nl = length(v_wnrm);
    vec3 wn = (nl > 1e-8) ? (v_wnrm / nl) : vec3(0.0, 1.0, 0.0);
    vec3 hemi = evalSkyRgb(wn, u_env[5], u_env[6], u_env[7], u_env[8], hdrMax);
    vec3 vd = u_data[4].xyz - v_wpos;
    float vl = length(vd);
    vec3 vdir = (vl > 1e-8) ? (vd / vl) : vec3(0.0, 0.0, 1.0);
    vec3 refl = wn * (2.0 * dot(wn, vdir)) - vdir;
    vec3 envS = evalSkyRgb(refl, u_env[5], u_env[6], u_env[7], u_env[8], hdrMax);
    float metal = clamp(u_data[7].x, 0.0, 1.0);
    float sm = clamp(1.0 - u_data[7].y, 0.0, 1.0);
    float specW = (0.25 + 0.75 * metal) * sm;
    lit += (v_base_rgb * hemi * 0.5 + envS * specW) * u_env[6].w;
  }
  vec4 col = texture(u_tex, v_uv) * vec4(clamp(lit, 0.0, hdrMax), v_alpha);
  if (col.a <= 0.0) discard;
  o_col = col;
}`;

const GLSL_M15_VS_SKY = `#version 300 es
precision highp float;
uniform float u_flip_y;
out vec2 v_ndc;
void main() {
  float x = (gl_VertexID == 1) ? 3.0 : -1.0;
  float y = (gl_VertexID == 2) ? 3.0 : -1.0;
  gl_Position = vec4(x, y * u_flip_y, 1.0, 1.0);
  v_ndc = vec2(x, y);
}`;

const GLSL_M15_FS_SKY = `#version 300 es
precision highp float;
in vec2 v_ndc;
uniform vec4 u_sky[5];
uniform vec4 u_env[9];
out vec4 o_col;
` + GLSL_M15_SKY_HELPER + `
void main() {
  mat4 invVp = mat4(u_sky[0], u_sky[1], u_sky[2], u_sky[3]);
  vec4 farH = invVp * vec4(v_ndc.x, v_ndc.y, 1.0, 1.0);
  vec3 farP = (abs(farH.w) > 1e-6) ? (farH.xyz / farH.w) : vec3(0.0, 1.0, 0.0);
  vec3 dir = farP - u_sky[4].xyz;
  float hdrMax = (u_sky[4].w > 1.5) ? 65504.0 : 1.0;
  o_col = vec4(evalSkyRgb(dir, u_env[5], u_env[6], u_env[7], u_env[8], hdrMax), 1.0);
}`;

const GLSL_M15_VS_2D = `#version 300 es
precision highp float;
layout(location=0) in vec2 a_pos;
layout(location=1) in vec2 a_uv;
layout(location=2) in vec4 a_col;
uniform vec2 u_viewport;
uniform float u_flip_y;
out vec2 v_uv;
out vec4 v_col;
void main() {
  float nx = (a_pos.x / u_viewport.x) * 2.0 - 1.0;
  float ny = (1.0 - (a_pos.y / u_viewport.y) * 2.0) * u_flip_y;
  gl_Position = vec4(nx, ny, 0.0, 1.0);
  v_uv = a_uv;
  v_col = a_col;
}`;

const GLSL_M15_VS_POSTFX = `#version 300 es
precision highp float;
layout(location=0) in vec2 a_pos;
layout(location=1) in vec2 a_uv;
uniform vec4 u_vp;
uniform float u_flip_y;
out vec2 v_uv;
void main() {
  float nx = (a_pos.x / u_vp.x) * 2.0 - 1.0;
  float ny = (1.0 - (a_pos.y / u_vp.y) * 2.0) * u_flip_y;
  gl_Position = vec4(nx, ny, 0.0, 1.0);
  v_uv = a_uv;
}`;

const GLSL_M15_FS_POSTFX = `#version 300 es
precision highp float;
in vec2 v_uv;
uniform vec4 u_vp;
uniform vec4 u_meta;
uniform vec4 u_p;
uniform vec4 u_tint;
uniform sampler2D u_src;
uniform sampler2D u_depth;
out vec4 o_col;
float lumaRgb(vec3 c) { return c.r * 0.299 + c.g * 0.587 + c.b * 0.114; }
vec4 sampleClamped(vec2 uv) { return texture(u_src, clamp(uv, 0.0, 1.0)); }
float sampleDepthClamped(vec2 uv) { return texture(u_depth, clamp(uv, 0.0, 1.0)).r; }
vec3 agxPoly(vec3 x) {
  vec3 x2 = x * x;
  vec3 x4 = x2 * x2;
  return x4 * x2 * 15.5 - x4 * x * 40.14 + x4 * 31.96 - x2 * x * 6.868 + x2 * 0.4298 + x * 0.1191 - vec3(0.00232);
}
vec3 dkPrefilter(vec3 c, float thr, float knee) {
  if (thr <= 0.0) return max(c, vec3(0.0));
  float br = max(c.r, max(c.g, c.b));
  float kn = max(knee, 0.0001);
  float soft = clamp(br - thr + kn, 0.0, 2.0 * kn);
  float sc = (soft * soft) / (4.0 * kn);
  float contrib = max(sc, br - thr) / max(br, 0.0001);
  return max(c, vec3(0.0)) * max(contrib, 0.0);
}
float aoTap(float d0, float ds, float bias) {
  float diff = d0 - ds;
  return (diff > bias && diff < 0.25) ? clamp((diff - bias) * 16.0, 0.0, 1.0) : 0.0;
}
vec3 bloomTap(vec2 uv, float thr) {
  vec3 s = sampleClamped(uv).rgb;
  float w = clamp((lumaRgb(s) - thr) / max(1.0 - thr, 0.001), 0.0, 1.0);
  return s * w;
}
void main() {
  float u = v_uv.x, v = v_uv.y;
  float fw = max(u_vp.z, 1.0), fh = max(u_vp.w, 1.0);
  float py = v * fh;
  int kind = int(u_meta.x + 0.5);
  float time = u_meta.y;
  vec3 tr = u_tint.rgb;
  vec4 col = vec4(0.0, 0.0, 0.0, 1.0);
  if (kind == 0) {
    vec4 c = sampleClamped(v_uv);
    col = vec4(c.rgb * tr, c.a);
  } else if (kind == 1) {
    vec4 b = sampleClamped(v_uv);
    float tx = u_p.z / fw, ty = u_p.z / fh;
    vec3 sum = bloomTap(vec2(u + tx, v), u_p.x) + bloomTap(vec2(u - tx, v), u_p.x)
             + bloomTap(vec2(u, v + ty), u_p.x) + bloomTap(vec2(u, v - ty), u_p.x);
    col = vec4(b.rgb + sum * (u_p.y * 0.25), b.a);
  } else if (kind == 2) {
    float dx = u * 2.0 - 1.0, dy = v * 2.0 - 1.0;
    float r2 = dx * dx + dy * dy;
    float w = 1.0 + u_p.y * r2;
    float cu = dx * w * 0.5 + 0.5, cv = dy * w * 0.5 + 0.5;
    bool oob = cu < 0.0 || cu > 1.0 || cv < 0.0 || cv > 1.0;
    vec4 src = sampleClamped(vec2(cu, cv));
    float scan = 1.0 - u_p.x * (0.5 + 0.5 * sin(py * 3.14159265));
    float vig = clamp(1.0 - u_p.z * r2 * 0.5, 0.0, 1.0);
    col = vec4(oob ? vec3(0.0) : (src.rgb * (scan * vig) * tr), src.a);
  } else if (kind == 3) {
    float dx = u_p.x / fw;
    vec4 c = sampleClamped(v_uv);
    col = vec4(sampleClamped(vec2(u + dx, v)).r * tr.r, c.g * tr.g, sampleClamped(vec2(u - dx, v)).b * tr.b, c.a);
  } else if (kind == 4) {
    vec4 src = sampleClamped(v_uv);
    vec3 e = (src.rgb * u_p.x - 0.5) * u_p.y + 0.5;
    float lum = lumaRgb(e);
    vec3 s = vec3(lum) + (e - vec3(lum)) * u_p.z;
    float dx = u * 2.0 - 1.0, dy = v * 2.0 - 1.0;
    float vig = clamp(1.0 - u_p.w * (dx * dx + dy * dy) * 0.5, 0.0, 1.0);
    col = vec4(s * tr * vig, src.a);
  } else if (kind == 5) {
    float ax = u_p.x / fw, ay = u_p.x / fh;
    float ox = sin(v * u_p.y + time * u_p.z) * ax;
    float oy = cos(u * u_p.y + time * u_p.z * 0.8) * ay;
    vec4 c = sampleClamped(vec2(u + ox, v + oy));
    col = vec4(c.rgb * tr, c.a);
  } else if (kind == 6) {
    float tx = 1.0 / fw, ty = 1.0 / fh;
    vec4 c0 = sampleClamped(v_uv);
    vec3 ll = sampleClamped(vec2(u - tx, v)).rgb;
    vec3 rr = sampleClamped(vec2(u + tx, v)).rgb;
    vec3 uu = sampleClamped(vec2(u, v - ty)).rgb;
    vec3 dd = sampleClamped(vec2(u, v + ty)).rgb;
    float g = clamp((abs(lumaRgb(rr) - lumaRgb(ll)) + abs(lumaRgb(dd) - lumaRgb(uu))) * u_p.x, 0.0, 1.0);
    col = vec4(tr * g, c0.a);
  } else if (kind == 7) {
    vec4 src = sampleClamped(v_uv);
    vec3 c = max(src.rgb * u_p.x, vec3(0.0));
    vec3 ins = vec3(
      c.r * 0.84247906 + c.g * 0.07843360 + c.b * 0.07922375,
      c.r * 0.04232824 + c.g * 0.87846864 + c.b * 0.07916613,
      c.r * 0.04237565 + c.g * 0.07843360 + c.b * 0.87914297);
    vec3 lv = clamp((log2(max(ins, vec3(0.0000000001))) + vec3(12.47393)) / 16.5, 0.0, 1.0);
    vec3 sig = agxPoly(lv);
    vec3 outs = vec3(
      sig.r * 1.19687901 - sig.g * 0.09802088 - sig.b * 0.09902974,
      -sig.r * 0.05289685 + sig.g * 1.15190313 - sig.b * 0.09896118,
      -sig.r * 0.05297164 - sig.g * 0.09804345 + sig.b * 1.15107367);
    vec3 pun = pow(max(outs, vec3(0.00001)), vec3(u_p.w));
    float lum = pun.r * 0.2126 + pun.g * 0.7152 + pun.b * 0.0722;
    vec3 sat = clamp(mix(vec3(lum), pun, u_p.y) * tr, 0.0, 1.0);
    float invG = 1.0 / max(u_p.z, 0.1);
    col = vec4(clamp(pow(max(sat, vec3(0.00001)), vec3(invG)), 0.0, 1.0), src.a);
  } else if (kind == 8) {
    vec2 h = vec2(u_p.z / fw, u_p.z / fh);
    vec3 c0 = sampleClamped(v_uv).rgb * 4.0;
    vec3 c1 = sampleClamped(v_uv + vec2(-h.x, -h.y)).rgb;
    vec3 c2 = sampleClamped(v_uv + vec2(h.x, -h.y)).rgb;
    vec3 c3 = sampleClamped(v_uv + vec2(-h.x, h.y)).rgb;
    vec3 c4 = sampleClamped(v_uv + vec2(h.x, h.y)).rgb;
    vec3 avg = (c0 + c1 + c2 + c3 + c4) * 0.125;
    col = vec4(dkPrefilter(avg, u_p.x, u_p.y), 1.0);
  } else if (kind == 9) {
    vec2 h = vec2(u_p.y / fw, u_p.y / fh);
    vec3 s = sampleClamped(v_uv + vec2(-h.x * 2.0, 0.0)).rgb;
    s += sampleClamped(v_uv + vec2(-h.x, h.y)).rgb * 2.0;
    s += sampleClamped(v_uv + vec2(0.0, h.y * 2.0)).rgb;
    s += sampleClamped(v_uv + vec2(h.x, h.y)).rgb * 2.0;
    s += sampleClamped(v_uv + vec2(h.x * 2.0, 0.0)).rgb;
    s += sampleClamped(v_uv + vec2(h.x, -h.y)).rgb * 2.0;
    s += sampleClamped(v_uv + vec2(0.0, -h.y * 2.0)).rgb;
    s += sampleClamped(v_uv + vec2(-h.x, -h.y)).rgb * 2.0;
    col = vec4((s * (u_p.x / 12.0)) * tr, 1.0);
  } else if (kind == 10) {
    vec4 c0 = sampleClamped(v_uv);
    float d0 = sampleDepthClamped(v_uv);
    float rng = max(u_p.y, 0.001);
    float dCoc = clamp(abs(d0 - u_p.x) / rng, 0.0, 1.0);
    float tCoc = clamp(abs(v - 0.5) * 2.0 - 0.18, 0.0, 1.0) / 0.82;
    float coc = clamp(mix(dCoc, max(dCoc * 0.5, tCoc), u_p.w), 0.0, 1.0);
    float rad = coc * u_p.z;
    if (rad <= 0.15) {
      col = c0;
    } else {
      float tx = rad / fw, ty = rad / fh;
      vec3 acc = c0.rgb;
      float wsum = 1.0;
      vec2 offs[8];
      offs[0] = vec2(tx * 0.5, 0.0); offs[1] = vec2(-tx * 0.5, 0.0);
      offs[2] = vec2(0.0, ty * 0.5); offs[3] = vec2(0.0, -ty * 0.5);
      offs[4] = vec2(tx * 0.707, ty * 0.707); offs[5] = vec2(-tx * 0.707, ty * 0.707);
      offs[6] = vec2(tx * 0.707, -ty * 0.707); offs[7] = vec2(-tx * 0.707, -ty * 0.707);
      for (int i = 0; i < 8; i++) {
        vec2 suv = v_uv + offs[i];
        float wt = 0.25 + clamp(abs(sampleDepthClamped(suv) - u_p.x) / rng, 0.0, 1.0);
        acc += sampleClamped(suv).rgb * wt;
        wsum += wt;
      }
      col = vec4(acc / max(wsum, 0.001), c0.a);
    }
  } else if (kind == 11) {
    vec4 c0 = sampleClamped(v_uv);
    float d0 = sampleDepthClamped(v_uv);
    if (d0 >= 0.9999) {
      col = c0;
    } else {
      float tx = u_p.x / fw, ty = u_p.x / fh;
      float occ = aoTap(d0, sampleDepthClamped(v_uv + vec2(tx, 0.0)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(-tx, 0.0)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(0.0, ty)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(0.0, -ty)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(tx * 0.707, ty * 0.707)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(-tx * 0.707, ty * 0.707)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(tx * 0.707, -ty * 0.707)), u_p.y);
      occ += aoTap(d0, sampleDepthClamped(v_uv + vec2(-tx * 0.707, -ty * 0.707)), u_p.y);
      float ao = clamp(1.0 - (occ * 0.125) * u_p.z, 0.0, 1.0);
      vec2 sdir = vec2(tr.r * 2.0 - 1.0, tr.g * 2.0 - 1.0);
      float sx = sdir.x * (tx * 0.5), sy = sdir.y * (ty * 0.5);
      float cs = 0.0;
      for (int si = 1; si <= 6; si++) {
        cs = max(cs, aoTap(d0, sampleDepthClamped(v_uv + vec2(sx * float(si), sy * float(si))), u_p.y * 1.5));
      }
      float csh = clamp(1.0 - cs * u_p.w * 0.65, 0.0, 1.0);
      col = vec4(c0.rgb * (ao * csh), c0.a);
    }
  } else if (kind == 12) {
    vec4 c0 = sampleClamped(v_uv);
    float d0 = sampleDepthClamped(v_uv);
    float dist = max(d0 - u_p.y, 0.0);
    float fog = 1.0 - exp(-dist * u_p.x);
    vec2 sun = vec2(0.5, 0.18);
    vec2 stepUv = (sun - v_uv) * 0.125;
    float openSum = 0.0;
    for (int si = 1; si <= 8; si++) {
      float wt = 1.05 - float(si) * 0.1;
      if (sampleDepthClamped(v_uv + stepUv * float(si)) >= 0.995) openSum += wt;
    }
    float scatter = exp(-length(v_uv - sun) * u_p.w);
    float shaft = (openSum * 0.125) * scatter * u_p.z * (0.25 + 0.75 * d0);
    col = vec4(mix(c0.rgb, tr, clamp(fog, 0.0, 1.0)) + tr * shaft, c0.a);
  } else if (kind == 13) {
    float tx = 1.0 / fw, ty = 1.0 / fh;
    vec4 src = sampleClamped(v_uv);
    vec3 e = src.rgb;
    vec3 b = sampleClamped(v_uv + vec2(0.0, -ty)).rgb;
    vec3 d = sampleClamped(v_uv + vec2(-tx, 0.0)).rgb;
    vec3 f = sampleClamped(v_uv + vec2(tx, 0.0)).rgb;
    vec3 h = sampleClamped(v_uv + vec2(0.0, ty)).rgb;
    vec3 mn = min(min(b, d), min(e, min(f, h)));
    vec3 mx = max(max(b, d), max(e, max(f, h)));
    vec3 head = max(vec3(1.0) - mx, vec3(0.0));
    vec3 amp = sqrt(clamp(min(mn, head) / max(mx, vec3(0.0001)), 0.0, 1.0));
    float peak = -1.0 / mix(8.0, 5.0, clamp(u_p.x, 0.0, 1.0));
    vec3 w = amp * peak;
    vec3 num = e + (b + d + f + h) * w;
    vec3 den = max(vec3(1.0) + w * 4.0, vec3(0.0001));
    col = vec4((num / den) * tr, src.a);
  } else if (kind == 14) {
    vec4 c0 = sampleClamped(v_uv);
    float d0 = sampleDepthClamped(v_uv);
    if (d0 >= 0.9995 || u_p.x <= 0.0) {
      col = c0;
    } else {
      float tx = 1.0 / fw, ty = 1.0 / fh;
      float dl = sampleDepthClamped(v_uv + vec2(-tx, 0.0));
      float dr = sampleDepthClamped(v_uv + vec2(tx, 0.0));
      float du = sampleDepthClamped(v_uv + vec2(0.0, -ty));
      float dd = sampleDepthClamped(v_uv + vec2(0.0, ty));
      float gx = (dr - dl) * 0.5;
      float gy = (dd - du) * 0.5;
      vec3 sn = normalize(vec3(gx * 24.0, gy * 24.0, -1.0));
      float upW = clamp(-sn.y * 4.0 + 0.65, 0.0, 1.0);
      vec2 rawRd = vec2(-2.0 * sn.z * sn.x, -2.0 * sn.z * sn.y - 0.15);
      float rdLen = length(rawRd);
      vec2 rdir = rdLen > 0.0001 ? (rawRd / max(rdLen, 0.0001)) : vec2(0.0, -1.0);
      float stepPx = max(u_p.y, 4.0) * 0.125;
      float rayDz = max((gx * rdir.x + gy * rdir.y) * stepPx * 0.55, 0.0);
      vec2 hitUv = v_uv; float hitF = 0.0;
      for (int si = 1; si <= 8; si++) {
        float sf = float(si);
        vec2 suv = v_uv + vec2(rdir.x * tx, rdir.y * ty) * (stepPx * sf);
        float rayD = d0 + rayDz * sf;
        float sd = sampleDepthClamped(suv);
        if (suv.x > 0.01 && suv.x < 0.99 && suv.y > 0.01 && suv.y < 0.99 && sd < 0.999 && sd < (rayD - 0.0005) && (rayD - sd) < u_p.z && (d0 - sd) < u_p.z) {
          hitUv = suv;
          hitF = float(9 - si) / 9.0;
          break;
        }
      }
      float ex = min(hitUv.x, 1.0 - hitUv.x);
      float ey = min(hitUv.y, 1.0 - hitUv.y);
      float ef = clamp(min(ex, ey) * u_p.w * 4.0, 0.0, 1.0);
      float hw = clamp(hitF * ef * upW * u_p.x, 0.0, 1.0);
      vec3 hc = sampleClamped(hitUv).rgb * tr;
      col = vec4(mix(c0.rgb, hc, hw), c0.a);
    }
  } else {
    col = sampleClamped(v_uv);
  }
  float outMax = (kind >= 8) ? 65504.0 : 1.0;
  o_col = vec4(clamp(col.rgb, 0.0, outMax), clamp(col.a, 0.0, 1.0));
}`;

const M15_DEFAULT_LIMITS = {
  maxV3: M15_MAX_V3, maxI3: M15_MAX_I3, maxD3: M15_MAX_D3, maxU3: M15_MAX_U3,
  maxV2: M15_MAX_V2, maxI2: M15_MAX_I2, maxD2: M15_MAX_D2,
  maxTd: M15_MAX_TD, maxTp: M15_MAX_TP,
  maxSd3: M15_MAX_SD3, maxD3x: M15_MAX_D3X, maxInst: M15_MAX_INST,
  maxD2x: M15_MAX_D2X, maxRtd: M15_MAX_RTD, maxPfx: M15_MAX_PFX,
};

function resolveM15Limits(overrides = null) {
  if (!overrides || typeof overrides !== "object") return M15_DEFAULT_LIMITS;
  const out = { ...M15_DEFAULT_LIMITS };
  for (const k of Object.keys(M15_DEFAULT_LIMITS)) {
    const v = overrides[k];
    if (typeof v === "number" && Number.isFinite(v)) {
      const iv = Math.floor(v);
      if (iv >= 1) out[k] = k === "maxRtd" ? Math.min(64, iv) : iv;
    }
  }
  return out;
}

export function allocM15Scratch(e, limitsOverride = null) {
  const lim = resolveM15Limits(limitsOverride);
  const allocated = [];
  const must = (bytes) => {
    const p = e.blood_alloc(bytes, 16) >>> 0;
    if (!p) {
      for (const blk of allocated) e.blood_free(blk.p, blk.bytes);
      throw new Error(`blood_alloc(${bytes}) failed`);
    }
    allocated.push({ p, bytes });
    return { p, bytes };
  };
  return {
    lim,
    v3: must(lim.maxV3 * 36),
    i3: must(lim.maxI3 * 4),
    d3: must(lim.maxD3 * 16),
    u3: must(lim.maxU3 * UNIFORMS_3D_BYTES),
    v2: must(lim.maxV2 * 20),
    i2: must(lim.maxI2 * 4),
    d2: must(lim.maxD2 * 16),
    td: must(lim.maxTd * 16),
    tp: must(lim.maxTp),
    hdr: must(64),
    sd3: must(lim.maxSd3 * 32),
    d3x: must(lim.maxD3x * 32),
    inst: must(lim.maxInst * 80),
    d2x: must(lim.maxD2x * 32),
    rtd: must(lim.maxRtd * 32),
    pfx: must(lim.maxPfx * 64),
    env: must(M15_ENV_BYTES),
    sky: must(M15_SKY_BYTES),
    ehdr: must(64),
  };
}

export function freeM15Scratch(e, s) {
  for (const k of Object.keys(s)) {
    if (k === "lim") continue;
    if (s[k] && s[k].p) e.blood_free(s[k].p, s[k].bytes);
  }
}

function callM15Scene(e, s, width, height, tick) {
  const lim = s.lim || M15_DEFAULT_LIMITS;
  return e.fletch_web_build_m15_scene(
    width >>> 0, height >>> 0, tick >>> 0,
    s.v3.p, lim.maxV3, s.i3.p, lim.maxI3, s.d3.p, lim.maxD3, s.u3.p, lim.maxU3,
    s.v2.p, lim.maxV2, s.i2.p, lim.maxI2, s.d2.p, lim.maxD2,
    s.td.p, lim.maxTd, s.tp.p, lim.maxTp, s.hdr.p,
    s.sd3.p, lim.maxSd3, s.d3x.p, lim.maxD3x, s.inst.p, lim.maxInst,
    s.d2x.p, lim.maxD2x, s.rtd.p, lim.maxRtd, s.pfx.p, lim.maxPfx,
    s.env.p, s.sky.p, s.ehdr.p,
  ) >>> 0;
}

function readM15ExtHdr(memory, ptr) {
  const u = new Uint32Array(memory.buffer, ptr, 16);
  return {
    shadowD3Count: u[0], d3ExCount: u[1], instCount: u[2], d2ExCount: u[3],
    rtCount: u[4], postfxCount: u[5], hasSkybox: u[6], hasShadow: u[7],
    shadowMapSize: u[8],
    hasExt3d: (u[9] & 1) !== 0,
    csmEnabled: (u[9] & 2) !== 0,
    c3dDescCount: u[10],
    c3dDrawCount: u[11],
    c3dSrcBytes: u[12],
  };
}

export function readM15Ext3D(memory, ptr) {
  return new Uint8Array(memory.buffer, ptr, M15_EXT3D_BYTES).slice();
}

export function readM15Shader3DDescs(memory, ptr, count) {
  const n = count >>> 0;
  const u = new Uint32Array(memory.buffer, ptr, n * 10);
  const out = [];
  for (let i = 0; i < n; i++) {
    const b = i * 10;
    out.push({
      slot: u[b], gen: u[b + 1],
      wgslOff: u[b + 2], wgslLen: u[b + 3],
      vsOff: u[b + 4], vsLen: u[b + 5],
      vsiOff: u[b + 6], vsiLen: u[b + 7],
      fsOff: u[b + 8], fsLen: u[b + 9],
    });
  }
  return out;
}

export function readM15Shader3DDraws(memory, ptr, count) {
  const n = count >>> 0;
  return new Uint8Array(memory.buffer, ptr, n * M15_C3D_DRAW_BYTES).slice();
}

export function readM15MeshDescs(memory, ptr, count) {
  const n = count >>> 0;
  const u = new Uint32Array(memory.buffer, ptr, n * 8);
  const out = [];
  for (let i = 0; i < n; i++) {
    const b = i * 8;
    out.push({
      meshSlot: u[b],
      gen: u[b + 1],
      vertOff: u[b + 2],
      vertCount: u[b + 3],
      idxOff: u[b + 4],
      idxCount: u[b + 5],
      flags: u[b + 6],
      pad0: u[b + 7],
    });
  }
  return out;
}

export function readM15CompressedTexDescs(memory, ptr, count) {
  const n = count >>> 0;
  const u = new Uint32Array(memory.buffer, ptr, n * 8);
  const out = [];
  for (let i = 0; i < n; i++) {
    const b = i * 8;
    out.push({
      slot: u[b],
      width: u[b + 1],
      height: u[b + 2],
      fmt: u[b + 3],
      mipCount: u[b + 4],
      byteOffset: u[b + 5],
      byteLen: u[b + 6],
      pad: u[b + 7],
    });
  }
  return out;
}

function readM15D3Ex(memory, ptr, count) {
  const u = new Uint32Array(memory.buffer, ptr, count * 8);
  const out = [];
  for (let i = 0; i < count; i++) {
    const b = i * 8;
    out.push({
      firstIndex: u[b], indexCount: u[b + 1], uniformIdx: u[b + 2], texSlot: u[b + 3],
      firstInstance: u[b + 4], instanceCount: u[b + 5], targetRt: u[b + 6], flags: u[b + 7],
    });
  }
  return out;
}

function readM15D2Ex(memory, ptr, count) {
  const u = new Uint32Array(memory.buffer, ptr, count * 8);
  const iv = new Int32Array(memory.buffer, ptr, count * 8);
  const out = [];
  for (let i = 0; i < count; i++) {
    const b = i * 8;
    out.push({
      firstIndex: u[b], indexCount: u[b + 1], texSlot: u[b + 2], flags: u[b + 3],
      scX: iv[b + 4], scY: iv[b + 5], scW: iv[b + 6], scH: iv[b + 7],
    });
  }
  return out;
}

function readM15RtDescs(memory, ptr, count) {
  const u = new Uint32Array(memory.buffer, ptr, count * 8);
  const out = [];
  for (let i = 0; i < count; i++) {
    const b = i * 8;
    const pad1 = u[b + 7];
    out.push({
      rtSlot: u[b], texSlot: u[b + 1], width: u[b + 2], height: u[b + 3],
      clearRgba: u[b + 4], samples: u[b + 5], passOrder: u[b + 6],
      depthTexSlot: pad1 & 0xFFFF, hdr: (pad1 & 0x10000) !== 0, copyDepthFromRt: (pad1 >>> 17) & 0xFF,
    });
  }
  return out;
}

function readM15PostFx(memory, ptr, count) {
  const u = new Uint32Array(memory.buffer, ptr, count * 16);
  const f = new Float32Array(memory.buffer, ptr, count * 16);
  const out = [];
  for (let i = 0; i < count; i++) {
    const b = i * 16;
    const rawTarget = u[b + 2];
    out.push({
      kind: u[b], srcTexSlot: u[b + 1], targetRt: rawTarget & 0xFF, depthTexSlot: (rawTarget >>> 16) & 0xFFFF, flags: u[b + 3],
      dstX: f[b + 4], dstY: f[b + 5], dstW: f[b + 6], dstH: f[b + 7],
      p0: f[b + 8], p1: f[b + 9], p2: f[b + 10], p3: f[b + 11],
      tintR: f[b + 12], tintG: f[b + 13], tintB: f[b + 14], timeSec: f[b + 15],
    });
  }
  return out;
}

function clampScissor(x, y, w, h, vpW, vpH) {
  const x0 = Math.max(0, Math.min(vpW, x));
  const y0 = Math.max(0, Math.min(vpH, y));
  const x1 = Math.max(0, Math.min(vpW, x + w));
  const y1 = Math.max(0, Math.min(vpH, y + h));
  return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
}

const M15_WEBGPU_BLENDS = [
  { color: { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha", operation: "add" }, alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" } },
  { color: { srcFactor: "src-alpha", dstFactor: "one", operation: "add" }, alpha: { srcFactor: "zero", dstFactor: "one", operation: "add" } },
  { color: { srcFactor: "dst", dstFactor: "one-minus-src-alpha", operation: "add" }, alpha: { srcFactor: "zero", dstFactor: "one", operation: "add" } },
  { color: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" }, alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" } },
];

async function createM15WebGpuBackend(canvas, width, height) {
  if (!navigator.gpu) return null;
  const adapter = await navigator.gpu.requestAdapter();
  if (!adapter) return null;
  const reqFeatures = [];
  const hasBc = adapter.features && adapter.features.has("texture-compression-bc");
  const hasAstc = adapter.features && adapter.features.has("texture-compression-astc");
  if (hasBc) reqFeatures.push("texture-compression-bc");
  if (hasAstc) reqFeatures.push("texture-compression-astc");
  const device = await adapter.requestDevice(reqFeatures.length ? { requiredFeatures: reqFeatures } : undefined);
  const compressedTexMask = 3 | (hasBc ? (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5) : 0) | (hasAstc ? (1 << 6) | (1 << 7) : 0);
  const ctx = canvas.getContext("webgpu");
  if (!ctx) { device.destroy(); return null; }
  const format = navigator.gpu.getPreferredCanvasFormat();
  ctx.configure({ device, format, alphaMode: "opaque" });

  const modShadow = device.createShaderModule({ code: WGSL_M15_SHADOW });
  const mod3 = device.createShaderModule({ code: WGSL_M15_3D });
  const modSky = device.createShaderModule({ code: WGSL_M15_SKYBOX });
  const mod2 = device.createShaderModule({ code: WGSL_2D });
  const modPfx = device.createShaderModule({ code: WGSL_M15_POSTFX });

  const v3Layout = {
    arrayStride: 36,
    attributes: [
      { shaderLocation: 0, offset: 0, format: "float32x3" },
      { shaderLocation: 1, offset: 12, format: "float32x3" },
      { shaderLocation: 2, offset: 24, format: "float32x2" },
      { shaderLocation: 3, offset: 32, format: "uint32" },
    ],
  };
  const instLayout = {
    arrayStride: 80,
    stepMode: "instance",
    attributes: [
      { shaderLocation: 4, offset: 0, format: "float32x4" },
      { shaderLocation: 5, offset: 16, format: "float32x4" },
      { shaderLocation: 6, offset: 32, format: "float32x4" },
      { shaderLocation: 7, offset: 48, format: "float32x4" },
      { shaderLocation: 8, offset: 64, format: "float32x4" },
    ],
  };
  const v2Layout = {
    arrayStride: 20,
    attributes: [
      { shaderLocation: 0, offset: 0, format: "float32x2" },
      { shaderLocation: 1, offset: 8, format: "float32x2" },
      { shaderLocation: 2, offset: 16, format: "uint32" },
    ],
  };

  const bglShadow = device.createBindGroupLayout({
    entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } }],
  });
  const bglU3 = device.createBindGroupLayout({
    entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: UNIFORMS_3D_BYTES } }],
  });
  const bglPfxTex = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
    ],
  });
  const bglTex3 = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 3, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 4, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 5, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 6, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 7, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
    ],
  });
  const bglEnv = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", minBindingSize: M15_ENV_BYTES } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
      { binding: 2, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", minBindingSize: M15_EXT3D_BYTES } },
    ],
  });
  const bglC3dU = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: M15_C3D_SCENE_BYTES } },
      { binding: 1, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: M15_C3D_PARAMS_BYTES } },
      { binding: 2, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform", minBindingSize: M15_ENV_BYTES } },
      { binding: 3, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: M15_EXT3D_BYTES } },
    ],
  });
  const bglC3dTex = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 2, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 3, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 4, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 5, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 6, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 7, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 8, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 9, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 10, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 11, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 12, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 13, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 14, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 15, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 16, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
      { binding: 17, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
    ],
  });
  const bglC3dSh = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
    ],
  });
  const c3dPipeLayout = device.createPipelineLayout({ bindGroupLayouts: [bglC3dU, bglC3dTex, bglC3dSh] });
  const bglSky = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform", minBindingSize: M15_SKY_BYTES } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform", minBindingSize: M15_ENV_BYTES } },
    ],
  });
  const bgl2 = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: 16 } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
    ],
  });
  const bglPfxU = device.createBindGroupLayout({
    entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: 64 } }],
  });

  const shadowPipe = device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bglShadow] }),
    vertex: { module: modShadow, entryPoint: "vs_shadow", buffers: [v3Layout] },
    primitive: { topology: "triangle-list", cullMode: "none" },
    depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less" },
  });
  const shadowInstPipe = device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bglShadow] }),
    vertex: { module: modShadow, entryPoint: "vs_shadow_inst", buffers: [v3Layout, instLayout] },
    primitive: { topology: "triangle-list", cullMode: "none" },
    depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less" },
  });

  const mkPipe3 = (fmt, depthFmt, entry, bufs) => M15_WEBGPU_BLENDS.map((blend) => device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bglU3, bglTex3, bglEnv] }),
    vertex: { module: mod3, entryPoint: entry, buffers: bufs },
    fragment: { module: mod3, entryPoint: "fs_3d", targets: [{ format: fmt, blend }] },
    primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: "none" },
    depthStencil: { format: depthFmt, depthWriteEnabled: true, depthCompare: "less" },
  }));
  const dynPipe3Layout = device.createPipelineLayout({ bindGroupLayouts: [bglU3, bglTex3, bglEnv] });
  const dynPipe3Cache = new Map();
  const c3dDynPipeCache = new Map();
  const gpuDepthCmps = ["less", "less-equal", "always"];
  const gpuCullModes = ["none", "back", "front"];
  const getDynPipe3 = (fmt, depthFmt, hasInst, blendIdx, dt, dnw, cm) => {
    const key = `${fmt}:${depthFmt}:${hasInst ? 1 : 0}:${blendIdx}:${dt}:${dnw}:${cm}`;
    let p = dynPipe3Cache.get(key);
    if (!p) {
      p = device.createRenderPipeline({
        layout: dynPipe3Layout,
        vertex: { module: mod3, entryPoint: hasInst ? "vs_3d_inst" : "vs_3d", buffers: hasInst ? [v3Layout, instLayout] : [v3Layout] },
        fragment: { module: mod3, entryPoint: "fs_3d", targets: [{ format: fmt, blend: M15_WEBGPU_BLENDS[blendIdx] }] },
        primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: gpuCullModes[cm] || "none" },
        depthStencil: { format: depthFmt, depthWriteEnabled: !dnw, depthCompare: gpuDepthCmps[dt] || "less" },
      });
      dynPipe3Cache.set(key, p);
    }
    return p;
  };
  const mkPipeSky = (fmt, depthFmt) => device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bglSky] }),
    vertex: { module: modSky, entryPoint: "vs_sky" },
    fragment: { module: modSky, entryPoint: "fs_sky", targets: [{ format: fmt }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
    depthStencil: { format: depthFmt, depthWriteEnabled: false, depthCompare: "less-equal" },
  });
  const mkPipe2Set = (fmt) => M15_WEBGPU_BLENDS.map((blend) => device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bgl2] }),
    vertex: { module: mod2, entryPoint: "vs_2d", buffers: [v2Layout] },
    fragment: { module: mod2, entryPoint: "fs_main", targets: [{ format: fmt, blend }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
  }));
  const mkPipePfxSet = (fmt) => M15_WEBGPU_BLENDS.map((blend) => device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [bglPfxU, bglPfxTex] }),
    vertex: { module: modPfx, entryPoint: "vs_pfx", buffers: [{ arrayStride: 16, attributes: [{ shaderLocation: 0, offset: 0, format: "float32x2" }, { shaderLocation: 1, offset: 8, format: "float32x2" }] }] },
    fragment: { module: modPfx, entryPoint: "fs_pfx", targets: [{ format: fmt, blend }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
  }));

  const pipeCache = new Map();
  const getPipesForFormat = (fmt, depthFmt = "depth24plus") => {
    const key = `${fmt}:${depthFmt}`;
    if (!pipeCache.has(key)) {
      pipeCache.set(key, {
        fmt,
        depthFmt,
        p3: mkPipe3(fmt, depthFmt, "vs_3d", [v3Layout]),
        p3Inst: mkPipe3(fmt, depthFmt, "vs_3d_inst", [v3Layout, instLayout]),
        pSky: mkPipeSky(fmt, depthFmt),
        p2: mkPipe2Set(fmt),
        pPfx: mkPipePfxSet(fmt),
      });
    }
    return pipeCache.get(key);
  };
  getPipesForFormat(format, "depth24plus");
  getPipesForFormat("rgba8unorm", "depth32float");
  getPipesForFormat("rgba16float", "depth32float");

  let vb3 = device.createBuffer({ size: M15_MAX_V3 * 36, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  let ib3 = device.createBuffer({ size: M15_MAX_I3 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
  let instBuf = device.createBuffer({ size: M15_MAX_INST * 80, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  let ub3 = device.createBuffer({ size: M15_MAX_U3 * M15_U3_STRIDE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  let vb2 = device.createBuffer({ size: M15_MAX_V2 * 20, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  let ib2 = device.createBuffer({ size: M15_MAX_I2 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
  let ub2 = device.createBuffer({ size: (1 + M15_MAX_RTD) * M15_VP_STRIDE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const ubEnv = device.createBuffer({ size: M15_ENV_BUF_BYTES, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const ubEnvC1 = device.createBuffer({ size: M15_ENV_BUF_BYTES, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  let ubExt3d = device.createBuffer({ size: (1 + M15_MAX_RTD) * M15_EXT3D_STRIDE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  let ubC3dScene = device.createBuffer({ size: 8 * M15_C3D_SCENE_STRIDE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  let ubC3dParams = device.createBuffer({ size: 8 * M15_C3D_PARAMS_BYTES, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const ubSky = device.createBuffer({ size: M15_SKY_BYTES, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  let vbPfx = device.createBuffer({ size: M15_MAX_PFX * 6 * 16, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  let ubPfx = device.createBuffer({ size: M15_MAX_PFX * M15_PFX_STRIDE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });

  const ensureGpuBuf = (cur, needed, usage) => {
    if (needed <= cur.size) return { buf: cur, grown: false };
    let cap = cur.size;
    while (cap < needed) cap *= 2;
    cur.destroy();
    return { buf: device.createBuffer({ size: cap, usage }), grown: true };
  };

  const depthTex = device.createTexture({ size: [width, height], format: "depth24plus", usage: GPUTextureUsage.RENDER_ATTACHMENT });
  const depthView = depthTex.createView();
  const dummyShadow = device.createTexture({ size: [1, 1], format: "depth32float", usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
  const dummyShadowView = dummyShadow.createView();
  {
    const initEnc = device.createCommandEncoder();
    const initPass = initEnc.beginRenderPass({
      colorAttachments: [],
      depthStencilAttachment: {
        view: dummyShadowView,
        depthClearValue: 1.0,
        depthLoadOp: "clear",
        depthStoreOp: "store",
      },
    });
    initPass.end();
    device.queue.submit([initEnc.finish()]);
  }
  let shadowTex = null;
  let shadowView = null;
  let shadowNeedsClear = false;
  let shadowSize = 0;
  let shadowIsCsm = false;
  let envBg = null;
  const c3dShBgCache = new Map();
  let curShadowViewId = 0;
  let shadowViewSeq = 1;
  const getC3dShBg = (shView, shId, sdView, sdId) => {
    const key = `${shId}:${sdId}`;
    let bg = c3dShBgCache.get(key);
    if (!bg) {
      bg = device.createBindGroup({
        layout: bglC3dSh,
        entries: [
          { binding: 0, resource: shView },
          { binding: 1, resource: sdView },
        ],
      });
      c3dShBgCache.set(key, bg);
    }
    return bg;
  };
  const shadowBg = device.createBindGroup({ layout: bglShadow, entries: [{ binding: 0, resource: { buffer: ubEnv, size: M15_ENV_BYTES } }] });
  const shadowBg1 = device.createBindGroup({ layout: bglShadow, entries: [{ binding: 0, resource: { buffer: ubEnvC1, size: M15_ENV_BYTES } }] });
  let c3dUBg = device.createBindGroup({
    layout: bglC3dU,
    entries: [
      { binding: 0, resource: { buffer: ubC3dScene, offset: 0, size: M15_C3D_SCENE_BYTES } },
      { binding: 1, resource: { buffer: ubC3dParams, offset: 0, size: M15_C3D_PARAMS_BYTES } },
      { binding: 2, resource: { buffer: ubEnv, size: M15_ENV_BYTES } },
      { binding: 3, resource: { buffer: ubExt3d, size: M15_EXT3D_BYTES } },
    ],
  });
  const skyBg = device.createBindGroup({ layout: bglSky, entries: [{ binding: 0, resource: { buffer: ubSky, size: M15_SKY_BYTES } }, { binding: 1, resource: { buffer: ubEnv, size: M15_ENV_BYTES } }] });
  let u3Bg = device.createBindGroup({ layout: bglU3, entries: [{ binding: 0, resource: { buffer: ub3, offset: 0, size: UNIFORMS_3D_BYTES } }] });
  let pfxUBg = device.createBindGroup({ layout: bglPfxU, entries: [{ binding: 0, resource: { buffer: ubPfx, offset: 0, size: 64 } }] });

  const sampNear = device.createSampler({ magFilter: "nearest", minFilter: "nearest", mipmapFilter: "nearest", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
  const sampLin = device.createSampler({ magFilter: "linear", minFilter: "linear", mipmapFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
  const sampNearRep = device.createSampler({ magFilter: "nearest", minFilter: "nearest", mipmapFilter: "nearest", addressModeU: "repeat", addressModeV: "repeat" });
  const sampLinRep = device.createSampler({ magFilter: "linear", minFilter: "linear", mipmapFilter: "linear", addressModeU: "repeat", addressModeV: "repeat" });
  const samplersByFlag = [sampNear, sampLin, sampNearRep, sampLinRep];
  const gpuAnisoLevels = [1, 2, 4, 8, 16];
  const gpuAnisoSamplers = new Map();
  const getGpuSampler = (sflags, anisoBucket) => {
    const sf = sflags & 3;
    const ab = anisoBucket & 7;
    if (ab === 0) return samplersByFlag[sf];
    const key = `${sf}:${ab}`;
    let s = gpuAnisoSamplers.get(key);
    if (!s) {
      const am = (sf & 2) !== 0 ? "repeat" : "clamp-to-edge";
      const ma = gpuAnisoLevels[Math.min(ab, 4)];
      s = device.createSampler({ magFilter: "linear", minFilter: "linear", mipmapFilter: "linear", addressModeU: am, addressModeV: am, maxAnisotropy: ma });
      gpuAnisoSamplers.set(key, s);
    }
    return s;
  };

  const whiteTex = device.createTexture({ size: [1, 1], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
  device.queue.writeTexture({ texture: whiteTex }, new Uint8Array([255, 255, 255, 255]), { bytesPerRow: 4 }, [1, 1]);
  const whiteView = whiteTex.createView();
  let nextViewId = 1;
  const makeTexEntries = (view, viewId = nextViewId++) => ({
    viewId,
    view,
    bg3: device.createBindGroup({
      layout: bglTex3,
      entries: [
        { binding: 0, resource: sampNear },
        { binding: 1, resource: view },
        { binding: 2, resource: whiteView },
        { binding: 3, resource: whiteView },
        { binding: 4, resource: whiteView },
        { binding: 5, resource: sampNear },
        { binding: 6, resource: sampNear },
        { binding: 7, resource: sampNear },
      ],
    }),
    bgPfx: device.createBindGroup({
      layout: bglPfxTex,
      entries: [
        { binding: 0, resource: sampLin },
        { binding: 1, resource: view },
        { binding: 2, resource: dummyShadowView },
      ],
    }),
    bg2Near: device.createBindGroup({ layout: bgl2, entries: [{ binding: 0, resource: { buffer: ub2, offset: 0, size: 16 } }, { binding: 1, resource: sampNear }, { binding: 2, resource: view }] }),
    bg2Lin: device.createBindGroup({ layout: bgl2, entries: [{ binding: 0, resource: { buffer: ub2, offset: 0, size: 16 } }, { binding: 1, resource: sampLin }, { binding: 2, resource: view }] }),
    bg2NearRep: device.createBindGroup({ layout: bgl2, entries: [{ binding: 0, resource: { buffer: ub2, offset: 0, size: 16 } }, { binding: 1, resource: sampNearRep }, { binding: 2, resource: view }] }),
    bg2LinRep: device.createBindGroup({ layout: bgl2, entries: [{ binding: 0, resource: { buffer: ub2, offset: 0, size: 16 } }, { binding: 1, resource: sampLinRep }, { binding: 2, resource: view }] }),
  });
  let whiteEnt = makeTexEntries(whiteView, 0);
  let u3Staging = new Uint8Array(M15_MAX_U3 * M15_U3_STRIDE);
  let vpStaging = new Float32Array(((1 + M15_MAX_RTD) * M15_VP_STRIDE) / 4);
  let pfxVStaging = new Float32Array(M15_MAX_PFX * 6 * 4);
  let pfxUStaging = new Float32Array((M15_MAX_PFX * M15_PFX_STRIDE) / 4);
  const envStaging = new Uint8Array(M15_ENV_BUF_BYTES);
  const envC1Staging = new Uint8Array(M15_ENV_BUF_BYTES);
  const ext3dStaging = new Uint8Array(M15_EXT3D_BUF_BYTES);
  let ext3dPerRtStaging = new Uint8Array((1 + M15_MAX_RTD) * M15_EXT3D_STRIDE);
  const srgbToLinLut = new Float32Array(256);
  for (let i = 0; i < 256; i++) {
    const c = i / 255;
    srgbToLinLut[i] = c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4);
  }
  const linToSrgbU8 = (c) => {
    const cl = c < 0 ? 0 : (c > 1 ? 1 : c);
    const s = cl <= 0.0031308 ? cl * 12.92 : 1.055 * Math.pow(cl, 1 / 2.4) - 0.055;
    return Math.min(255, Math.max(0, Math.round(s * 255)));
  };
  const buildMipLevelRgba = (prev, pw, ph, srgb) => {
    const nw = Math.max(1, pw >>> 1);
    const nh = Math.max(1, ph >>> 1);
    const out = new Uint8Array(nw * nh * 4);
    for (let y = 0; y < nh; y++) {
      const y0 = Math.min(ph - 1, y * 2);
      const y1 = Math.min(ph - 1, y0 + 1);
      for (let x = 0; x < nw; x++) {
        const x0 = Math.min(pw - 1, x * 2);
        const x1 = Math.min(pw - 1, x0 + 1);
        const i00 = (y0 * pw + x0) * 4;
        const i10 = (y0 * pw + x1) * 4;
        const i01 = (y1 * pw + x0) * 4;
        const i11 = (y1 * pw + x1) * 4;
        const d = (y * nw + x) * 4;
        if (srgb) {
          out[d] = linToSrgbU8(0.25 * (srgbToLinLut[prev[i00]] + srgbToLinLut[prev[i10]] + srgbToLinLut[prev[i01]] + srgbToLinLut[prev[i11]]));
          out[d + 1] = linToSrgbU8(0.25 * (srgbToLinLut[prev[i00 + 1]] + srgbToLinLut[prev[i10 + 1]] + srgbToLinLut[prev[i01 + 1]] + srgbToLinLut[prev[i11 + 1]]));
          out[d + 2] = linToSrgbU8(0.25 * (srgbToLinLut[prev[i00 + 2]] + srgbToLinLut[prev[i10 + 2]] + srgbToLinLut[prev[i01 + 2]] + srgbToLinLut[prev[i11 + 2]]));
        } else {
          out[d] = (prev[i00] + prev[i10] + prev[i01] + prev[i11] + 2) >>> 2;
          out[d + 1] = (prev[i00 + 1] + prev[i10 + 1] + prev[i01 + 1] + prev[i11 + 1] + 2) >>> 2;
          out[d + 2] = (prev[i00 + 2] + prev[i10 + 2] + prev[i01 + 2] + prev[i11 + 2] + 2) >>> 2;
        }
        out[d + 3] = (prev[i00 + 3] + prev[i10 + 3] + prev[i01 + 3] + prev[i11 + 3] + 2) >>> 2;
      }
    }
    return { data: out, w: nw, h: nh };
  };
  let hasExt3dPending = false;
  const c3dDecoder = new TextDecoder();
  const c3dShaderCache = new Map();
  const c3dTexBgCache = new Map();
  let c3dDrawsStaging = new Uint8Array(0);
  let c3dSceneStaging = new Uint8Array(8 * M15_C3D_SCENE_STRIDE);
  let c3dParamsStaging = new Uint8Array(8 * M15_C3D_PARAMS_BYTES);
  const texCache = new Map();
  const rtCache = new Map();
  const meshCache = new Map();
  const pbrBgCache = new Map();
  const pfxTexBgCache = new Map();
  let getViews = null;

  const setExt3D = (bytes) => {
    ext3dStaging.fill(0);
    if (bytes && bytes.byteLength >= M15_EXT3D_BYTES) {
      ext3dStaging.set(new Uint8Array(bytes.buffer, bytes.byteOffset, M15_EXT3D_BYTES), 0);
      hasExt3dPending = true;
    } else {
      hasExt3dPending = false;
    }
  };

  const getC3dShadowPipes = (slot, gen) => {
    const skey = `${slot}:${gen}`;
    const entry = c3dShaderCache.get(skey);
    if (!entry) return null;
    if (!entry.shadowPipes) {
      const pSh = device.createRenderPipeline({
        layout: c3dPipeLayout,
        vertex: { module: entry.mod, entryPoint: "vs_c3d_shadow", buffers: [v3Layout] },
        primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: "none" },
        depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less" },
      });
      const pShInst = device.createRenderPipeline({
        layout: c3dPipeLayout,
        vertex: { module: entry.mod, entryPoint: "vs_c3d_shadow_inst", buffers: [v3Layout, instLayout] },
        primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: "none" },
        depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less" },
      });
      entry.shadowPipes = { p: pSh, pInst: pShInst };
    }
    return entry.shadowPipes;
  };
  const getC3dPipes = (slot, gen, fmt, depthFmt) => {
    const skey = `${slot}:${gen}`;
    const entry = c3dShaderCache.get(skey);
    if (!entry) return null;
    const pkey = `${fmt}:${depthFmt}`;
    if (!entry.pipes.has(pkey)) {
      const p = M15_WEBGPU_BLENDS.map((blend) => device.createRenderPipeline({
        layout: c3dPipeLayout,
        vertex: { module: entry.mod, entryPoint: "vs_c3d", buffers: [v3Layout] },
        fragment: { module: entry.mod, entryPoint: "fs_c3d", targets: [{ format: fmt, blend }] },
        primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: "none" },
        depthStencil: { format: depthFmt, depthWriteEnabled: true, depthCompare: "less" },
      }));
      const pInst = M15_WEBGPU_BLENDS.map((blend) => device.createRenderPipeline({
        layout: c3dPipeLayout,
        vertex: { module: entry.mod, entryPoint: "vs_c3d_inst", buffers: [v3Layout, instLayout] },
        fragment: { module: entry.mod, entryPoint: "fs_c3d", targets: [{ format: fmt, blend }] },
        primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: "none" },
        depthStencil: { format: depthFmt, depthWriteEnabled: true, depthCompare: "less" },
      }));
      entry.pipes.set(pkey, { p, pInst });
    }
    return entry.pipes.get(pkey);
  };
  const getC3dDynPipe = (slot, gen, fmt, depthFmt, hasInst, blendIdx, dt, dnw, cm) => {
    const skey = `${slot}:${gen}`;
    const entry = c3dShaderCache.get(skey);
    if (!entry) return null;
    const key = `${skey}:${fmt}:${depthFmt}:${hasInst ? 1 : 0}:${blendIdx}:${dt}:${dnw}:${cm}`;
    let p = c3dDynPipeCache.get(key);
    if (!p) {
      p = device.createRenderPipeline({
        layout: c3dPipeLayout,
        vertex: { module: entry.mod, entryPoint: hasInst ? "vs_c3d_inst" : "vs_c3d", buffers: hasInst ? [v3Layout, instLayout] : [v3Layout] },
        fragment: { module: entry.mod, entryPoint: "fs_c3d", targets: [{ format: fmt, blend: M15_WEBGPU_BLENDS[blendIdx] }] },
        primitive: { topology: "triangle-list", frontFace: "ccw", cullMode: gpuCullModes[cm] || "none" },
        depthStencil: { format: depthFmt, depthWriteEnabled: !dnw, depthCompare: gpuDepthCmps[dt] || "less" },
      });
      c3dDynPipeCache.set(key, p);
    }
    return p;
  };

  const syncShaders3D = (descs, srcBytes, drawsBytes) => {
    const alive = new Set();
    const src = srcBytes ? (srcBytes instanceof Uint8Array ? srcBytes : new Uint8Array(srcBytes)) : new Uint8Array(0);
    if (Array.isArray(descs)) {
      for (const d of descs) {
        if (!d || !d.gen) continue;
        const skey = `${d.slot}:${d.gen}`;
        alive.add(skey);
        if (!c3dShaderCache.has(skey)) {
          if (d.wgslLen > 0 && d.wgslOff + d.wgslLen <= src.byteLength) {
            const code = c3dDecoder.decode(src.subarray(d.wgslOff, d.wgslOff + d.wgslLen));
            const mod = device.createShaderModule({ code });
            c3dShaderCache.set(skey, { mod, pipes: new Map() });
          }
        }
      }
    }
    for (const skey of c3dShaderCache.keys()) {
      if (!alive.has(skey)) {
        c3dShaderCache.delete(skey);
        const pref = `${skey}:`;
        for (const ck of c3dDynPipeCache.keys()) {
          if (ck.startsWith(pref)) c3dDynPipeCache.delete(ck);
        }
      }
    }
    c3dDrawsStaging = drawsBytes ? (drawsBytes instanceof Uint8Array ? drawsBytes : new Uint8Array(drawsBytes)) : new Uint8Array(0);
  };

  // Upload or evict retained static GPU meshes exported by `FrameControl.export_gpu_meshes`.
  const syncMeshes = (descs, vertsBytes, indicesBytes) => {
    const alive = new Set();
    for (const m of descs) {
      if ((m.flags & 2) === 0 || !m.meshSlot) continue;
      alive.add(m.meshSlot);
      const entry = meshCache.get(m.meshSlot);
      const dirty = (m.flags & 1) !== 0;
      if (dirty || !entry || entry.gen !== m.gen) {
        const vOff = (m.vertOff >>> 0) * 36;
        const vBytes = (m.vertCount >>> 0) * 36;
        const iOff = (m.idxOff >>> 0) * 4;
        const iBytes = (m.idxCount >>> 0) * 4;
        const valid =
          vBytes > 0 &&
          iBytes > 0 &&
          vertsBytes instanceof Uint8Array &&
          indicesBytes instanceof Uint8Array &&
          inRange(vOff, vBytes, vertsBytes.byteLength) &&
          inRange(iOff, iBytes, indicesBytes.byteLength);
        if (!valid) {
          if (entry) {
            entry.vbuf.destroy();
            entry.ibuf.destroy();
            meshCache.delete(m.meshSlot);
          }
          continue;
        }
        if (entry && entry.gen === m.gen && vBytes <= entry.vCap && iBytes <= entry.iCap) {
          device.queue.writeBuffer(entry.vbuf, 0, vertsBytes, vOff, vBytes);
          device.queue.writeBuffer(entry.ibuf, 0, indicesBytes, iOff, iBytes);
          entry.vertCount = m.vertCount >>> 0;
          entry.indexCount = m.idxCount >>> 0;
          continue;
        }
        let vbuf = null;
        let ibuf = null;
        try {
          vbuf = device.createBuffer({ size: Math.max(4, vBytes), usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
          ibuf = device.createBuffer({ size: Math.max(4, iBytes), usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
          device.queue.writeBuffer(vbuf, 0, vertsBytes, vOff, vBytes);
          device.queue.writeBuffer(ibuf, 0, indicesBytes, iOff, iBytes);
        } catch (err) {
          if (vbuf) vbuf.destroy();
          if (ibuf) ibuf.destroy();
          throw err;
        }
        if (entry) {
          entry.vbuf.destroy();
          entry.ibuf.destroy();
        }
        meshCache.set(m.meshSlot, { vbuf, ibuf, vCap: vBytes, iCap: iBytes, vertCount: m.vertCount >>> 0, indexCount: m.idxCount >>> 0, gen: m.gen >>> 0 });
      }
    }
    for (const [slot, entry] of meshCache.entries()) {
      if (!alive.has(slot)) {
        entry.vbuf.destroy();
        entry.ibuf.destroy();
        meshCache.delete(slot);
      }
    }
  };

  const ensureShadow = (sz, csmEnabled) => {
    const clamped = sz > 0 ? Math.max(32, Math.min(2048, sz)) : 0;
    const isCsm = Boolean(csmEnabled);
    if (clamped <= 0) {
      if (!envBg) {
        envBg = device.createBindGroup({
          layout: bglEnv,
          entries: [
            { binding: 0, resource: { buffer: ubEnv, size: M15_ENV_BYTES } },
            { binding: 1, resource: dummyShadowView },
            { binding: 2, resource: { buffer: ubExt3d, size: M15_EXT3D_BYTES } },
          ],
        });
      }
      c3dShBgCache.clear();
      curShadowViewId = 0;
      return dummyShadowView;
    }
    if (!shadowTex || shadowSize !== clamped || shadowIsCsm !== isCsm) {
      if (shadowTex) shadowTex.destroy();
      const texW = isCsm ? clamped * 2 : clamped;
      shadowTex = device.createTexture({ size: [texW, clamped], format: "depth32float", usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      shadowView = shadowTex.createView();
      curShadowViewId = shadowViewSeq++;
      shadowSize = clamped;
      shadowIsCsm = isCsm;
      shadowNeedsClear = true;
      envBg = device.createBindGroup({
        layout: bglEnv,
        entries: [
          { binding: 0, resource: { buffer: ubEnv, size: M15_ENV_BYTES } },
          { binding: 1, resource: shadowView },
          { binding: 2, resource: { buffer: ubExt3d, size: M15_EXT3D_BYTES } },
        ],
      });
      c3dShBgCache.clear();
    }
    return shadowView;
  };

  const renderPreparedGpu = (e, s) => {
      if (!getViews) getViews = makeMemViews(e.memory);
      const mv = getViews();
      const d = readSceneHdr(e.memory, s.hdr.p);
      const ex = readM15ExtHdr(e.memory, s.ehdr.p);
      const lim = s.lim || M15_DEFAULT_LIMITS;
      if (d.v3Count > lim.maxV3 || d.i3Count > lim.maxI3 || d.d3Count > lim.maxD3 || d.u3Count > lim.maxU3) return null;
      if (d.v2Count > lim.maxV2 || d.i2Count > lim.maxI2 || d.d2Count > lim.maxD2 || d.texCount > lim.maxTd || d.texBytes > lim.maxTp) return null;
      if (ex.shadowD3Count > lim.maxSd3 || ex.d3ExCount > lim.maxD3x || ex.instCount > lim.maxInst || ex.d2ExCount > lim.maxD2x || ex.rtCount > lim.maxRtd || ex.postfxCount > lim.maxPfx) return null;
      const sd3 = readM15D3Ex(e.memory, s.sd3.p, ex.shadowD3Count);
      const d3x = readM15D3Ex(e.memory, s.d3x.p, ex.d3ExCount);
      const d2x = readM15D2Ex(e.memory, s.d2x.p, ex.d2ExCount);
      const rtds = readM15RtDescs(e.memory, s.rtd.p, ex.rtCount);
      const pfxs = readM15PostFx(e.memory, s.pfx.p, ex.postfxCount);

      let invalidatePbr = false;
      const seenTexSlots = new Set();
      const texMap = new Map();
      const texAnisoMap = new Map();
      const tdBase = s.td.p >>> 2;
      for (let i = 0; i < d.texCount; i++) {
        const rawSlot = mv.u32[tdBase + i * 4];
        const slot = rawSlot & 0xFFFFFF;
        const aniso = (rawSlot >>> 24) & 7;
        const hasMips = ((rawSlot >>> 27) & 1) !== 0;
        const srgb = (rawSlot >>> 31) !== 0;
        const tw = mv.u32[tdBase + i * 4 + 1];
        const th = mv.u32[tdBase + i * 4 + 2];
        const off = mv.u32[tdBase + i * 4 + 3];
        if (!slot || !validTexDims(tw, th, off, d.texBytes)) continue;
        seenTexSlots.add(slot);
        const wantMips = (hasMips || aniso > 0) && (tw > 1 || th > 1);
        const mipCount = wantMips ? (Math.floor(Math.log2(Math.max(tw, th))) + 1) : 1;
        let cached = texCache.get(slot);
        if (!cached || cached.isCompressed || cached.w !== tw || cached.h !== th || Boolean(cached.srgb) !== srgb || (cached.mipCount || 1) !== mipCount) {
          if (cached) cached.tex.destroy();
          const t = device.createTexture({ size: [tw, th], mipLevelCount: mipCount, format: srgb ? "rgba8unorm-srgb" : "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
          const tv = t.createView();
          cached = { tex: t, view: tv, w: tw, h: th, srgb, aniso, mipCount, ent: makeTexEntries(tv) };
          texCache.set(slot, cached);
          invalidatePbr = true;
        } else {
          cached.aniso = aniso;
        }
        const mip0 = mv.u8.subarray(s.tp.p + off, s.tp.p + off + tw * th * 4);
        device.queue.writeTexture({ texture: cached.tex, mipLevel: 0 }, mip0, { bytesPerRow: tw * 4 }, [tw, th]);
        if (mipCount > 1) {
          let prev = { data: mip0, w: tw, h: th };
          for (let lv = 1; lv < mipCount; lv++) {
            prev = buildMipLevelRgba(prev.data, prev.w, prev.h, srgb);
            device.queue.writeTexture({ texture: cached.tex, mipLevel: lv }, prev.data, { bytesPerRow: prev.w * 4 }, [prev.w, prev.h]);
          }
        }
        texMap.set(slot, cached.ent);
        texAnisoMap.set(slot, aniso);
      }
      for (const [slot, cached] of texCache.entries()) {
        if (cached.isCompressed) {
          texMap.set(slot, cached.ent);
          texAnisoMap.set(slot, cached.aniso || 0);
        } else if (!seenTexSlots.has(slot)) {
          cached.tex.destroy();
          texCache.delete(slot);
          invalidatePbr = true;
        }
      }

      const maxRtd = Math.max(M15_MAX_RTD, (lim && lim.maxRtd) || M15_MAX_RTD);
      const needVp = ((1 + maxRtd) * M15_VP_STRIDE) / 4;
      if (needVp > vpStaging.length) vpStaging = new Float32Array(needVp);
      const seenRtSlots = new Set();
      const rtMap = new Map();
      const depthMap = new Map();
      vpStaging[0] = width; vpStaging[1] = height;
      for (const rt of rtds) {
        if (rt.rtSlot < 1 || rt.rtSlot > maxRtd || rt.width < 1 || rt.height < 1 || rt.width > 4096 || rt.height > 4096) continue;
        seenRtSlots.add(rt.rtSlot);
        let cached = rtCache.get(rt.rtSlot);
        if (!cached || cached.w !== rt.width || cached.h !== rt.height || cached.texSlot !== rt.texSlot || cached.depthTexSlot !== rt.depthTexSlot || cached.hdr !== rt.hdr) {
          if (cached) { cached.colorTex.destroy(); cached.depthTex.destroy(); }
          const colorFmt = rt.hdr ? "rgba16float" : "rgba8unorm";
          const colorTex = device.createTexture({ size: [rt.width, rt.height], format: colorFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
          const dTex = device.createTexture({ size: [rt.width, rt.height], format: "depth32float", usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_SRC | GPUTextureUsage.COPY_DST });
          const cv = colorTex.createView();
          const dv = dTex.createView();
          cached = { colorTex, depthTex: dTex, colorView: cv, depthView: dv, depthViewId: nextViewId++, w: rt.width, h: rt.height, texSlot: rt.texSlot, depthTexSlot: rt.depthTexSlot, hdr: rt.hdr, ent: makeTexEntries(cv) };
          rtCache.set(rt.rtSlot, cached);
          c3dShBgCache.clear();
          invalidatePbr = true;
        }
        rtMap.set(rt.rtSlot, { desc: rt, colorView: cached.colorView, depthView: cached.depthView, depthViewId: cached.depthViewId, ent: cached.ent });
        const b = (rt.rtSlot * M15_VP_STRIDE) / 4;
        vpStaging[b] = rt.width; vpStaging[b + 1] = rt.height;
      }
      for (const [rtSlot, cached] of rtCache.entries()) {
        if (!seenRtSlots.has(rtSlot)) {
          cached.colorTex.destroy();
          cached.depthTex.destroy();
          rtCache.delete(rtSlot);
          invalidatePbr = true;
        }
      }
      if (invalidatePbr || pbrBgCache.size > 128) pbrBgCache.clear();
      if (invalidatePbr || pfxTexBgCache.size > 128) pfxTexBgCache.clear();
      if (invalidatePbr || c3dTexBgCache.size > 128) c3dTexBgCache.clear();
      if (invalidatePbr || c3dShBgCache.size > 128) c3dShBgCache.clear();

      if (d.v3Count > 0) {
        vb3 = ensureGpuBuf(vb3, d.v3Count * 36, GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST).buf;
        device.queue.writeBuffer(vb3, 0, mv.u8.subarray(s.v3.p, s.v3.p + d.v3Count * 36));
      }
      if (d.i3Count > 0) {
        ib3 = ensureGpuBuf(ib3, d.i3Count * 4, GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST).buf;
        device.queue.writeBuffer(ib3, 0, mv.u8.subarray(s.i3.p, s.i3.p + d.i3Count * 4));
      }
      if (ex.instCount > 0) {
        instBuf = ensureGpuBuf(instBuf, ex.instCount * 80, GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST).buf;
        device.queue.writeBuffer(instBuf, 0, mv.u8.subarray(s.inst.p, s.inst.p + ex.instCount * 80));
      }
      if (d.u3Count * M15_U3_STRIDE > u3Staging.length) u3Staging = new Uint8Array(d.u3Count * M15_U3_STRIDE);
      for (let ui = 0; ui < d.u3Count; ui++) {
        u3Staging.set(mv.u8.subarray(s.u3.p + ui * UNIFORMS_3D_BYTES, s.u3.p + (ui + 1) * UNIFORMS_3D_BYTES), ui * M15_U3_STRIDE);
      }
      if (d.u3Count > 0) {
        const g = ensureGpuBuf(ub3, d.u3Count * M15_U3_STRIDE, GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST);
        ub3 = g.buf;
        if (g.grown) u3Bg = device.createBindGroup({ layout: bglU3, entries: [{ binding: 0, resource: { buffer: ub3, offset: 0, size: UNIFORMS_3D_BYTES } }] });
        device.queue.writeBuffer(ub3, 0, u3Staging, 0, d.u3Count * M15_U3_STRIDE);
      }
      if (d.v2Count > 0) {
        vb2 = ensureGpuBuf(vb2, d.v2Count * 20, GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST).buf;
        device.queue.writeBuffer(vb2, 0, mv.u8.subarray(s.v2.p, s.v2.p + d.v2Count * 20));
      }
      if (d.i2Count > 0) {
        ib2 = ensureGpuBuf(ib2, d.i2Count * 4, GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST).buf;
        device.queue.writeBuffer(ib2, 0, mv.u8.subarray(s.i2.p, s.i2.p + d.i2Count * 4));
      }
      const g2 = ensureGpuBuf(ub2, vpStaging.byteLength, GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST);
      ub2 = g2.buf;
      if (g2.grown) {
        whiteEnt = makeTexEntries(whiteView, 0);
        for (const [slot, c] of texCache.entries()) {
          c.ent = makeTexEntries(c.view);
          if (texMap.has(slot)) texMap.set(slot, c.ent);
        }
        for (const [rtSlot, c] of rtCache.entries()) {
          c.ent = makeTexEntries(c.colorView);
          const rm = rtMap.get(rtSlot);
          if (rm) rm.ent = c.ent;
        }
        invalidatePbr = true;
        pbrBgCache.clear();
        pfxTexBgCache.clear();
        c3dTexBgCache.clear();
      }
      device.queue.writeBuffer(ub2, 0, vpStaging);
      envStaging.set(mv.u8.subarray(s.env.p, s.env.p + M15_ENV_BYTES), 0);
      device.queue.writeBuffer(ubEnv, 0, envStaging);
      if (!ex.hasExt3d && !hasExt3dPending) {
        ext3dStaging.fill(0);
        const ef = new Float32Array(ext3dStaging.buffer, 0, 44);
        ef[2] = 0.2;
        ef[18] = 1.0;
        ef[41] = 1.0;
      }
      const needExtBytes = (1 + maxRtd) * M15_EXT3D_STRIDE;
      const ge = ensureGpuBuf(ubExt3d, needExtBytes, GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST);
      ubExt3d = ge.buf;
      if (needExtBytes > ext3dPerRtStaging.byteLength) ext3dPerRtStaging = new Uint8Array(needExtBytes);
      const writeExtSlice = (slotIdx, vpW, vpH) => {
        const off = slotIdx * M15_EXT3D_STRIDE;
        ext3dPerRtStaging.set(ext3dStaging.subarray(0, M15_EXT3D_BYTES), off);
        const mf = new Float32Array(ext3dPerRtStaging.buffer, ext3dPerRtStaging.byteOffset + off, M15_EXT3D_BYTES / 4);
        mf[42] = vpW;
        mf[43] = vpH;
      };
      writeExtSlice(0, width, height);
      for (const rt of rtds) {
        if (rt.rtSlot >= 1 && rt.rtSlot <= maxRtd) writeExtSlice(rt.rtSlot, rt.width, rt.height);
      }
      device.queue.writeBuffer(ubExt3d, 0, ext3dPerRtStaging, 0, needExtBytes);
      if (ge.grown) {
        c3dUBg = device.createBindGroup({
          layout: bglC3dU,
          entries: [
            { binding: 0, resource: { buffer: ubC3dScene, offset: 0, size: M15_C3D_SCENE_BYTES } },
            { binding: 1, resource: { buffer: ubC3dParams, offset: 0, size: M15_C3D_PARAMS_BYTES } },
            { binding: 2, resource: { buffer: ubEnv, size: M15_ENV_BYTES } },
            { binding: 3, resource: { buffer: ubExt3d, offset: 0, size: M15_EXT3D_BYTES } },
          ],
        });
        envBg = device.createBindGroup({
          layout: bglEnv,
          entries: [
            { binding: 0, resource: { buffer: ubEnv, size: M15_ENV_BYTES } },
            { binding: 1, resource: shadowView || dummyShadowView },
            { binding: 2, resource: { buffer: ubExt3d, size: M15_EXT3D_BYTES } },
          ],
        });
      }
      envC1Staging.set(envStaging.subarray(0, M15_ENV_BYTES), 0);
      if (ex.csmEnabled) envC1Staging.set(ext3dStaging.subarray(80, 144), 0);
      device.queue.writeBuffer(ubEnvC1, 0, envC1Staging);
      const c3dCount = Math.floor(c3dDrawsStaging.byteLength / M15_C3D_DRAW_BYTES);
      if (c3dCount > 0) {
        if (c3dCount * M15_C3D_SCENE_STRIDE > c3dSceneStaging.length) c3dSceneStaging = new Uint8Array(c3dCount * M15_C3D_SCENE_STRIDE);
        if (c3dCount * M15_C3D_PARAMS_BYTES > c3dParamsStaging.length) c3dParamsStaging = new Uint8Array(c3dCount * M15_C3D_PARAMS_BYTES);
        for (let ci = 0; ci < c3dCount; ci++) {
          const base = ci * M15_C3D_DRAW_BYTES;
          c3dSceneStaging.set(c3dDrawsStaging.subarray(base + M15_C3D_HEADER_BYTES, base + M15_C3D_HEADER_BYTES + M15_C3D_SCENE_BYTES), ci * M15_C3D_SCENE_STRIDE);
          c3dParamsStaging.set(c3dDrawsStaging.subarray(base + M15_C3D_HEADER_BYTES + M15_C3D_SCENE_BYTES, base + M15_C3D_DRAW_BYTES), ci * M15_C3D_PARAMS_BYTES);
        }
        const gs = ensureGpuBuf(ubC3dScene, c3dCount * M15_C3D_SCENE_STRIDE, GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST);
        const gp = ensureGpuBuf(ubC3dParams, c3dCount * M15_C3D_PARAMS_BYTES, GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST);
        ubC3dScene = gs.buf; ubC3dParams = gp.buf;
        if (gs.grown || gp.grown) {
          c3dUBg = device.createBindGroup({
            layout: bglC3dU,
            entries: [
              { binding: 0, resource: { buffer: ubC3dScene, offset: 0, size: M15_C3D_SCENE_BYTES } },
              { binding: 1, resource: { buffer: ubC3dParams, offset: 0, size: M15_C3D_PARAMS_BYTES } },
              { binding: 2, resource: { buffer: ubEnv, size: M15_ENV_BYTES } },
              { binding: 3, resource: { buffer: ubExt3d, size: M15_EXT3D_BYTES } },
            ],
          });
        }
        device.queue.writeBuffer(ubC3dScene, 0, c3dSceneStaging, 0, c3dCount * M15_C3D_SCENE_STRIDE);
        device.queue.writeBuffer(ubC3dParams, 0, c3dParamsStaging, 0, c3dCount * M15_C3D_PARAMS_BYTES);
      }
      device.queue.writeBuffer(ubSky, 0, mv.u8.subarray(s.sky.p, s.sky.p + M15_SKY_BYTES));

      if (pfxs.length * 24 > pfxVStaging.length) pfxVStaging = new Float32Array(pfxs.length * 24);
      if ((pfxs.length * M15_PFX_STRIDE) / 4 > pfxUStaging.length) pfxUStaging = new Float32Array((pfxs.length * M15_PFX_STRIDE) / 4);
      for (let pi = 0; pi < pfxs.length; pi++) {
        const pf = pfxs[pi];
        const x0 = pf.dstX, y0 = pf.dstY, x1 = pf.dstX + pf.dstW, y1 = pf.dstY + pf.dstH;
        const vb = pi * 24;
        pfxVStaging.set([x0, y0, 0, 0, x1, y0, 1, 0, x1, y1, 1, 1, x0, y0, 0, 0, x1, y1, 1, 1, x0, y1, 0, 1], vb);
        const vpW = pf.targetRt === 0 ? width : (rtMap.get(pf.targetRt)?.desc.width || width);
        const vpH = pf.targetRt === 0 ? height : (rtMap.get(pf.targetRt)?.desc.height || height);
        const ub = (pi * M15_PFX_STRIDE) / 4;
        pfxUStaging.set([vpW, vpH, pf.dstW, pf.dstH, pf.kind, pf.timeSec, 0, 0, pf.p0, pf.p1, pf.p2, pf.p3, pf.tintR, pf.tintG, pf.tintB, 1], ub);
      }
      if (pfxs.length > 0) {
        vbPfx = ensureGpuBuf(vbPfx, pfxs.length * 24 * 4, GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST).buf;
        const gp = ensureGpuBuf(ubPfx, pfxs.length * M15_PFX_STRIDE, GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST);
        ubPfx = gp.buf;
        if (gp.grown) pfxUBg = device.createBindGroup({ layout: bglPfxU, entries: [{ binding: 0, resource: { buffer: ubPfx, offset: 0, size: 64 } }] });
        device.queue.writeBuffer(vbPfx, 0, pfxVStaging, 0, pfxs.length * 24);
        device.queue.writeBuffer(ubPfx, 0, pfxUStaging, 0, (pfxs.length * M15_PFX_STRIDE) / 4);
      }

      const activeShadowView = ensureShadow(ex.hasShadow ? ex.shadowMapSize : 0, ex.hasShadow && ex.csmEnabled);
      const enc = device.createCommandEncoder();

      // 1. Shadow depth pass (single shadow map or 2-cascade side-by-side CSM atlas).
      if ((ex.hasShadow && ex.shadowMapSize > 0) || (shadowNeedsClear && activeShadowView === shadowView)) {
        const sp = enc.beginRenderPass({
          colorAttachments: [],
          depthStencilAttachment: { view: activeShadowView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "store" },
        });
        shadowNeedsClear = false;
        if (ex.hasShadow && ex.shadowMapSize > 0 && sd3.length > 0) {
          sp.setVertexBuffer(0, vb3);
          sp.setIndexBuffer(ib3, "uint32");
          let lastCasc = -1;
          for (const item of sd3) {
            const meshSlot = (item.targetRt >>> 16) & 0xFFFF;
            const gm = meshSlot > 0 ? meshCache.get(meshSlot) : null;
            if (meshSlot > 0 && !gm) continue;
            if (item.indexCount === 0 || (gm ? !inRange(item.firstIndex, item.indexCount, gm.indexCount) : !inRange(item.firstIndex, item.indexCount, d.i3Count))) continue;
            const casc = ex.csmEnabled ? (item.targetRt & 1) : 0;
            const shC3dTag = (item.targetRt >>> 8) & 0xFF;
            const shC3dIdx1 = shC3dTag > 0 ? ((item.flags & 0xFFFF) || shC3dTag) : 0;
            if (gm) { sp.setVertexBuffer(0, gm.vbuf); sp.setIndexBuffer(gm.ibuf, "uint32"); }
            else { sp.setVertexBuffer(0, vb3); sp.setIndexBuffer(ib3, "uint32"); }
            if (shC3dIdx1 > 0 && shC3dIdx1 <= c3dCount) {
              const cBase = (shC3dIdx1 - 1) * M15_C3D_DRAW_BYTES;
              const cU = new Uint32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase, 12);
              const shPipes = getC3dShadowPipes(cU[0], cU[1]);
              if (shPipes) {
                sp.setViewport(casc * shadowSize, 0, shadowSize, shadowSize, 0, 1);
                lastCasc = -1;
                const aEnts = [2, 3, 4, 5, 6, 7, 8, 9].map((idx) => {
                  const rs = cU[idx] & 0xFFFFFF;
                  const aSf = rs !== 0 ? ((cU[idx] >>> 24) & 3) : 1;
                  const ent = rs !== 0 ? (texMap.get(rs) || whiteEnt) : whiteEnt;
                  const an = rs !== 0 ? (texAnisoMap.get(rs) || 0) : 0;
                  return { ent, an, aSf };
                });
                const tkey = `sh:${aEnts.map((e) => `${e.ent.viewId}:${e.aSf}:${e.an}`).join(":")}`;
                let shTexBg = c3dTexBgCache.get(tkey);
                if (!shTexBg) {
                  const entries = [
                    { binding: 0, resource: getGpuSampler(1, 0) },
                    { binding: 1, resource: whiteEnt.view },
                  ];
                  for (let ai = 0; ai < 8; ai++) {
                    entries.push({ binding: 2 + ai * 2, resource: aEnts[ai].ent.view });
                    entries.push({ binding: 3 + ai * 2, resource: getGpuSampler(aEnts[ai].aSf, aEnts[ai].an) });
                  }
                  shTexBg = device.createBindGroup({
                    layout: bglC3dTex,
                    entries,
                  });
                  c3dTexBgCache.set(tkey, shTexBg);
                }
                const dummyShBg = getC3dShBg(dummyShadowView, 0, dummyShadowView, 0);
                sp.setBindGroup(0, c3dUBg, [(shC3dIdx1 - 1) * M15_C3D_SCENE_STRIDE, (shC3dIdx1 - 1) * M15_C3D_PARAMS_BYTES, 0]);
                sp.setBindGroup(1, shTexBg);
                sp.setBindGroup(2, dummyShBg);
                if (item.instanceCount > 0) {
                  if (!inRange(item.firstInstance, item.instanceCount, ex.instCount)) continue;
                  sp.setPipeline(shPipes.pInst);
                  sp.setVertexBuffer(1, instBuf);
                  sp.drawIndexed(item.indexCount, item.instanceCount, item.firstIndex, 0, item.firstInstance);
                } else {
                  sp.setPipeline(shPipes.p);
                  sp.drawIndexed(item.indexCount, 1, item.firstIndex, 0, 0);
                }
                continue;
              }
            }
            if (casc !== lastCasc) {
              sp.setViewport(casc * shadowSize, 0, shadowSize, shadowSize, 0, 1);
              sp.setBindGroup(0, casc === 1 ? shadowBg1 : shadowBg);
              lastCasc = casc;
            }
            if (item.instanceCount > 0) {
              if (!inRange(item.firstInstance, item.instanceCount, ex.instCount)) continue;
              sp.setPipeline(shadowInstPipe);
              sp.setVertexBuffer(1, instBuf);
              sp.drawIndexed(item.indexCount, item.instanceCount, item.firstIndex, 0, item.firstInstance);
            } else {
              sp.setPipeline(shadowPipe);
              sp.drawIndexed(item.indexCount, 1, item.firstIndex, 0, 0);
            }
          }
        }
        sp.end();
      }

      const emit3dList = (pass, pipes, rtSlot, drawSky, phaseFilter = null) => {
        const selfTex = rtSlot > 0 ? (rtMap.get(rtSlot)?.desc.texSlot || 0) : 0;
        for (const item of d3x) {
          if ((item.targetRt & 0xFF) !== rtSlot) continue;
          if (phaseFilter !== null && (((item.texSlot & 0x01000000) !== 0) ? 1 : 0) !== phaseFilter) continue;
          const meshSlot = (item.targetRt >>> 16) & 0xFFFF;
          const gm = meshSlot > 0 ? meshCache.get(meshSlot) : null;
          if (meshSlot > 0 && !gm) continue;
          if (item.indexCount === 0 || (gm ? !inRange(item.firstIndex, item.indexCount, gm.indexCount) : !inRange(item.firstIndex, item.indexCount, d.i3Count)) || item.uniformIdx >= d.u3Count) continue;
          if (item.instanceCount > 0 && !inRange(item.firstInstance, item.instanceCount, ex.instCount)) continue;
          if (gm) { pass.setVertexBuffer(0, gm.vbuf); pass.setIndexBuffer(gm.ibuf, "uint32"); }
          else { pass.setVertexBuffer(0, vb3); pass.setIndexBuffer(ib3, "uint32"); }
          const rawSlot = item.texSlot & 65535;
          const texSflags = (item.texSlot >>> 16) & 3;
          const rsDt = (item.texSlot >>> 27) & 3;
          const rsDnw = (item.texSlot >>> 29) & 1;
          const rsCm = (item.texSlot >>> 30) & 3;
          const safeSlot = (selfTex !== 0 && rawSlot === selfTex) ? 0 : rawSlot;
          const ent = texMap.get(safeSlot) || whiteEnt;
          const texAniso = safeSlot !== 0 ? (texAnisoMap.get(safeSlot) || 0) : 0;
          const pbrMask = item.flags & 0x3FFFFFFF;
          const blendIdx = (item.flags >>> 30) & 3;
          const c3dTag = (item.targetRt >>> 8) & 0xFF;
          const c3dIdx1 = c3dTag > 0 ? ((item.flags & 0xFFFF) || c3dTag) : 0;
          if (c3dIdx1 > 0 && c3dIdx1 <= c3dCount) {
            const cBase = (c3dIdx1 - 1) * M15_C3D_DRAW_BYTES;
            const cU = new Uint32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase, 12);
            const cPipes = getC3dPipes(cU[0], cU[1], pipes.fmt, pipes.depthFmt);
            if (cPipes) {
              const aEnts = [2, 3, 4, 5, 6, 7, 8, 9].map((idx) => {
                const raw = cU[idx] & 0xFFFFFF;
                const aSf = raw !== 0 ? ((cU[idx] >>> 24) & 3) : 1;
                const safe = (selfTex !== 0 && raw === selfTex) ? 0 : raw;
                const ae = safe !== 0 ? (texMap.get(safe) || whiteEnt) : whiteEnt;
                const an = safe !== 0 ? (texAnisoMap.get(safe) || 0) : 0;
                return { ent: ae, an, aSf };
              });
              const tkey = `${ent.viewId}:${texSflags}:${texAniso}:${aEnts.map((e) => `${e.ent.viewId}:${e.aSf}:${e.an}`).join(":")}`;
              let cTexBg = c3dTexBgCache.get(tkey);
              if (!cTexBg) {
                const entries = [
                  { binding: 0, resource: getGpuSampler(texSflags, texAniso) },
                  { binding: 1, resource: ent.view },
                ];
                for (let ai = 0; ai < 8; ai++) {
                  entries.push({ binding: 2 + ai * 2, resource: aEnts[ai].ent.view });
                  entries.push({ binding: 3 + ai * 2, resource: getGpuSampler(aEnts[ai].aSf, aEnts[ai].an) });
                }
                cTexBg = device.createBindGroup({
                  layout: bglC3dTex,
                  entries,
                });
                c3dTexBgCache.set(tkey, cTexBg);
              }
              const sdRaw = cU[10];
              const selfDepth = rtSlot > 0 ? (rtMap.get(rtSlot)?.desc.depthTexSlot || 0) : 0;
              const sdSafe = (sdRaw !== 0 && sdRaw !== selfDepth) ? sdRaw : 0;
              let sdView = dummyShadowView;
              let sdId = 0;
              if (sdSafe !== 0) {
                const dEnt = depthMap.get(sdSafe);
                if (dEnt) { sdView = dEnt.view; sdId = dEnt.viewId; }
              }
              const curShV = activeShadowView === shadowView ? shadowView : dummyShadowView;
              const curShId = activeShadowView === shadowView ? curShadowViewId : 0;
              const shBg = getC3dShBg(curShV, curShId, sdView, sdId);
              const useDynC3 = rsDt !== 0 || rsDnw !== 0 || rsCm !== 0;
              if (item.instanceCount > 0) {
                pass.setPipeline(useDynC3 ? (getC3dDynPipe(cU[0], cU[1], pipes.fmt, pipes.depthFmt, true, blendIdx, rsDt, rsDnw, rsCm) || cPipes.pInst[blendIdx]) : cPipes.pInst[blendIdx]);
                pass.setVertexBuffer(1, instBuf);
              } else {
                pass.setPipeline(useDynC3 ? (getC3dDynPipe(cU[0], cU[1], pipes.fmt, pipes.depthFmt, false, blendIdx, rsDt, rsDnw, rsCm) || cPipes.p[blendIdx]) : cPipes.p[blendIdx]);
              }
              pass.setBindGroup(0, c3dUBg, [(c3dIdx1 - 1) * M15_C3D_SCENE_STRIDE, (c3dIdx1 - 1) * M15_C3D_PARAMS_BYTES, rtSlot * M15_EXT3D_STRIDE]);
              pass.setBindGroup(1, cTexBg);
              pass.setBindGroup(2, shBg);
              if (item.instanceCount > 0) pass.drawIndexed(item.indexCount, item.instanceCount, item.firstIndex, 0, item.firstInstance);
              else pass.drawIndexed(item.indexCount, 1, item.firstIndex, 0, 0);
              continue;
            }
          }
          const rawNs = pbrMask & 1023;
          const rawMs = (pbrMask >>> 10) & 1023;
          const rawEs = (pbrMask >>> 20) & 1023;
          const ns = (selfTex !== 0 && rawNs === selfTex) ? 0 : rawNs;
          const ms = (selfTex !== 0 && rawMs === selfTex) ? 0 : rawMs;
          const es = (selfTex !== 0 && rawEs === selfTex) ? 0 : rawEs;
          const nAniso = ns !== 0 ? (texAnisoMap.get(ns) || 0) : 0;
          const mAniso = ms !== 0 ? (texAnisoMap.get(ms) || 0) : 0;
          const eAniso = es !== 0 ? (texAnisoMap.get(es) || 0) : 0;
          let bg3 = ent.bg3;
          if (pbrMask !== 0 || texSflags !== 0 || texAniso !== 0 || nAniso !== 0 || mAniso !== 0 || eAniso !== 0) {
            const nSf = ns !== 0 ? ((item.texSlot >>> 18) & 3) : 0;
            const mSf = ms !== 0 ? ((item.texSlot >>> 20) & 3) : 0;
            const eSf = es !== 0 ? ((item.texSlot >>> 22) & 3) : 0;
            const nEnt = ns !== 0 ? (texMap.get(ns) || whiteEnt) : whiteEnt;
            const mEnt = ms !== 0 ? (texMap.get(ms) || whiteEnt) : whiteEnt;
            const eEnt = es !== 0 ? (texMap.get(es) || whiteEnt) : whiteEnt;
            const key = `${ent.viewId}:${texSflags}:${texAniso}:${nEnt.viewId}:${nSf}:${nAniso}:${mEnt.viewId}:${mSf}:${mAniso}:${eEnt.viewId}:${eSf}:${eAniso}`;
            let cached = pbrBgCache.get(key);
            if (!cached) {
              cached = device.createBindGroup({
                layout: bglTex3,
                entries: [
                  { binding: 0, resource: getGpuSampler(texSflags, texAniso) },
                  { binding: 1, resource: ent.view },
                  { binding: 2, resource: nEnt.view },
                  { binding: 3, resource: mEnt.view },
                  { binding: 4, resource: eEnt.view },
                  { binding: 5, resource: getGpuSampler(nSf, nAniso) },
                  { binding: 6, resource: getGpuSampler(mSf, mAniso) },
                  { binding: 7, resource: getGpuSampler(eSf, eAniso) },
                ],
              });
              pbrBgCache.set(key, cached);
            }
            bg3 = cached;
          }
          const useDyn3 = rsDt !== 0 || rsDnw !== 0 || rsCm !== 0;
          if (item.instanceCount > 0) {
            pass.setPipeline(useDyn3 ? getDynPipe3(pipes.fmt, pipes.depthFmt, true, blendIdx, rsDt, rsDnw, rsCm) : pipes.p3Inst[blendIdx]);
            pass.setVertexBuffer(1, instBuf);
          } else {
            pass.setPipeline(useDyn3 ? getDynPipe3(pipes.fmt, pipes.depthFmt, false, blendIdx, rsDt, rsDnw, rsCm) : pipes.p3[blendIdx]);
          }
          pass.setBindGroup(0, u3Bg, [item.uniformIdx * M15_U3_STRIDE]);
          pass.setBindGroup(1, bg3);
          pass.setBindGroup(2, envBg);
          if (item.instanceCount > 0) pass.drawIndexed(item.indexCount, item.instanceCount, item.firstIndex, 0, item.firstInstance);
          else pass.drawIndexed(item.indexCount, 1, item.firstIndex, 0, 0);
        }
        if (drawSky) {
          pass.setPipeline(pipes.pSky);
          pass.setBindGroup(0, skyBg);
          pass.draw(3, 1, 0, 0);
        }
      };

      const emit2dAndPfx = (pass, pipes, rtSlot, vpW, vpH, overlayMode) => {
        const selfTex = rtSlot > 0 ? (rtMap.get(rtSlot)?.desc.texSlot || 0) : 0;
        const vpOff = rtSlot * M15_VP_STRIDE;
        let di = 0;
        let pi = 0;
        while (di < d2x.length || pi < pfxs.length) {
          while (di < d2x.length) {
            const it = d2x[di];
            if (((it.flags >>> 8) & 255) === rtSlot && it.indexCount > 0 && inRange(it.firstIndex, it.indexCount, d.i2Count) &&
                (overlayMode === null || ((it.flags & 1) !== 0) === overlayMode)) break;
            di += 1;
          }
          while (pi < pfxs.length) {
            const pf = pfxs[pi];
            if (pf.targetRt === rtSlot && (overlayMode === null || ((pf.flags & 1) !== 0) === overlayMode)) break;
            pi += 1;
          }
          if (di >= d2x.length && pi >= pfxs.length) break;
          const dSeq = di < d2x.length ? (d2x[di].flags >>> 16) : 0x100000;
          const pSeq = pi < pfxs.length ? (pfxs[pi].flags >>> 16) : 0x100000;
          if (dSeq <= pSeq) {
            const item = d2x[di++];
            const blendIdx = (item.flags >>> 3) & 3;
            if ((item.flags & 32) !== 0) {
              const sc = clampScissor(item.scX, item.scY, item.scW, item.scH, vpW, vpH);
              if (sc.w <= 0 || sc.h <= 0) continue;
              pass.setScissorRect(sc.x, sc.y, sc.w, sc.h);
            } else {
              pass.setScissorRect(0, 0, vpW, vpH);
            }
            const safeSlot = (selfTex !== 0 && item.texSlot === selfTex) ? 0 : item.texSlot;
            const ent = texMap.get(safeSlot) || whiteEnt;
            const lin = (item.flags & 2) !== 0;
            const rep = (item.flags & 4) !== 0;
            const bg = rep ? (lin ? ent.bg2LinRep : ent.bg2NearRep) : (lin ? ent.bg2Lin : ent.bg2Near);
            pass.setVertexBuffer(0, vb2);
            pass.setIndexBuffer(ib2, "uint32");
            pass.setPipeline(pipes.p2[blendIdx]);
            pass.setBindGroup(0, bg, [vpOff]);
            pass.drawIndexed(item.indexCount, 1, item.firstIndex, 0, 0);
          } else {
            const pf = pfxs[pi];
            const idx = pi++;
            const blendIdx = (pf.flags >>> 3) & 3;
            const safeSrc = (selfTex !== 0 && pf.srcTexSlot === selfTex) ? 0 : pf.srcTexSlot;
            const ent = texMap.get(safeSrc) || whiteEnt;
            const dEnt = pf.depthTexSlot !== 0 ? depthMap.get(pf.depthTexSlot) : null;
            let pfxBg = ent.bgPfx;
            if (dEnt) {
              const key = `${ent.viewId}:${dEnt.viewId}`;
              pfxBg = pfxTexBgCache.get(key);
              if (!pfxBg) {
                pfxBg = device.createBindGroup({
                  layout: bglPfxTex,
                  entries: [
                    { binding: 0, resource: sampLin },
                    { binding: 1, resource: ent.view },
                    { binding: 2, resource: dEnt.view },
                  ],
                });
                pfxTexBgCache.set(key, pfxBg);
              }
            }
            pass.setScissorRect(0, 0, vpW, vpH);
            pass.setVertexBuffer(0, vbPfx);
            pass.setPipeline(pipes.pPfx[blendIdx]);
            pass.setBindGroup(0, pfxUBg, [idx * M15_PFX_STRIDE]);
            pass.setBindGroup(1, pfxBg);
            pass.draw(6, 1, idx * 6, 0);
          }
        }
      };

      // 2. Offscreen GPU RenderTexture2D passes ordered by `passOrder` + topological depth-copy order so producers populate texMap/depthMap before consumers (W02/W03).
      const byPass = [...rtds].sort((a, b) => (a.passOrder || 0x7FFFFFFF) - (b.passOrder || 0x7FFFFFFF));
      const rtBySlot = new Map(byPass.map((rt) => [rt.rtSlot, rt]));
      const orderedRts = [];
      const rtVisited = new Set();
      const rtVisiting = new Set();
      const visitRt = (rt) => {
        if (!rt || rtVisited.has(rt.rtSlot) || rtVisiting.has(rt.rtSlot)) return;
        rtVisiting.add(rt.rtSlot);
        if (rt.copyDepthFromRt > 0 && rt.copyDepthFromRt !== rt.rtSlot) {
          visitRt(rtBySlot.get(rt.copyDepthFromRt));
        }
        rtVisiting.delete(rt.rtSlot);
        rtVisited.add(rt.rtSlot);
        orderedRts.push(rt);
      };
      for (const rt of byPass) visitRt(rt);
      const copiedDepthRts = new Set();
      for (const rt of orderedRts) {
        const entry = rtMap.get(rt.rtSlot);
        if (!entry) continue;
        const rtPipes = getPipesForFormat(rt.hdr ? "rgba16float" : "rgba8unorm", "depth32float");
        const rp2 = enc.beginRenderPass({
          colorAttachments: [{ view: entry.colorView, clearValue: unpackClear(rt.clearRgba), loadOp: "clear", storeOp: "store" }],
        });
        emit2dAndPfx(rp2, rtPipes, rt.rtSlot, rt.width, rt.height, false);
        rp2.end();
        const has3dP0 = d3x.some((item) => (item.targetRt & 0xFF) === rt.rtSlot && (item.texSlot & 0x01000000) === 0);
        const has3dP1 = d3x.some((item) => (item.targetRt & 0xFF) === rt.rtSlot && (item.texSlot & 0x01000000) !== 0);
        const srcCached = rtCache.get(rt.rtSlot);
        const isCopyDst = rt.copyDepthFromRt > 0;
        if (has3dP0) {
          const rp3 = enc.beginRenderPass({
            colorAttachments: [{ view: entry.colorView, loadOp: "load", storeOp: "store" }],
            depthStencilAttachment: { view: entry.depthView, depthClearValue: 1.0, depthLoadOp: copiedDepthRts.has(rt.rtSlot) ? "load" : "clear", depthStoreOp: "store" },
          });
          emit3dList(rp3, rtPipes, rt.rtSlot, false, 0);
          rp3.end();
        } else if (rt.depthTexSlot !== 0 && !isCopyDst) {
          const rpd = enc.beginRenderPass({
            colorAttachments: [],
            depthStencilAttachment: { view: entry.depthView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "store" },
          });
          rpd.end();
        }
        if (srcCached) {
          for (const dstRt of orderedRts) {
            if (dstRt.copyDepthFromRt === rt.rtSlot && dstRt.rtSlot !== rt.rtSlot) {
              const dstCached = rtCache.get(dstRt.rtSlot);
              if (dstCached && dstCached.w === srcCached.w && dstCached.h === srcCached.h) {
                enc.copyTextureToTexture({ texture: srcCached.depthTex }, { texture: dstCached.depthTex }, [srcCached.w, srcCached.h, 1]);
                copiedDepthRts.add(dstRt.rtSlot);
                if (dstRt.depthTexSlot !== 0) depthMap.set(dstRt.depthTexSlot, { view: dstCached.depthView, viewId: dstCached.depthViewId });
              }
            }
          }
        }
        if (has3dP1) {
          const rp3p1 = enc.beginRenderPass({
            colorAttachments: [{ view: entry.colorView, loadOp: "load", storeOp: "store" }],
            depthStencilAttachment: { view: entry.depthView, depthLoadOp: "load", depthStoreOp: "store" },
          });
          emit3dList(rp3p1, rtPipes, rt.rtSlot, false, 1);
          rp3p1.end();
        }
        if (rt.depthTexSlot !== 0 && !isCopyDst) depthMap.set(rt.depthTexSlot, { view: entry.depthView, viewId: entry.depthViewId });
        const hasRtPfx = pfxs.some((pf) => pf.targetRt === rt.rtSlot && (pf.flags & 1) !== 0);
        const hasRtOverlay2d = d2x.some((item) => ((item.flags >>> 8) & 255) === rt.rtSlot && (item.flags & 1) !== 0);
        if (hasRtPfx || hasRtOverlay2d) {
          const rpp = enc.beginRenderPass({
            colorAttachments: [{ view: entry.colorView, loadOp: "load", storeOp: "store" }],
          });
          emit2dAndPfx(rpp, rtPipes, rt.rtSlot, rt.width, rt.height, true);
          rpp.end();
        }
        if (rt.texSlot !== 0) texMap.set(rt.texSlot, entry.ent);
      }

      // 3. Main canvas pass (clear + bg 2D/PostFX -> depth-attached 3D + skybox -> overlay 2D/PostFX HUD).
      const mainPipes = getPipesForFormat(format, "depth24plus");
      const targetView = ctx.getCurrentTexture().createView();
      const passMainBg = enc.beginRenderPass({
        colorAttachments: [{ view: targetView, clearValue: unpackClear(d.clearRgba), loadOp: "clear", storeOp: "store" }],
      });
      emit2dAndPfx(passMainBg, mainPipes, 0, width, height, false);
      passMainBg.end();

      const passMain3d = enc.beginRenderPass({
        colorAttachments: [{ view: targetView, loadOp: "load", storeOp: "store" }],
        depthStencilAttachment: { view: depthView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "store" },
      });
      emit3dList(passMain3d, mainPipes, 0, ex.hasSkybox === 1);
      passMain3d.end();

      const passMainHud = enc.beginRenderPass({
        colorAttachments: [{ view: targetView, loadOp: "load", storeOp: "store" }],
      });
      emit2dAndPfx(passMainHud, mainPipes, 0, width, height, true);
      passMainHud.end();

      device.queue.submit([enc.finish()]);
      return { d, ex };
  };
  const syncCompressedTextures = (descs, bytes) => {
    const gpuFmts = ["rgba8unorm", "rgba8unorm-srgb", "bc3-rgba-unorm", "bc3-rgba-unorm-srgb", "bc7-rgba-unorm", "bc7-rgba-unorm-srgb", "astc-4x4-unorm", "astc-4x4-unorm-srgb"];
    const seen = new Set();
    for (const cd of descs || []) {
      if (!cd.slot || cd.fmt > 7 || (compressedTexMask & (1 << cd.fmt)) === 0) continue;
      if (cd.width < 1 || cd.height < 1 || cd.mipCount < 1 || cd.mipCount > 16) continue;
      let maxMips = 1, maxDim = Math.max(cd.width, cd.height);
      while (maxDim > 1) { maxDim >>>= 1; maxMips += 1; }
      if (cd.mipCount > maxMips) continue;
      if (cd.byteOffset + cd.byteLen > bytes.byteLength) continue;
      const isBlk = cd.fmt >= 2;
      if (isBlk && ((cd.width & 3) !== 0 || (cd.height & 3) !== 0)) continue;
      seen.add(cd.slot);
      let cached = texCache.get(cd.slot);
      const cAniso = ((cd.pad || 0) >>> 2) & 7;
      const cSflags = (cd.pad || 0) & 3;
      if (!cached || !cached.isCompressed || cached.w !== cd.width || cached.h !== cd.height || cached.fmt !== cd.fmt || (cached.mipCount || 1) !== cd.mipCount) {
        if (cached) cached.tex.destroy();
        const t = device.createTexture({
          size: [cd.width, cd.height],
          mipLevelCount: cd.mipCount,
          format: gpuFmts[cd.fmt],
          usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST,
        });
        const tv = t.createView();
        cached = { tex: t, view: tv, w: cd.width, h: cd.height, fmt: cd.fmt, mipCount: cd.mipCount, aniso: cAniso, sflags: cSflags, isCompressed: true, ent: makeTexEntries(tv) };
        texCache.set(cd.slot, cached);
      } else {
        cached.aniso = cAniso;
        cached.sflags = cSflags;
      }
      let cur = cd.byteOffset;
      for (let lv = 0; lv < cd.mipCount; lv++) {
        const mw = Math.max(1, cd.width >>> lv);
        const mh = Math.max(1, cd.height >>> lv);
        const bx = isBlk ? Math.ceil(mw / 4) : mw;
        const by = isBlk ? Math.ceil(mh / 4) : mh;
        const bpr = isBlk ? bx * 16 : mw * 4;
        const sz = bpr * by;
        if (cur + sz > cd.byteOffset + cd.byteLen) break;
        const copySize = isBlk ? [bx * 4, by * 4] : [mw, mh];
        device.queue.writeTexture({ texture: cached.tex, mipLevel: lv }, bytes.subarray(cur, cur + sz), { bytesPerRow: bpr, rowsPerImage: by }, copySize);
        cur += sz;
      }
    }
    for (const [slot, cached] of texCache.entries()) {
      if (cached.isCompressed && !seen.has(slot)) {
        cached.tex.destroy();
        texCache.delete(slot);
        pbrBgCache.clear();
        pfxTexBgCache.clear();
        c3dTexBgCache.clear();
      }
    }
  };
  return {
    name: "webgpu",
    compressedTexMask,
    syncMeshes,
    syncCompressedTextures,
    setExt3D,
    syncShaders3D,
    renderPrepared: renderPreparedGpu,
    render(e, s, tick) {
      if (!callM15Scene(e, s, width, height, tick)) return null;
      return renderPreparedGpu(e, s);
    },
    dispose() {
      pbrBgCache.clear();
      pfxTexBgCache.clear();
      for (const m of meshCache.values()) { m.vbuf.destroy(); m.ibuf.destroy(); }
      meshCache.clear();
      for (const c of texCache.values()) c.tex.destroy();
      texCache.clear();
      for (const c of rtCache.values()) { c.colorTex.destroy(); c.depthTex.destroy(); }
      rtCache.clear();
      vb3.destroy(); ib3.destroy(); instBuf.destroy(); ub3.destroy();
      vb2.destroy(); ib2.destroy(); ub2.destroy();
      c3dShaderCache.clear(); c3dTexBgCache.clear(); c3dShBgCache.clear();
      ubEnv.destroy(); ubEnvC1.destroy(); ubExt3d.destroy();
      ubC3dScene.destroy(); ubC3dParams.destroy();
      ubSky.destroy(); vbPfx.destroy(); ubPfx.destroy();
      depthTex.destroy(); dummyShadow.destroy(); if (shadowTex) shadowTex.destroy();
      whiteTex.destroy();
      device.destroy();
    },
  };
}

function createM15WebGl2Backend(canvas, width, height) {
  const gl = canvas.getContext("webgl2", { antialias: false, depth: true });
  if (!gl) return null;
  const hasHdrFbo = Boolean(gl.getExtension("EXT_color_buffer_float") || gl.getExtension("EXT_color_buffer_half_float"));
  const progSh = compileGlProgram(gl, GLSL_M15_VS_SHADOW, GLSL_M15_FS_SHADOW);
  const progShInst = compileGlProgram(gl, GLSL_M15_VS_SHADOW_INST, GLSL_M15_FS_SHADOW);
  const prog3 = compileGlProgram(gl, GLSL_M15_VS_3D, GLSL_M15_FS_3D);
  const prog3Inst = compileGlProgram(gl, GLSL_M15_VS_3D_INST, GLSL_M15_FS_3D);
  const progSky = compileGlProgram(gl, GLSL_M15_VS_SKY, GLSL_M15_FS_SKY);
  const prog2 = compileGlProgram(gl, GLSL_M15_VS_2D, GLSL_FS);
  const progPfx = compileGlProgram(gl, GLSL_M15_VS_POSTFX, GLSL_M15_FS_POSTFX);

  const locs = {
    shEnv: gl.getUniformLocation(progSh, "u_env"),
    shIEnv: gl.getUniformLocation(progShInst, "u_env"),
    p3Data: gl.getUniformLocation(prog3, "u_data"), p3Env: gl.getUniformLocation(prog3, "u_env"), p3Ext: gl.getUniformLocation(prog3, "u_ext"), p3Flip: gl.getUniformLocation(prog3, "u_flip_y"), p3Tex: gl.getUniformLocation(prog3, "u_tex"), p3Sh: gl.getUniformLocation(prog3, "u_shadow_tex"), p3Norm: gl.getUniformLocation(prog3, "u_normal_tex"), p3Mr: gl.getUniformLocation(prog3, "u_mr_tex"), p3Em: gl.getUniformLocation(prog3, "u_em_tex"),
    p3IData: gl.getUniformLocation(prog3Inst, "u_data"), p3IEnv: gl.getUniformLocation(prog3Inst, "u_env"), p3IExt: gl.getUniformLocation(prog3Inst, "u_ext"), p3IFlip: gl.getUniformLocation(prog3Inst, "u_flip_y"), p3ITex: gl.getUniformLocation(prog3Inst, "u_tex"), p3ISh: gl.getUniformLocation(prog3Inst, "u_shadow_tex"), p3INorm: gl.getUniformLocation(prog3Inst, "u_normal_tex"), p3IMr: gl.getUniformLocation(prog3Inst, "u_mr_tex"), p3IEm: gl.getUniformLocation(prog3Inst, "u_em_tex"),
    skyData: gl.getUniformLocation(progSky, "u_sky"), skyEnv: gl.getUniformLocation(progSky, "u_env"), skyFlip: gl.getUniformLocation(progSky, "u_flip_y"),
    p2Vp: gl.getUniformLocation(prog2, "u_viewport"), p2Flip: gl.getUniformLocation(prog2, "u_flip_y"), p2Tex: gl.getUniformLocation(prog2, "u_tex"),
    pfxVp: gl.getUniformLocation(progPfx, "u_vp"), pfxFlip: gl.getUniformLocation(progPfx, "u_flip_y"), pfxMeta: gl.getUniformLocation(progPfx, "u_meta"), pfxP: gl.getUniformLocation(progPfx, "u_p"), pfxTint: gl.getUniformLocation(progPfx, "u_tint"), pfxSrc: gl.getUniformLocation(progPfx, "u_src"), pfxDepth: gl.getUniformLocation(progPfx, "u_depth"),
  };

  const vb3 = gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
  gl.bufferData(gl.ARRAY_BUFFER, M15_MAX_V3 * 36, gl.DYNAMIC_DRAW);
  const ib3 = gl.createBuffer();
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, M15_MAX_I3 * 4, gl.DYNAMIC_DRAW);
  const instBuf = gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER, instBuf);
  gl.bufferData(gl.ARRAY_BUFFER, M15_MAX_INST * 80, gl.DYNAMIC_DRAW);

  const vao3 = gl.createVertexArray();
  gl.bindVertexArray(vao3);
  gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, 36, 24);
  gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 36, 32);
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);

  const vao3Inst = gl.createVertexArray();
  gl.bindVertexArray(vao3Inst);
  gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, 36, 24);
  gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 36, 32);
  gl.bindBuffer(gl.ARRAY_BUFFER, instBuf);
  for (let i = 0; i < 5; i++) {
    gl.enableVertexAttribArray(4 + i);
    gl.vertexAttribDivisor(4 + i, 1);
  }
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);

  const vaoSky = gl.createVertexArray();
  const vao2 = gl.createVertexArray();
  const vb2 = gl.createBuffer();
  const ib2 = gl.createBuffer();
  gl.bindVertexArray(vao2);
  gl.bindBuffer(gl.ARRAY_BUFFER, vb2);
  gl.bufferData(gl.ARRAY_BUFFER, M15_MAX_V2 * 20, gl.DYNAMIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 20, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 20, 8);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, 16);
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib2);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, M15_MAX_I2 * 4, gl.DYNAMIC_DRAW);

  const vaoPfx = gl.createVertexArray();
  const vbPfx = gl.createBuffer();
  gl.bindVertexArray(vaoPfx);
  gl.bindBuffer(gl.ARRAY_BUFFER, vbPfx);
  gl.bufferData(gl.ARRAY_BUFFER, M15_MAX_PFX * 6 * 16, gl.DYNAMIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 16, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 16, 8);
  gl.bindVertexArray(null);

  const bindInstBase = (firstInstance) => {
    gl.bindBuffer(gl.ARRAY_BUFFER, instBuf);
    const base = firstInstance * 80;
    for (let i = 0; i < 5; i++) {
      gl.vertexAttribPointer(4 + i, 4, gl.FLOAT, false, 80, base + i * 16);
    }
  };
  const setGlBlend = (idx) => {
    if (idx === 1) gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE, gl.ZERO, gl.ONE);
    else if (idx === 2) gl.blendFuncSeparate(gl.DST_COLOR, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
    else if (idx === 3) gl.blendFuncSeparate(gl.ONE, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    else gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  };
  const mkTex = (tw, th, bytes, lin, hdr = false, srgb = false) => {
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    const f = lin ? gl.LINEAR : gl.NEAREST;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    if (hdr) gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA16F, tw, th, 0, gl.RGBA, gl.HALF_FLOAT, null);
    else gl.texImage2D(gl.TEXTURE_2D, 0, srgb ? gl.SRGB8_ALPHA8 : gl.RGBA, tw, th, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes);
    return t;
  };
  const mkDepthTex = (tw, th) => {
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.NONE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT32F, tw, th, 0, gl.DEPTH_COMPONENT, gl.FLOAT, null);
    return t;
  };
  const whiteTex = mkTex(1, 1, new Uint8Array([255, 255, 255, 255]), false);
  const dummyDepthTex = mkDepthTex(1, 1);
  {
    const df = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, df);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, dummyDepthTex, 0);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    gl.clearDepth(1.0);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.deleteFramebuffer(df);
  }
  const extAniso = gl.getExtension("EXT_texture_filter_anisotropic") || gl.getExtension("WEBKIT_EXT_texture_filter_anisotropic") || gl.getExtension("MOZ_EXT_texture_filter_anisotropic");
  const maxGlAniso = extAniso ? Number(gl.getParameter(extAniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT) || 1) : 1;
  const glAnisoLevels = [1, 2, 4, 8, 16];
  const mkGlSampler = (lin, rep, anisoBucket = 0, useMipmap = false) => {
    const smp = gl.createSampler();
    const isLin = lin || anisoBucket > 0;
    const minF = useMipmap ? (isLin ? gl.LINEAR_MIPMAP_LINEAR : gl.NEAREST_MIPMAP_NEAREST) : (isLin ? gl.LINEAR : gl.NEAREST);
    const magF = isLin ? gl.LINEAR : gl.NEAREST;
    const wm = rep ? gl.REPEAT : gl.CLAMP_TO_EDGE;
    gl.samplerParameteri(smp, gl.TEXTURE_MIN_FILTER, minF);
    gl.samplerParameteri(smp, gl.TEXTURE_MAG_FILTER, magF);
    gl.samplerParameteri(smp, gl.TEXTURE_WRAP_S, wm);
    gl.samplerParameteri(smp, gl.TEXTURE_WRAP_T, wm);
    if (extAniso && anisoBucket > 0 && maxGlAniso > 1) {
      gl.samplerParameterf(smp, extAniso.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(glAnisoLevels[Math.min(anisoBucket, 4)], maxGlAniso));
    }
    return smp;
  };
  const glSamplers = [
    mkGlSampler(false, false, 0, false),
    mkGlSampler(true, false, 0, false),
    mkGlSampler(false, true, 0, false),
    mkGlSampler(true, true, 0, false),
  ];
  const glAnisoSamplers = new Map();
  const getGlSampler = (sflags, anisoBucket, useMipmap = false) => {
    const sf = sflags & 3;
    const ab = anisoBucket & 7;
    if (ab === 0 && !useMipmap) return glSamplers[sf];
    const key = `${sf}:${ab}:${useMipmap ? 1 : 0}`;
    let s = glAnisoSamplers.get(key);
    if (!s) {
      s = mkGlSampler((sf & 1) !== 0, (sf & 2) !== 0, ab, useMipmap);
      glAnisoSamplers.set(key, s);
    }
    return s;
  };
  let vb3Cap = M15_MAX_V3 * 36;
  let ib3Cap = M15_MAX_I3 * 4;
  let instCap = M15_MAX_INST * 80;
  let vb2Cap = M15_MAX_V2 * 20;
  let ib2Cap = M15_MAX_I2 * 4;
  let pfxVStaging = new Float32Array(M15_MAX_PFX * 6 * 4);
  const meshCache = new Map();
  const ensureGlCap = (buf, target, cap, needed) => {
    gl.bindBuffer(target, buf);
    if (needed <= cap) return cap;
    let nc = cap;
    while (nc < needed) nc *= 2;
    gl.bufferData(target, nc, gl.DYNAMIC_DRAW);
    return nc;
  };
  const syncMeshes = (descs, vertsBytes, indicesBytes) => {
    const alive = new Set();
    for (const m of descs) {
      if ((m.flags & 2) === 0 || !m.meshSlot) continue;
      alive.add(m.meshSlot);
      const entry = meshCache.get(m.meshSlot);
      const dirty = (m.flags & 1) !== 0;
      if (dirty || !entry || entry.gen !== m.gen) {
        const vOff = (m.vertOff >>> 0) * 36;
        const vBytes = (m.vertCount >>> 0) * 36;
        const iOff = (m.idxOff >>> 0) * 4;
        const iBytes = (m.idxCount >>> 0) * 4;
        const valid =
          vBytes > 0 &&
          iBytes > 0 &&
          vertsBytes instanceof Uint8Array &&
          indicesBytes instanceof Uint8Array &&
          inRange(vOff, vBytes, vertsBytes.byteLength) &&
          inRange(iOff, iBytes, indicesBytes.byteLength);
        if (!valid) {
          if (entry) {
            gl.deleteVertexArray(entry.vao3);
            gl.deleteVertexArray(entry.vao3Inst);
            gl.deleteBuffer(entry.vbuf);
            gl.deleteBuffer(entry.ibuf);
            meshCache.delete(m.meshSlot);
          }
          continue;
        }
        if (entry && entry.gen === m.gen && vBytes <= entry.vCap && iBytes <= entry.iCap) {
          gl.bindBuffer(gl.ARRAY_BUFFER, entry.vbuf);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, vertsBytes.subarray(vOff, vOff + vBytes));
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, entry.ibuf);
          gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, indicesBytes.subarray(iOff, iOff + iBytes));
          entry.vertCount = m.vertCount >>> 0;
          entry.indexCount = m.idxCount >>> 0;
          continue;
        }
        let mvbuf = null;
        let mibuf = null;
        let mvao3 = null;
        let mvao3Inst = null;
        try {
          mvbuf = gl.createBuffer();
          gl.bindBuffer(gl.ARRAY_BUFFER, mvbuf);
          gl.bufferData(gl.ARRAY_BUFFER, vertsBytes.subarray(vOff, vOff + vBytes), gl.STATIC_DRAW);
          mibuf = gl.createBuffer();
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, mibuf);
          gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, indicesBytes.subarray(iOff, iOff + iBytes), gl.STATIC_DRAW);
          mvao3 = gl.createVertexArray();
          gl.bindVertexArray(mvao3);
          gl.bindBuffer(gl.ARRAY_BUFFER, mvbuf);
          gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
          gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
          gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, 36, 24);
          gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 36, 32);
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, mibuf);
          mvao3Inst = gl.createVertexArray();
          gl.bindVertexArray(mvao3Inst);
          gl.bindBuffer(gl.ARRAY_BUFFER, mvbuf);
          gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
          gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
          gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, 36, 24);
          gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 36, 32);
          gl.bindBuffer(gl.ARRAY_BUFFER, instBuf);
          for (let i = 0; i < 5; i++) {
            gl.enableVertexAttribArray(4 + i);
            gl.vertexAttribDivisor(4 + i, 1);
          }
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, mibuf);
          gl.bindVertexArray(null);
        } catch (err) {
          gl.bindVertexArray(null);
          if (mvao3) gl.deleteVertexArray(mvao3);
          if (mvao3Inst) gl.deleteVertexArray(mvao3Inst);
          if (mvbuf) gl.deleteBuffer(mvbuf);
          if (mibuf) gl.deleteBuffer(mibuf);
          throw err;
        }
        if (entry) {
          gl.deleteVertexArray(entry.vao3);
          gl.deleteVertexArray(entry.vao3Inst);
          gl.deleteBuffer(entry.vbuf);
          gl.deleteBuffer(entry.ibuf);
        }
        meshCache.set(m.meshSlot, { vbuf: mvbuf, ibuf: mibuf, vCap: vBytes, iCap: iBytes, vao3: mvao3, vao3Inst: mvao3Inst, vertCount: m.vertCount >>> 0, indexCount: m.idxCount >>> 0, gen: m.gen >>> 0 });
      }
    }
    for (const [slot, entry] of meshCache.entries()) {
      if (!alive.has(slot)) {
        gl.deleteVertexArray(entry.vao3);
        gl.deleteVertexArray(entry.vao3Inst);
        gl.deleteBuffer(entry.vbuf);
        gl.deleteBuffer(entry.ibuf);
        meshCache.delete(slot);
      }
    }
  };

  let shadowFbo = null;
  let shadowTex = null;
  let shadowSize = 0;
  let shadowIsCsm = false;
  const ensureShadow = (sz, csmEnabled = false) => {
    const clamped = sz > 1 ? Math.max(32, Math.min(2048, sz)) : 1;
    const isCsm = Boolean(csmEnabled && clamped > 1);
    if (shadowTex && shadowSize === clamped && shadowIsCsm === isCsm) return;
    if (shadowTex) gl.deleteTexture(shadowTex);
    if (shadowFbo) gl.deleteFramebuffer(shadowFbo);
    const texW = isCsm ? clamped * 2 : clamped;
    shadowTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, shadowTex);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.NONE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT32F, texW, clamped, 0, gl.DEPTH_COMPONENT, gl.FLOAT, null);
    shadowFbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, shadowTex, 0);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    gl.viewport(0, 0, texW, clamped);
    gl.disable(gl.SCISSOR_TEST);
    gl.depthMask(true);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    shadowSize = clamped;
    shadowIsCsm = isCsm;
  };
  ensureShadow(1, false);
  const ext3dF32 = new Float32Array(236);
  const envArrC1 = new Float32Array(36);
  let hasExt3dPending = false;
  const c3dDecoder = new TextDecoder();
  const c3dProgCache = new Map();
  let c3dDrawsStaging = new Uint8Array(0);
  const texCache = new Map();
  const rtCache = new Map();
  let getViews = null;

  const setExt3D = (bytes) => {
    ext3dF32.fill(0);
    if (bytes && bytes.byteLength >= M15_EXT3D_BYTES) {
      new Uint8Array(ext3dF32.buffer).set(new Uint8Array(bytes.buffer, bytes.byteOffset, M15_EXT3D_BYTES), 0);
      hasExt3dPending = true;
    } else {
      hasExt3dPending = false;
    }
  };

  const getC3dLocs = (prog) => ({
    flip: gl.getUniformLocation(prog, "u_flip_y"),
    vp: gl.getUniformLocation(prog, "u3d_vp"),
    model: gl.getUniformLocation(prog, "u3d_model"),
    lvp: gl.getUniformLocation(prog, "u3d_light_vp"),
    cam: gl.getUniformLocation(prog, "u3d_camera_pos"),
    ldir: gl.getUniformLocation(prog, "u3d_light_dir"),
    lcol: gl.getUniformLocation(prog, "u3d_light_color"),
    fcol: gl.getUniformLocation(prog, "u3d_fog_color"),
    fpar: gl.getUniformLocation(prog, "u3d_fog_params"),
    epar: gl.getUniformLocation(prog, "u3d_env_params"),
    rig: gl.getUniformLocation(prog, "u3d_rig_lights"),
    params: gl.getUniformLocation(prog, "u_params"),
    env: gl.getUniformLocation(prog, "u_env"),
    ext: gl.getUniformLocation(prog, "u_ext"),
    alb: gl.getUniformLocation(prog, "u_alb"),
    sh: gl.getUniformLocation(prog, "u_shadow"),
    aux0: gl.getUniformLocation(prog, "u_aux0"),
    aux1: gl.getUniformLocation(prog, "u_aux1"),
    aux2: gl.getUniformLocation(prog, "u_aux2"),
    aux3: gl.getUniformLocation(prog, "u_aux3"),
    aux4: gl.getUniformLocation(prog, "u_aux4"),
    aux5: gl.getUniformLocation(prog, "u_aux5"),
    aux6: gl.getUniformLocation(prog, "u_aux6"),
    aux7: gl.getUniformLocation(prog, "u_aux7"),
    sdepth: gl.getUniformLocation(prog, "u_sdepth"),
  });

  const syncShaders3D = (descs, srcBytes, drawsBytes) => {
    const alive = new Set();
    const src = srcBytes ? (srcBytes instanceof Uint8Array ? srcBytes : new Uint8Array(srcBytes)) : new Uint8Array(0);
    if (Array.isArray(descs)) {
      for (const d of descs) {
        if (!d || !d.gen) continue;
        const skey = `${d.slot}:${d.gen}`;
        alive.add(skey);
        if (!c3dProgCache.has(skey)) {
          if (d.vsLen > 0 && d.vsiLen > 0 && d.fsLen > 0 &&
              d.vsOff + d.vsLen <= src.byteLength &&
              d.vsiOff + d.vsiLen <= src.byteLength &&
              d.fsOff + d.fsLen <= src.byteLength) {
            const vs = c3dDecoder.decode(src.subarray(d.vsOff, d.vsOff + d.vsLen));
            const vsi = c3dDecoder.decode(src.subarray(d.vsiOff, d.vsiOff + d.vsiLen));
            const fs = c3dDecoder.decode(src.subarray(d.fsOff, d.fsOff + d.fsLen));
            const prog = compileGlProgram(gl, vs, fs);
            const progInst = compileGlProgram(gl, vsi, fs);
            const progSh = compileGlProgram(gl, vs, GLSL_M15_FS_SHADOW);
            const progShInst = compileGlProgram(gl, vsi, GLSL_M15_FS_SHADOW);
            c3dProgCache.set(skey, {
              prog, progInst, progSh, progShInst,
              loc: getC3dLocs(prog), locI: getC3dLocs(progInst),
              locSh: getC3dLocs(progSh), locShI: getC3dLocs(progShInst),
            });
          }
        }
      }
    }
    for (const [skey, entry] of c3dProgCache.entries()) {
      if (!alive.has(skey)) {
        gl.deleteProgram(entry.prog);
        gl.deleteProgram(entry.progInst);
        gl.deleteProgram(entry.progSh);
        gl.deleteProgram(entry.progShInst);
        c3dProgCache.delete(skey);
      }
    }
    c3dDrawsStaging = drawsBytes ? (drawsBytes instanceof Uint8Array ? drawsBytes : new Uint8Array(drawsBytes)) : new Uint8Array(0);
  };

  const renderPreparedGl = (e, s) => {
      if (!getViews) getViews = makeMemViews(e.memory);
      const mv = getViews();
      const d = readSceneHdr(e.memory, s.hdr.p);
      const ex = readM15ExtHdr(e.memory, s.ehdr.p);
      const lim = s.lim || M15_DEFAULT_LIMITS;
      if (d.v3Count > lim.maxV3 || d.i3Count > lim.maxI3 || d.d3Count > lim.maxD3 || d.u3Count > lim.maxU3) return null;
      if (d.v2Count > lim.maxV2 || d.i2Count > lim.maxI2 || d.d2Count > lim.maxD2 || d.texCount > lim.maxTd || d.texBytes > lim.maxTp) return null;
      if (ex.shadowD3Count > lim.maxSd3 || ex.d3ExCount > lim.maxD3x || ex.instCount > lim.maxInst || ex.d2ExCount > lim.maxD2x || ex.rtCount > lim.maxRtd || ex.postfxCount > lim.maxPfx) return null;
      const sd3 = readM15D3Ex(e.memory, s.sd3.p, ex.shadowD3Count);
      const d3x = readM15D3Ex(e.memory, s.d3x.p, ex.d3ExCount);
      const d2x = readM15D2Ex(e.memory, s.d2x.p, ex.d2ExCount);
      const rtds = readM15RtDescs(e.memory, s.rtd.p, ex.rtCount);
      const pfxs = readM15PostFx(e.memory, s.pfx.p, ex.postfxCount);
      const envArr = mv.f32.subarray(s.env.p >>> 2, (s.env.p >>> 2) + 36);
      const skyArr = mv.f32.subarray(s.sky.p >>> 2, (s.sky.p >>> 2) + 20);
      if (!ex.hasExt3d && !hasExt3dPending) {
        ext3dF32.fill(0);
        ext3dF32[2] = 0.2;
        ext3dF32[18] = 1.0;
        ext3dF32[41] = 1.0;
      }
      envArrC1.set(envArr, 0);
      if (ex.csmEnabled) envArrC1.set(ext3dF32.subarray(20, 36), 0);
      const c3dCount = Math.floor(c3dDrawsStaging.byteLength / M15_C3D_DRAW_BYTES);

      const seenTexSlots = new Set();
      const texMap = new Map();
      const texAnisoMap = new Map();
      const texHasMips = new Set();
      const tdBase = s.td.p >>> 2;
      for (let i = 0; i < d.texCount; i++) {
        const rawSlot = mv.u32[tdBase + i * 4];
        const slot = rawSlot & 0xFFFFFF;
        const aniso = (rawSlot >>> 24) & 7;
        const hasMips = ((rawSlot >>> 27) & 1) !== 0;
        const srgb = (rawSlot >>> 31) !== 0;
        const tw = mv.u32[tdBase + i * 4 + 1];
        const th = mv.u32[tdBase + i * 4 + 2];
        const off = mv.u32[tdBase + i * 4 + 3];
        if (!slot || !validTexDims(tw, th, off, d.texBytes)) continue;
        seenTexSlots.add(slot);
        const wantMips = (hasMips || aniso > 0) && (tw > 1 || th > 1);
        const px = mv.u8.subarray(s.tp.p + off, s.tp.p + off + tw * th * 4);
        let cached = texCache.get(slot);
        if (!cached || cached.isCompressed || cached.w !== tw || cached.h !== th || Boolean(cached.srgb) !== srgb || Boolean(cached.hasMips) !== wantMips) {
          if (cached) gl.deleteTexture(cached.tex);
          cached = { tex: mkTex(tw, th, px, false, false, srgb), w: tw, h: th, srgb, aniso, hasMips: wantMips };
          texCache.set(slot, cached);
          if (wantMips) {
            gl.bindTexture(gl.TEXTURE_2D, cached.tex);
            gl.generateMipmap(gl.TEXTURE_2D);
          }
        } else {
          cached.aniso = aniso;
          gl.bindTexture(gl.TEXTURE_2D, cached.tex);
          gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, tw, th, gl.RGBA, gl.UNSIGNED_BYTE, px);
          if (wantMips) gl.generateMipmap(gl.TEXTURE_2D);
        }
        texMap.set(slot, cached.tex);
        texAnisoMap.set(slot, aniso);
        if (wantMips) texHasMips.add(slot);
      }
      for (const [slot, cached] of texCache.entries()) {
        if (cached.isCompressed) {
          texMap.set(slot, cached.tex);
          texAnisoMap.set(slot, cached.aniso || 0);
          if ((cached.mipCount || 1) > 1) texHasMips.add(slot);
        } else if (!seenTexSlots.has(slot)) {
          gl.deleteTexture(cached.tex);
          texCache.delete(slot);
        }
      }

      const maxRtd = Math.max(M15_MAX_RTD, (lim && lim.maxRtd) || M15_MAX_RTD);
      const rtSelfTex = new Map();
      const rtSelfDepth = new Map();
      for (const rt of rtds) {
        if (rt.rtSlot < 1 || rt.rtSlot > maxRtd || rt.width < 1 || rt.height < 1 || rt.width > 4096 || rt.height > 4096) continue;
        rtSelfTex.set(rt.rtSlot, rt.texSlot);
        if (rt.depthTexSlot > 0) rtSelfDepth.set(rt.rtSlot, rt.depthTexSlot);
      }

      gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
      if (d.v3Count > 0) {
        vb3Cap = ensureGlCap(vb3, gl.ARRAY_BUFFER, vb3Cap, d.v3Count * 36);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, mv.u8.subarray(s.v3.p, s.v3.p + d.v3Count * 36));
      }
      if (d.i3Count > 0) {
        ib3Cap = ensureGlCap(ib3, gl.ELEMENT_ARRAY_BUFFER, ib3Cap, d.i3Count * 4);
        gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, mv.u8.subarray(s.i3.p, s.i3.p + d.i3Count * 4));
      }
      if (ex.instCount > 0) {
        instCap = ensureGlCap(instBuf, gl.ARRAY_BUFFER, instCap, ex.instCount * 80);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, mv.u8.subarray(s.inst.p, s.inst.p + ex.instCount * 80));
      }
      if (d.v2Count > 0) {
        vb2Cap = ensureGlCap(vb2, gl.ARRAY_BUFFER, vb2Cap, d.v2Count * 20);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, mv.u8.subarray(s.v2.p, s.v2.p + d.v2Count * 20));
      }
      if (d.i2Count > 0) {
        ib2Cap = ensureGlCap(ib2, gl.ELEMENT_ARRAY_BUFFER, ib2Cap, d.i2Count * 4);
        gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, mv.u8.subarray(s.i2.p, s.i2.p + d.i2Count * 4));
      }
      if (pfxs.length * 24 > pfxVStaging.length) pfxVStaging = new Float32Array(pfxs.length * 24);
      for (let pi = 0; pi < pfxs.length; pi++) {
        const pf = pfxs[pi];
        const x0 = pf.dstX, y0 = pf.dstY, x1 = pf.dstX + pf.dstW, y1 = pf.dstY + pf.dstH;
        pfxVStaging.set([x0, y0, 0, 0, x1, y0, 1, 0, x1, y1, 1, 1, x0, y0, 0, 0, x1, y1, 1, 1, x0, y1, 0, 1], pi * 24);
      }
      if (pfxs.length > 0) {
        gl.bindBuffer(gl.ARRAY_BUFFER, vbPfx);
        gl.bufferData(gl.ARRAY_BUFFER, pfxVStaging.subarray(0, pfxs.length * 24), gl.DYNAMIC_DRAW);
      }

      // 1. Shadow depth FBO pass (single shadow map or 2-cascade side-by-side CSM atlas).
      if (ex.hasShadow && ex.shadowMapSize > 0) {
        ensureShadow(ex.shadowMapSize, ex.csmEnabled);
        gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
        gl.viewport(0, 0, ex.csmEnabled ? shadowSize * 2 : shadowSize, shadowSize);
        gl.disable(gl.SCISSOR_TEST);
        gl.disable(gl.BLEND);
        gl.enable(gl.DEPTH_TEST);
        gl.depthMask(true);
        gl.depthFunc(gl.LESS);
        gl.clear(gl.DEPTH_BUFFER_BIT);
        for (const item of sd3) {
          const meshSlot = (item.targetRt >>> 16) & 0xFFFF;
          const gm = meshSlot > 0 ? meshCache.get(meshSlot) : null;
          if (meshSlot > 0 && !gm) continue;
          if (item.indexCount === 0 || (gm ? !inRange(item.firstIndex, item.indexCount, gm.indexCount) : !inRange(item.firstIndex, item.indexCount, d.i3Count))) continue;
          const casc = ex.csmEnabled ? (item.targetRt & 1) : 0;
          const shC3dTag = (item.targetRt >>> 8) & 0xFF;
          const shC3dIdx1 = shC3dTag > 0 ? ((item.flags & 0xFFFF) || shC3dTag) : 0;
          gl.viewport(casc * shadowSize, 0, shadowSize, shadowSize);
          const shEnv = casc === 1 ? envArrC1 : envArr;
          if (shC3dIdx1 > 0 && shC3dIdx1 <= c3dCount) {
            const cBase = (shC3dIdx1 - 1) * M15_C3D_DRAW_BYTES;
            const cU = new Uint32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase, 12);
            const cEnt = c3dProgCache.get(`${cU[0]}:${cU[1]}`);
            if (cEnt) {
              const sf = new Float32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase + M15_C3D_HEADER_BYTES, 120);
              const pf = new Float32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase + M15_C3D_HEADER_BYTES + M15_C3D_SCENE_BYTES, 256);
              const isInst = item.instanceCount > 0;
              const loc = isInst ? cEnt.locShI : cEnt.locSh;
              gl.colorMask(false, false, false, false);
              gl.useProgram(isInst ? cEnt.progShInst : cEnt.progSh);
              for (let ai = 0; ai < 8; ai++) {
                const raw = cU[2 + ai] & 0xFFFFFF;
                const aSf = raw !== 0 ? ((cU[2 + ai] >>> 24) & 3) : 1;
                gl.activeTexture(gl.TEXTURE2 + ai);
                gl.bindTexture(gl.TEXTURE_2D, raw !== 0 ? (texMap.get(raw) || whiteTex) : whiteTex);
                gl.bindSampler(2 + ai, getGlSampler(aSf, raw !== 0 ? (texAnisoMap.get(raw) || 0) : 0, raw !== 0 && texHasMips.has(raw)));
              }
              gl.activeTexture(gl.TEXTURE0);
              gl.uniform1f(loc.flip, 1.0);
              gl.uniformMatrix4fv(loc.vp, false, shEnv.subarray(0, 16));
              gl.uniformMatrix4fv(loc.model, false, sf.subarray(16, 32));
              if (loc.cam) gl.uniform4fv(loc.cam, sf.subarray(48, 52));
              if (loc.rig) gl.uniform4fv(loc.rig, sf.subarray(72, 120));
              if (loc.params) gl.uniform4fv(loc.params, pf);
              if (loc.aux0) gl.uniform1i(loc.aux0, 2);
              if (loc.aux1) gl.uniform1i(loc.aux1, 3);
              if (loc.aux2) gl.uniform1i(loc.aux2, 4);
              if (loc.aux3) gl.uniform1i(loc.aux3, 5);
              if (loc.aux4) gl.uniform1i(loc.aux4, 6);
              if (loc.aux5) gl.uniform1i(loc.aux5, 7);
              if (loc.aux6) gl.uniform1i(loc.aux6, 8);
              if (loc.aux7) gl.uniform1i(loc.aux7, 9);
              if (isInst) {
                if (!inRange(item.firstInstance, item.instanceCount, ex.instCount)) { gl.colorMask(true, true, true, true); continue; }
                gl.bindVertexArray(gm ? gm.vao3Inst : vao3Inst);
                bindInstBase(item.firstInstance);
                gl.drawElementsInstanced(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4, item.instanceCount);
              } else {
                gl.bindVertexArray(gm ? gm.vao3 : vao3);
                gl.drawElements(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4);
              }
              gl.colorMask(true, true, true, true);
              continue;
            }
          }
          if (item.instanceCount > 0) {
            if (!inRange(item.firstInstance, item.instanceCount, ex.instCount)) continue;
            gl.useProgram(progShInst);
            gl.uniform4fv(locs.shIEnv, shEnv);
            gl.bindVertexArray(gm ? gm.vao3Inst : vao3Inst);
            bindInstBase(item.firstInstance);
            gl.drawElementsInstanced(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4, item.instanceCount);
          } else {
            gl.useProgram(progSh);
            gl.uniform4fv(locs.shEnv, shEnv);
            gl.bindVertexArray(gm ? gm.vao3 : vao3);
            gl.drawElements(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4);
          }
        }
        for (let ui = 2; ui <= 9; ui++) gl.bindSampler(ui, null);
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      }

      const emit3d = (rtSlot, vpW, vpH, flipY, drawSky, depthMapGl, phaseFilter = null) => {
        const selfTex = rtSlot > 0 ? (rtSelfTex.get(rtSlot) || 0) : 0;
        gl.enable(gl.DEPTH_TEST);
        gl.depthMask(true);
        gl.depthFunc(gl.LESS);
        gl.enable(gl.BLEND);
        gl.activeTexture(gl.TEXTURE1);
        gl.bindTexture(gl.TEXTURE_2D, (ex.hasShadow && ex.shadowMapSize > 0 && shadowTex) || dummyDepthTex);
        gl.activeTexture(gl.TEXTURE0);
        for (const item of d3x) {
          if ((item.targetRt & 0xFF) !== rtSlot) continue;
          if (phaseFilter !== null && (((item.texSlot & 0x01000000) !== 0) ? 1 : 0) !== phaseFilter) continue;
          const meshSlot = (item.targetRt >>> 16) & 0xFFFF;
          const gm = meshSlot > 0 ? meshCache.get(meshSlot) : null;
          if (meshSlot > 0 && !gm) continue;
          if (item.indexCount === 0 || (gm ? !inRange(item.firstIndex, item.indexCount, gm.indexCount) : !inRange(item.firstIndex, item.indexCount, d.i3Count)) || item.uniformIdx >= d.u3Count) continue;
          if (item.instanceCount > 0 && !inRange(item.firstInstance, item.instanceCount, ex.instCount)) continue;
          const uOff = (s.u3.p + item.uniformIdx * UNIFORMS_3D_BYTES) >>> 2;
          const uArr = mv.f32.subarray(uOff, uOff + 100);
          const rawSlot = item.texSlot & 65535;
          const texSflags = (item.texSlot >>> 16) & 3;
          const rsDt = (item.texSlot >>> 27) & 3;
          const rsDnw = (item.texSlot >>> 29) & 1;
          const rsCm = (item.texSlot >>> 30) & 3;
          gl.depthFunc(rsDt === 2 ? gl.ALWAYS : rsDt === 1 ? gl.LEQUAL : gl.LESS);
          gl.depthMask(rsDnw === 0);
          if (rsCm === 0) {
            gl.disable(gl.CULL_FACE);
          } else {
            gl.enable(gl.CULL_FACE);
            gl.frontFace(flipY < 0 ? gl.CW : gl.CCW);
            gl.cullFace(rsCm === 2 ? gl.FRONT : gl.BACK);
          }
          const safeSlot = (selfTex !== 0 && rawSlot === selfTex) ? 0 : rawSlot;
          const t = texMap.get(safeSlot) || whiteTex;
          const texAniso = safeSlot !== 0 ? (texAnisoMap.get(safeSlot) || 0) : 0;
          const pbrMask = item.flags & 0x3FFFFFFF;
          setGlBlend((item.flags >>> 30) & 3);
          const rawNs = pbrMask & 1023;
          const rawMs = (pbrMask >>> 10) & 1023;
          const rawEs = (pbrMask >>> 20) & 1023;
          const ns = (selfTex !== 0 && rawNs === selfTex) ? 0 : rawNs;
          const ms = (selfTex !== 0 && rawMs === selfTex) ? 0 : rawMs;
          const es = (selfTex !== 0 && rawEs === selfTex) ? 0 : rawEs;
          const nSf = ns !== 0 ? ((item.texSlot >>> 18) & 3) : 0;
          const mSf = ms !== 0 ? ((item.texSlot >>> 20) & 3) : 0;
          const eSf = es !== 0 ? ((item.texSlot >>> 22) & 3) : 0;
          gl.activeTexture(gl.TEXTURE2);
          gl.bindTexture(gl.TEXTURE_2D, ns !== 0 ? (texMap.get(ns) || whiteTex) : whiteTex);
          gl.bindSampler(2, getGlSampler(nSf, ns !== 0 ? (texAnisoMap.get(ns) || 0) : 0, ns !== 0 && texHasMips.has(ns)));
          gl.activeTexture(gl.TEXTURE3);
          gl.bindTexture(gl.TEXTURE_2D, ms !== 0 ? (texMap.get(ms) || whiteTex) : whiteTex);
          gl.bindSampler(3, getGlSampler(mSf, ms !== 0 ? (texAnisoMap.get(ms) || 0) : 0, ms !== 0 && texHasMips.has(ms)));
          gl.activeTexture(gl.TEXTURE4);
          gl.bindTexture(gl.TEXTURE_2D, es !== 0 ? (texMap.get(es) || whiteTex) : whiteTex);
          gl.bindSampler(4, getGlSampler(eSf, es !== 0 ? (texAnisoMap.get(es) || 0) : 0, es !== 0 && texHasMips.has(es)));
          gl.activeTexture(gl.TEXTURE0);
          gl.bindTexture(gl.TEXTURE_2D, t);
          gl.bindSampler(0, getGlSampler(texSflags, texAniso, safeSlot !== 0 && texHasMips.has(safeSlot)));
          const c3dTag = (item.targetRt >>> 8) & 0xFF;
          const c3dIdx1 = c3dTag > 0 ? ((item.flags & 0xFFFF) || c3dTag) : 0;
          if (c3dIdx1 > 0 && c3dIdx1 <= c3dCount) {
            const cBase = (c3dIdx1 - 1) * M15_C3D_DRAW_BYTES;
            const cU = new Uint32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase, 12);
            const cEnt = c3dProgCache.get(`${cU[0]}:${cU[1]}`);
            if (cEnt) {
              for (let ai = 0; ai < 8; ai++) {
                const raw = cU[2 + ai] & 0xFFFFFF;
                const aSf = raw !== 0 ? ((cU[2 + ai] >>> 24) & 3) : 1;
                const safe = (selfTex !== 0 && raw === selfTex) ? 0 : raw;
                gl.activeTexture(gl.TEXTURE2 + ai);
                gl.bindTexture(gl.TEXTURE_2D, safe !== 0 ? (texMap.get(safe) || whiteTex) : whiteTex);
                gl.bindSampler(2 + ai, getGlSampler(aSf, safe !== 0 ? (texAnisoMap.get(safe) || 0) : 0, safe !== 0 && texHasMips.has(safe)));
              }
              const sdRaw = cU[10];
              const selfDepth = rtSlot > 0 ? (rtSelfDepth.get(rtSlot) || 0) : 0;
              const sdSafe = (sdRaw !== 0 && sdRaw !== selfDepth) ? sdRaw : 0;
              gl.activeTexture(gl.TEXTURE10);
              gl.bindTexture(gl.TEXTURE_2D, sdSafe !== 0 ? (depthMapGl.get(sdSafe) || dummyDepthTex) : dummyDepthTex);
              gl.bindSampler(10, null);
              gl.activeTexture(gl.TEXTURE0);
              const sf = new Float32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase + M15_C3D_HEADER_BYTES, 120);
              const pf = new Float32Array(c3dDrawsStaging.buffer, c3dDrawsStaging.byteOffset + cBase + M15_C3D_HEADER_BYTES + M15_C3D_SCENE_BYTES, 256);
              const isInst = item.instanceCount > 0;
              const loc = isInst ? cEnt.locI : cEnt.loc;
              gl.useProgram(isInst ? cEnt.progInst : cEnt.prog);
              gl.uniform1f(loc.flip, flipY);
              gl.uniformMatrix4fv(loc.vp, false, sf.subarray(0, 16));
              gl.uniformMatrix4fv(loc.model, false, sf.subarray(16, 32));
              gl.uniformMatrix4fv(loc.lvp, false, sf.subarray(32, 48));
              gl.uniform4fv(loc.cam, sf.subarray(48, 52));
              gl.uniform4fv(loc.ldir, sf.subarray(52, 56));
              gl.uniform4fv(loc.lcol, sf.subarray(56, 60));
              gl.uniform4fv(loc.fcol, sf.subarray(60, 64));
              gl.uniform4fv(loc.fpar, sf.subarray(64, 68));
              gl.uniform4fv(loc.epar, sf.subarray(68, 72));
              if (loc.rig) gl.uniform4fv(loc.rig, sf.subarray(72, 120));
              if (loc.params) gl.uniform4fv(loc.params, pf);
              if (loc.env) gl.uniform4fv(loc.env, envArr);
              ext3dF32[42] = vpW;
              ext3dF32[43] = vpH;
              if (loc.ext) gl.uniform4fv(loc.ext, ext3dF32);
              if (loc.alb) gl.uniform1i(loc.alb, 0);
              if (loc.sh) gl.uniform1i(loc.sh, 1);
              if (loc.aux0) gl.uniform1i(loc.aux0, 2);
              if (loc.aux1) gl.uniform1i(loc.aux1, 3);
              if (loc.aux2) gl.uniform1i(loc.aux2, 4);
              if (loc.aux3) gl.uniform1i(loc.aux3, 5);
              if (loc.aux4) gl.uniform1i(loc.aux4, 6);
              if (loc.aux5) gl.uniform1i(loc.aux5, 7);
              if (loc.aux6) gl.uniform1i(loc.aux6, 8);
              if (loc.aux7) gl.uniform1i(loc.aux7, 9);
              if (loc.sdepth) gl.uniform1i(loc.sdepth, 10);
              if (isInst) {
                gl.bindVertexArray(gm ? gm.vao3Inst : vao3Inst);
                bindInstBase(item.firstInstance);
                gl.drawElementsInstanced(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4, item.instanceCount);
              } else {
                gl.bindVertexArray(gm ? gm.vao3 : vao3);
                gl.drawElements(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4);
              }
              continue;
            }
          }
          if (item.instanceCount > 0) {
            gl.useProgram(prog3Inst);
            gl.uniform4fv(locs.p3IData, uArr);
            gl.uniform4fv(locs.p3IEnv, envArr);
            gl.uniform4fv(locs.p3IExt, ext3dF32);
            gl.uniform1f(locs.p3IFlip, flipY);
            gl.uniform1i(locs.p3ITex, 0);
            gl.uniform1i(locs.p3ISh, 1);
            gl.uniform1i(locs.p3INorm, 2);
            gl.uniform1i(locs.p3IMr, 3);
            gl.uniform1i(locs.p3IEm, 4);
            gl.bindVertexArray(gm ? gm.vao3Inst : vao3Inst);
            bindInstBase(item.firstInstance);
            gl.drawElementsInstanced(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4, item.instanceCount);
          } else {
            gl.useProgram(prog3);
            gl.uniform4fv(locs.p3Data, uArr);
            gl.uniform4fv(locs.p3Env, envArr);
            gl.uniform4fv(locs.p3Ext, ext3dF32);
            gl.uniform1f(locs.p3Flip, flipY);
            gl.uniform1i(locs.p3Tex, 0);
            gl.uniform1i(locs.p3Sh, 1);
            gl.uniform1i(locs.p3Norm, 2);
            gl.uniform1i(locs.p3Mr, 3);
            gl.uniform1i(locs.p3Em, 4);
            gl.bindVertexArray(gm ? gm.vao3 : vao3);
            gl.drawElements(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4);
          }
        }
        if (drawSky) {
          gl.disable(gl.CULL_FACE);
          gl.depthFunc(gl.LEQUAL);
          gl.depthMask(false);
          gl.disable(gl.BLEND);
          gl.useProgram(progSky);
          gl.uniform4fv(locs.skyData, skyArr);
          gl.uniform4fv(locs.skyEnv, envArr);
          gl.uniform1f(locs.skyFlip, flipY);
          gl.bindVertexArray(vaoSky);
          gl.drawArrays(gl.TRIANGLES, 0, 3);
        }
        gl.disable(gl.CULL_FACE);
        gl.depthMask(true);
        gl.depthFunc(gl.LESS);
        gl.bindSampler(0, null);
        for (let ui = 2; ui <= 9; ui++) gl.bindSampler(ui, null);
      };

      const emit2dAndPfxGl = (rtSlot, vpW, vpH, flipY, overlayMode, depthMapGl) => {
        const selfTex = rtSlot > 0 ? (rtSelfTex.get(rtSlot) || 0) : 0;
        gl.disable(gl.DEPTH_TEST);
        gl.enable(gl.BLEND);
        let di = 0;
        let pi = 0;
        while (di < d2x.length || pi < pfxs.length) {
          while (di < d2x.length) {
            const it = d2x[di];
            if (((it.flags >>> 8) & 255) === rtSlot && it.indexCount > 0 && inRange(it.firstIndex, it.indexCount, d.i2Count) &&
                (overlayMode === null || ((it.flags & 1) !== 0) === overlayMode)) break;
            di += 1;
          }
          while (pi < pfxs.length) {
            const pf = pfxs[pi];
            if (pf.targetRt === rtSlot && (overlayMode === null || ((pf.flags & 1) !== 0) === overlayMode)) break;
            pi += 1;
          }
          if (di >= d2x.length && pi >= pfxs.length) break;
          const dSeq = di < d2x.length ? (d2x[di].flags >>> 16) : 0x100000;
          const pSeq = pi < pfxs.length ? (pfxs[pi].flags >>> 16) : 0x100000;
          if (dSeq <= pSeq) {
            const item = d2x[di++];
            setGlBlend((item.flags >>> 3) & 3);
            if ((item.flags & 32) !== 0) {
              const sc = clampScissor(item.scX, item.scY, item.scW, item.scH, vpW, vpH);
              if (sc.w <= 0 || sc.h <= 0) continue;
              gl.enable(gl.SCISSOR_TEST);
              gl.scissor(sc.x, flipY < 0 ? sc.y : (vpH - sc.y - sc.h), sc.w, sc.h);
            } else {
              gl.disable(gl.SCISSOR_TEST);
            }
            gl.useProgram(prog2);
            gl.uniform2f(locs.p2Vp, vpW, vpH);
            gl.uniform1f(locs.p2Flip, flipY);
            gl.uniform1i(locs.p2Tex, 0);
            gl.activeTexture(gl.TEXTURE0);
            gl.bindVertexArray(vao2);
            const safeSlot = (selfTex !== 0 && item.texSlot === selfTex) ? 0 : item.texSlot;
            const t = texMap.get(safeSlot) || whiteTex;
            const f = (item.flags & 2) !== 0 ? gl.LINEAR : gl.NEAREST;
            const wm = (item.flags & 4) !== 0 ? gl.REPEAT : gl.CLAMP_TO_EDGE;
            gl.bindTexture(gl.TEXTURE_2D, t);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wm);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wm);
            gl.drawElements(gl.TRIANGLES, item.indexCount, gl.UNSIGNED_INT, item.firstIndex * 4);
            gl.disable(gl.SCISSOR_TEST);
          } else {
            const pf = pfxs[pi];
            const idx = pi++;
            gl.disable(gl.SCISSOR_TEST);
            gl.useProgram(progPfx);
            gl.uniform1f(locs.pfxFlip, flipY);
            gl.uniform1i(locs.pfxSrc, 0);
            gl.uniform1i(locs.pfxDepth, 1);
            gl.activeTexture(gl.TEXTURE1);
            gl.bindSampler(1, null);
            const dt = (pf.depthTexSlot !== 0 && depthMapGl.get(pf.depthTexSlot)) || dummyDepthTex;
            gl.bindTexture(gl.TEXTURE_2D, dt);
            gl.activeTexture(gl.TEXTURE0);
            gl.bindSampler(0, null);
            gl.bindVertexArray(vaoPfx);
            setGlBlend((pf.flags >>> 3) & 3);
            const safeSrc = (selfTex !== 0 && pf.srcTexSlot === selfTex) ? 0 : pf.srcTexSlot;
            const t = texMap.get(safeSrc) || whiteTex;
            gl.bindTexture(gl.TEXTURE_2D, t);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
            gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
            gl.uniform4f(locs.pfxVp, vpW, vpH, pf.dstW, pf.dstH);
            gl.uniform4f(locs.pfxMeta, pf.kind, pf.timeSec, 0, 0);
            gl.uniform4f(locs.pfxP, pf.p0, pf.p1, pf.p2, pf.p3);
            gl.uniform4f(locs.pfxTint, pf.tintR, pf.tintG, pf.tintB, 1);
            gl.drawArrays(gl.TRIANGLES, idx * 6, 6);
          }
        }
      };

      // 2. Allocate RT FBOs & evict stale RTs; publish each RT to texMap/depthMapGl only after rendering it (X07).
      const depthMapGl = new Map();
      const seenRtSlots = new Set();
      for (const rt of rtds) {
        if (rt.rtSlot < 1 || rt.rtSlot > maxRtd || rt.width < 1 || rt.height < 1 || rt.width > 4096 || rt.height > 4096) continue;
        seenRtSlots.add(rt.rtSlot);
        const wantHdr = Boolean(rt.hdr && hasHdrFbo);
        let cached = rtCache.get(rt.rtSlot);
        if (!cached || cached.w !== rt.width || cached.h !== rt.height || cached.hdr !== wantHdr) {
          if (cached) { gl.deleteFramebuffer(cached.fbo); gl.deleteFramebuffer(cached.colorFbo); gl.deleteTexture(cached.depthTex); gl.deleteTexture(cached.colorTex); }
          let actualHdr = wantHdr;
          let colorTex = mkTex(rt.width, rt.height, null, true, actualHdr);
          let depthTex = mkDepthTex(rt.width, rt.height);
          const fbo = gl.createFramebuffer();
          gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
          gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, colorTex, 0);
          gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, depthTex, 0);
          if (actualHdr && gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
            gl.deleteTexture(colorTex);
            actualHdr = false;
            colorTex = mkTex(rt.width, rt.height, null, true, false);
            gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, colorTex, 0);
          }
          const colorFbo = gl.createFramebuffer();
          gl.bindFramebuffer(gl.FRAMEBUFFER, colorFbo);
          gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, colorTex, 0);
          gl.bindFramebuffer(gl.FRAMEBUFFER, null);
          cached = { colorTex, depthTex, fbo, colorFbo, w: rt.width, h: rt.height, hdr: actualHdr };
          rtCache.set(rt.rtSlot, cached);
        }
      }
      for (const [rtSlot, cached] of rtCache.entries()) {
        if (!seenRtSlots.has(rtSlot)) {
          gl.deleteFramebuffer(cached.fbo);
          gl.deleteFramebuffer(cached.colorFbo);
          gl.deleteTexture(cached.depthTex);
          gl.deleteTexture(cached.colorTex);
          rtCache.delete(rtSlot);
        }
      }

      // 2b. Offscreen GPU RenderTexture2D FBO passes ordered by `passOrder` + topological depth-copy order (flipped Y so row 0 = screen y=0).
      const byPassGl = [...rtds].sort((a, b) => (a.passOrder || 0x7FFFFFFF) - (b.passOrder || 0x7FFFFFFF));
      const rtBySlotGl = new Map(byPassGl.map((rt) => [rt.rtSlot, rt]));
      const orderedRtsGl = [];
      const rtVisitedGl = new Set();
      const rtVisitingGl = new Set();
      const visitRtGl = (rt) => {
        if (!rt || rtVisitedGl.has(rt.rtSlot) || rtVisitingGl.has(rt.rtSlot)) return;
        rtVisitingGl.add(rt.rtSlot);
        if (rt.copyDepthFromRt > 0 && rt.copyDepthFromRt !== rt.rtSlot) {
          visitRtGl(rtBySlotGl.get(rt.copyDepthFromRt));
        }
        rtVisitingGl.delete(rt.rtSlot);
        rtVisitedGl.add(rt.rtSlot);
        orderedRtsGl.push(rt);
      };
      for (const rt of byPassGl) visitRtGl(rt);
      const copiedDepthRtsGl = new Set();
      for (const rt of orderedRtsGl) {
        if (!seenRtSlots.has(rt.rtSlot)) continue;
        const cached = rtCache.get(rt.rtSlot);
        if (!cached) continue;
        const isCopyDstGl = rt.copyDepthFromRt > 0;
        gl.bindFramebuffer(gl.FRAMEBUFFER, cached.fbo);
        const rc = unpackClear(rt.clearRgba);
        gl.viewport(0, 0, rt.width, rt.height);
        gl.disable(gl.SCISSOR_TEST);
        gl.clearColor(rc.r, rc.g, rc.b, rc.a);
        gl.clearDepth(1.0);
        gl.clear(gl.COLOR_BUFFER_BIT | ((isCopyDstGl || copiedDepthRtsGl.has(rt.rtSlot)) ? 0 : gl.DEPTH_BUFFER_BIT));
        gl.bindFramebuffer(gl.FRAMEBUFFER, cached.colorFbo);
        emit2dAndPfxGl(rt.rtSlot, rt.width, rt.height, -1.0, false, depthMapGl);
        gl.bindFramebuffer(gl.FRAMEBUFFER, cached.fbo);
        emit3d(rt.rtSlot, rt.width, rt.height, -1.0, false, depthMapGl, 0);
        for (const dstRt of orderedRtsGl) {
          if (dstRt.copyDepthFromRt === rt.rtSlot && dstRt.rtSlot !== rt.rtSlot) {
            const dstCached = rtCache.get(dstRt.rtSlot);
            if (dstCached && dstCached.w === cached.w && dstCached.h === cached.h) {
              gl.bindFramebuffer(gl.READ_FRAMEBUFFER, cached.fbo);
              gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, dstCached.fbo);
              gl.blitFramebuffer(0, 0, cached.w, cached.h, 0, 0, dstCached.w, dstCached.h, gl.DEPTH_BUFFER_BIT, gl.NEAREST);
              gl.bindFramebuffer(gl.READ_FRAMEBUFFER, null);
              gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, null);
              copiedDepthRtsGl.add(dstRt.rtSlot);
              if (dstRt.depthTexSlot !== 0) depthMapGl.set(dstRt.depthTexSlot, dstCached.depthTex);
            }
          }
        }
        const has3dP1Gl = d3x.some((item) => (item.targetRt & 0xFF) === rt.rtSlot && (item.texSlot & 0x01000000) !== 0);
        if (has3dP1Gl) {
          gl.bindFramebuffer(gl.FRAMEBUFFER, cached.fbo);
          emit3d(rt.rtSlot, rt.width, rt.height, -1.0, false, depthMapGl, 1);
        }
        // Bind color-only FBO during overlay PostFX so reading this RT's depthTex never triggers a GL feedback loop.
        gl.bindFramebuffer(gl.FRAMEBUFFER, cached.colorFbo);
        if (rt.depthTexSlot !== 0 && !isCopyDstGl) depthMapGl.set(rt.depthTexSlot, cached.depthTex);
        emit2dAndPfxGl(rt.rtSlot, rt.width, rt.height, -1.0, true, depthMapGl);
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        if (rt.texSlot !== 0) texMap.set(rt.texSlot, cached.colorTex);
      }

      // 3. Main canvas pass.
      const mc = unpackClear(d.clearRgba);
      gl.viewport(0, 0, width, height);
      gl.disable(gl.SCISSOR_TEST);
      gl.clearColor(mc.r, mc.g, mc.b, mc.a);
      gl.clearDepth(1.0);
      gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      emit2dAndPfxGl(0, width, height, 1.0, false, depthMapGl);
      emit3d(0, width, height, 1.0, ex.hasSkybox === 1, depthMapGl);
      emit2dAndPfxGl(0, width, height, 1.0, true, depthMapGl);
      gl.bindVertexArray(null);
      return { d, ex };
  };
  const extS3tc = gl.getExtension("WEBGL_compressed_texture_s3tc");
  const extS3tcSrgb = gl.getExtension("WEBGL_compressed_texture_s3tc_srgb");
  const extBptc = gl.getExtension("EXT_texture_compression_bptc");
  const extAstc = gl.getExtension("WEBGL_compressed_texture_astc");
  const compressedTexMask = 3
    | (extS3tc ? (1 << 2) : 0)
    | (extS3tcSrgb ? (1 << 3) : 0)
    | (extBptc ? (1 << 4) | (1 << 5) : 0)
    | (extAstc ? (1 << 6) | (1 << 7) : 0);
  const syncCompressedTextures = (descs, bytes) => {
    const glIntFmts = [
      gl.RGBA8, gl.SRGB8_ALPHA8,
      extS3tc ? extS3tc.COMPRESSED_RGBA_S3TC_DXT5_EXT : 0,
      extS3tcSrgb ? extS3tcSrgb.COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT : 0,
      extBptc ? extBptc.COMPRESSED_RGBA_BPTC_UNORM_EXT : 0,
      extBptc ? extBptc.COMPRESSED_SRGB_ALPHA_BPTC_UNORM_EXT : 0,
      extAstc ? extAstc.COMPRESSED_RGBA_ASTC_4x4_KHR : 0,
      extAstc ? extAstc.COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR : 0,
    ];
    const seen = new Set();
    for (const cd of descs || []) {
      if (!cd.slot || cd.fmt > 7 || (compressedTexMask & (1 << cd.fmt)) === 0) continue;
      if (cd.width < 1 || cd.height < 1 || cd.mipCount < 1 || cd.mipCount > 16) continue;
      let maxMips = 1, maxDim = Math.max(cd.width, cd.height);
      while (maxDim > 1) { maxDim >>>= 1; maxMips += 1; }
      if (cd.mipCount > maxMips) continue;
      if (cd.byteOffset + cd.byteLen > bytes.byteLength) continue;
      const isBlk = cd.fmt >= 2;
      if (isBlk && ((cd.width & 3) !== 0 || (cd.height & 3) !== 0)) continue;
      const intFmt = glIntFmts[cd.fmt];
      if (!intFmt) continue;
      seen.add(cd.slot);
      let cached = texCache.get(cd.slot);
      const cAniso = ((cd.pad || 0) >>> 2) & 7;
      const cSflags = (cd.pad || 0) & 3;
      if (cached && (!cached.isCompressed || cached.w !== cd.width || cached.h !== cd.height || cached.fmt !== cd.fmt || (cached.mipCount || 1) !== cd.mipCount)) {
        gl.deleteTexture(cached.tex);
        cached = null;
      }
      if (!cached) {
        const t = gl.createTexture();
        cached = { tex: t, w: cd.width, h: cd.height, fmt: cd.fmt, mipCount: cd.mipCount, aniso: cAniso, sflags: cSflags, isCompressed: true };
        texCache.set(cd.slot, cached);
      } else {
        cached.aniso = cAniso;
        cached.sflags = cSflags;
      }
      gl.bindTexture(gl.TEXTURE_2D, cached.tex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, cd.mipCount > 1 ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAX_LEVEL, Math.max(0, cd.mipCount - 1));
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      let cur = cd.byteOffset;
      for (let lv = 0; lv < cd.mipCount; lv++) {
        const mw = Math.max(1, cd.width >>> lv);
        const mh = Math.max(1, cd.height >>> lv);
        const bx = isBlk ? Math.ceil(mw / 4) : mw;
        const by = isBlk ? Math.ceil(mh / 4) : mh;
        const sz = isBlk ? bx * by * 16 : mw * mh * 4;
        if (cur + sz > cd.byteOffset + cd.byteLen) break;
        const slice = bytes.subarray(cur, cur + sz);
        if (isBlk) gl.compressedTexImage2D(gl.TEXTURE_2D, lv, intFmt, mw, mh, 0, slice);
        else gl.texImage2D(gl.TEXTURE_2D, lv, intFmt, mw, mh, 0, gl.RGBA, gl.UNSIGNED_BYTE, slice);
        cur += sz;
      }
    }
    for (const [slot, cached] of texCache.entries()) {
      if (cached.isCompressed && !seen.has(slot)) {
        gl.deleteTexture(cached.tex);
        texCache.delete(slot);
      }
    }
  };
  return {
    name: "webgl2",
    compressedTexMask,
    syncMeshes,
    syncCompressedTextures,
    setExt3D,
    syncShaders3D,
    renderPrepared: renderPreparedGl,
    render(e, s, tick) {
      if (!callM15Scene(e, s, width, height, tick)) return null;
      return renderPreparedGl(e, s);
    },
    dispose() {
      for (const m of meshCache.values()) {
        gl.deleteVertexArray(m.vao3);
        gl.deleteVertexArray(m.vao3Inst);
        gl.deleteBuffer(m.vbuf);
        gl.deleteBuffer(m.ibuf);
      }
      meshCache.clear();
      for (const c of texCache.values()) gl.deleteTexture(c.tex);
      texCache.clear();
      for (const c of rtCache.values()) { gl.deleteFramebuffer(c.fbo); gl.deleteFramebuffer(c.colorFbo); gl.deleteTexture(c.depthTex); gl.deleteTexture(c.colorTex); }
      rtCache.clear();
      for (const cEnt of c3dProgCache.values()) {
        gl.deleteProgram(cEnt.prog);
        gl.deleteProgram(cEnt.progInst);
        gl.deleteProgram(cEnt.progSh);
        gl.deleteProgram(cEnt.progShInst);
      }
      c3dProgCache.clear();
      gl.deleteProgram(progSh); gl.deleteProgram(progShInst); gl.deleteProgram(prog3); gl.deleteProgram(prog3Inst);
      gl.deleteProgram(progSky); gl.deleteProgram(prog2); gl.deleteProgram(progPfx);
      gl.deleteBuffer(vb3); gl.deleteBuffer(ib3); gl.deleteBuffer(instBuf);
      gl.deleteBuffer(vb2); gl.deleteBuffer(ib2); gl.deleteBuffer(vbPfx);
      gl.deleteVertexArray(vao3); gl.deleteVertexArray(vao3Inst); gl.deleteVertexArray(vaoSky);
      gl.deleteVertexArray(vao2); gl.deleteVertexArray(vaoPfx);
      if (shadowFbo) gl.deleteFramebuffer(shadowFbo);
      if (shadowTex) gl.deleteTexture(shadowTex);
      for (const smp of glSamplers) gl.deleteSampler(smp);
      for (const smp of glAnisoSamplers.values()) gl.deleteSampler(smp);
      glAnisoSamplers.clear();
      gl.deleteTexture(whiteTex);
      gl.deleteTexture(dummyDepthTex);
    },
  };
}

const DOM_CODE_TO_KEY_INDEX = Object.freeze({
  KeyA: 0, KeyB: 1, KeyC: 2, KeyD: 3, KeyE: 4, KeyF: 5, KeyG: 6, KeyH: 7,
  KeyI: 8, KeyJ: 9, KeyK: 10, KeyL: 11, KeyM: 12, KeyN: 13, KeyO: 14, KeyP: 15,
  KeyQ: 16, KeyR: 17, KeyS: 18, KeyT: 19, KeyU: 20, KeyV: 21, KeyW: 22, KeyX: 23,
  KeyY: 24, KeyZ: 25,
  Digit0: 26, Digit1: 27, Digit2: 28, Digit3: 29, Digit4: 30,
  Digit5: 31, Digit6: 32, Digit7: 33, Digit8: 34, Digit9: 35,
  ArrowUp: 36, ArrowDown: 37, ArrowLeft: 38, ArrowRight: 39,
  Space: 40, Enter: 41, Escape: 42, Tab: 43, Backspace: 44, Delete: 45,
  ShiftLeft: 46, ShiftRight: 47, ControlLeft: 48, ControlRight: 49,
  AltLeft: 50, AltRight: 51, MetaLeft: 52, MetaRight: 53,
  F1: 54, F2: 55, F3: 56, F4: 57, F5: 58, F6: 59,
  F7: 60, F8: 61, F9: 62, F10: 63, F11: 64, F12: 65,
  Home: 66, End: 67, PageUp: 68, PageDown: 69, Insert: 70,
  Minus: 71, Equal: 72, BracketLeft: 73, BracketRight: 74, Backslash: 75,
  Semicolon: 76, Quote: 77, Comma: 78, Period: 79, Slash: 80, Backquote: 81,
});

const WEB_MOUSE_CURSORS = Object.freeze([
  "default", "pointer", "text", "crosshair",
  "ew-resize", "ns-resize", "nesw-resize", "nwse-resize",
  "grab", "grabbing", "not-allowed",
]);

export const WEB_INPUT_PACKET_EX_BYTES = 308;

function domCodeToKeyIndex(code) {
  return Object.prototype.hasOwnProperty.call(DOM_CODE_TO_KEY_INDEX, code)
    ? DOM_CODE_TO_KEY_INDEX[code]
    : -1;
}

export function attachWebInputListeners(canvas, state = null) {
  const inp = state || {
    keys: new Set(),
    pressed: new Set(),
    repeat: new Set(),
    modifiers: 0,
    mouseX: 0,
    mouseY: 0,
    mouseDown: false,
    wheelX: 0,
    wheelY: 0,
    touches: new Map(),
    gamepads: [],
  };
  if (!inp.pressed) inp.pressed = new Set();
  if (!inp.repeat) inp.repeat = new Set();
  if (typeof inp.modifiers !== "number") inp.modifiers = 0;
  if (!inp.touches) inp.touches = new Map();
  if (!inp.gamepads) inp.gamepads = [];
  if (typeof inp.mouseButtons !== "number") inp.mouseButtons = inp.mouseDown ? 1 : 0;
  const win = typeof window !== "undefined" ? window : null;
  const syncMods = (ev) => {
    inp.modifiers = (ev.shiftKey ? 1 : 0) | (ev.ctrlKey ? 2 : 0) | (ev.altKey ? 4 : 0) | (ev.metaKey ? 8 : 0);
  };
  const onKeyDown = (ev) => {
    syncMods(ev);
    if (!inp.keys.has(ev.code)) inp.pressed.add(ev.code);
    if (ev.repeat) inp.repeat.add(ev.code);
    inp.keys.add(ev.code);
  };
  const onKeyUp = (ev) => {
    syncMods(ev);
    inp.keys.delete(ev.code);
  };
  const onBlur = () => {
    inp.keys.clear();
    inp.pressed.clear();
    inp.repeat.clear();
    inp.modifiers = 0;
    inp.mouseButtons = 0;
    inp.mouseDown = false;
    inp.touches.clear();
  };
  const onMouseMove = (ev) => {
    const r = canvas?.getBoundingClientRect ? canvas.getBoundingClientRect() : { left: 0, top: 0 };
    inp.mouseX = ev.clientX - r.left;
    inp.mouseY = ev.clientY - r.top;
    if (typeof ev.buttons === "number" && Number.isFinite(ev.buttons)) {
      inp.mouseButtons = ev.buttons & 31;
      inp.mouseDown = inp.mouseButtons !== 0;
    }
  };
  const onMouseDown = (ev) => {
    if (typeof ev?.buttons === "number" && Number.isFinite(ev.buttons)) {
      inp.mouseButtons = ev.buttons & 31;
    } else {
      const b = Number.isInteger(ev?.button) && ev.button >= 0 && ev.button < 5 ? ev.button : 0;
      inp.mouseButtons |= 1 << b;
    }
    inp.mouseDown = inp.mouseButtons !== 0;
  };
  const onMouseUp = (ev) => {
    if (typeof ev?.buttons === "number" && Number.isFinite(ev.buttons)) {
      inp.mouseButtons = ev.buttons & 31;
    } else {
      const b = Number.isInteger(ev?.button) && ev.button >= 0 && ev.button < 5 ? ev.button : 0;
      inp.mouseButtons &= ~(1 << b);
    }
    inp.mouseDown = inp.mouseButtons !== 0;
  };
  const onWheel = (ev) => {
    inp.wheelX = (inp.wheelX || 0) + (ev.deltaX || 0);
    inp.wheelY = (inp.wheelY || 0) + (ev.deltaY || 0);
  };
  const updateTouches = (ev, active) => {
    const r = canvas?.getBoundingClientRect ? canvas.getBoundingClientRect() : { left: 0, top: 0 };
    const list = ev.changedTouches || [];
    for (let i = 0; i < list.length; i++) {
      const t = list[i];
      if (!active) {
        inp.touches.delete(t.identifier);
      } else if (inp.touches.has(t.identifier) || inp.touches.size < 10) {
        const tx = t.clientX - r.left;
        const ty = t.clientY - r.top;
        inp.touches.set(t.identifier, { id: t.identifier | 0, x: Number.isFinite(tx) ? tx : 0, y: Number.isFinite(ty) ? ty : 0 });
      }
    }
    const first = inp.touches.values().next().value;
    if (first) {
      inp.mouseX = first.x;
      inp.mouseY = first.y;
    }
  };
  const onTouchStart = (ev) => { if (ev.cancelable) ev.preventDefault(); updateTouches(ev, true); };
  const onTouchMove = (ev) => { if (ev.cancelable) ev.preventDefault(); updateTouches(ev, true); };
  const onTouchEnd = (ev) => { updateTouches(ev, false); };
  const onTouchCancel = (ev) => { updateTouches(ev, false); };
  win?.addEventListener?.("keydown", onKeyDown);
  win?.addEventListener?.("keyup", onKeyUp);
  win?.addEventListener?.("blur", onBlur);
  win?.addEventListener?.("mouseup", onMouseUp);
  canvas?.addEventListener?.("mousemove", onMouseMove);
  canvas?.addEventListener?.("mousedown", onMouseDown);
  canvas?.addEventListener?.("wheel", onWheel, { passive: true });
  canvas?.addEventListener?.("touchstart", onTouchStart, { passive: false });
  canvas?.addEventListener?.("touchmove", onTouchMove, { passive: false });
  canvas?.addEventListener?.("touchend", onTouchEnd);
  canvas?.addEventListener?.("touchcancel", onTouchCancel);
  return {
    state: inp,
    pollGamepads() {
      const out = [null, null, null, null];
      if (typeof globalThis.navigator?.getGamepads === "function") {
        const pads = globalThis.navigator.getGamepads() || [];
        for (let i = 0; i < 4; i++) {
          out[i] = pads[i] && pads[i].connected !== false ? pads[i] : null;
        }
      }
      inp.gamepads = out;
      return out;
    },
    writePacketEx(memory, ptr, flags = 0, backingScale = 1) {
      const u32 = new Uint32Array(memory.buffer, ptr, WEB_INPUT_PACKET_EX_BYTES >>> 2);
      const i32 = new Int32Array(memory.buffer, ptr, WEB_INPUT_PACKET_EX_BYTES >>> 2);
      const f32 = new Float32Array(memory.buffer, ptr, WEB_INPUT_PACKET_EX_BYTES >>> 2);
      u32.fill(0);
      for (const code of inp.keys) {
        const ki = domCodeToKeyIndex(code);
        if (ki >= 0 && ki < 82) u32[ki >>> 5] |= 1 << (ki & 31);
      }
      for (const code of inp.pressed) {
        const ki = domCodeToKeyIndex(code);
        if (ki >= 0 && ki < 82) u32[3 + (ki >>> 5)] |= 1 << (ki & 31);
      }
      for (const code of inp.repeat) {
        const ki = domCodeToKeyIndex(code);
        if (ki >= 0 && ki < 82) u32[6 + (ki >>> 5)] |= 1 << (ki & 31);
      }
      inp.pressed.clear();
      inp.repeat.clear();
      u32[9] = ((inp.mouseButtons & 31) | (inp.touches.size > 0 ? 1 : 0)) >>> 0;
      f32[10] = Number.isFinite(inp.mouseX) ? inp.mouseX : 0;
      f32[11] = Number.isFinite(inp.mouseY) ? inp.mouseY : 0;
      f32[12] = Number.isFinite(inp.wheelX) ? inp.wheelX : 0;
      f32[13] = Number.isFinite(inp.wheelY) ? inp.wheelY : 0;
      inp.wheelX = 0;
      inp.wheelY = 0;
      u32[14] = inp.modifiers >>> 0;
      f32[15] = Number.isFinite(backingScale) && backingScale > 0 ? backingScale : 1;
      let gpMask = 0;
      const pads = this.pollGamepads();
      for (let pi = 0; pi < 4; pi++) {
        const gp = pads[pi];
        if (!gp) continue;
        gpMask |= 1 << pi;
        let btns = 0;
        const bl = Math.min(16, gp.buttons ? gp.buttons.length : 0);
        for (let bi = 0; bi < bl; bi++) {
          if (gp.buttons[bi]?.pressed) btns |= 1 << bi;
        }
        u32[18 + pi] = btns >>> 0;
        const al = Math.min(6, gp.axes ? gp.axes.length : 0);
        for (let ai = 0; ai < al; ai++) {
          const av = gp.axes[ai];
          f32[22 + pi * 6 + ai] = Number.isFinite(av) ? Math.max(-1, Math.min(1, av)) : 0;
        }
      }
      u32[16] = (flags | ((gpMask & 1) !== 0 ? 8 : 0)) >>> 0;
      u32[17] = gpMask >>> 0;
      let ti = 0;
      for (const tp of inp.touches.values()) {
        if (ti >= 10) break;
        i32[47 + ti] = tp.id | 0;
        f32[57 + ti * 2] = Number.isFinite(tp.x) ? tp.x : 0;
        f32[57 + ti * 2 + 1] = Number.isFinite(tp.y) ? tp.y : 0;
        ti += 1;
      }
      u32[46] = ti >>> 0;
    },
    dispose() {
      win?.removeEventListener?.("keydown", onKeyDown);
      win?.removeEventListener?.("keyup", onKeyUp);
      win?.removeEventListener?.("blur", onBlur);
      win?.removeEventListener?.("mouseup", onMouseUp);
      canvas?.removeEventListener?.("mousemove", onMouseMove);
      canvas?.removeEventListener?.("mousedown", onMouseDown);
      canvas?.removeEventListener?.("wheel", onWheel);
      canvas?.removeEventListener?.("touchstart", onTouchStart);
      canvas?.removeEventListener?.("touchmove", onTouchMove);
      canvas?.removeEventListener?.("touchend", onTouchEnd);
      canvas?.removeEventListener?.("touchcancel", onTouchCancel);
    },
  };
}

export function createWebHostHelpers() {
  return {
    domCodeToKeyIndex(code) {
      return domCodeToKeyIndex(code);
    },
    setMouseCursor(element, cursor) {
      if (!element || !element.style) return false;
      const css = (typeof cursor === "number" && cursor >= 0 && cursor < WEB_MOUSE_CURSORS.length)
        ? WEB_MOUSE_CURSORS[cursor]
        : (WEB_MOUSE_CURSORS.includes(cursor) ? cursor : "default");
      element.style.cursor = css;
      return true;
    },
    backingScale() {
      const dpr = Number(globalThis.devicePixelRatio);
      return Number.isFinite(dpr) && dpr > 0 ? Math.min(8, Math.max(0.25, dpr)) : 1;
    },
    async fetchBytes(url) {
      const res = await fetch(url);
      if (!res.ok) throw new Error(`fetch ${url} failed (${res.status})`);
      return new Uint8Array(await res.arrayBuffer());
    },
    storageGet(key) {
      try { return globalThis.localStorage?.getItem(key) ?? null; } catch { return null; }
    },
    storageSet(key, value) {
      try {
        const ls = globalThis.localStorage;
        if (!ls) return false;
        ls.setItem(key, String(value));
        return true;
      } catch { return false; }
    },
    storageRemove(key) {
      try {
        const ls = globalThis.localStorage;
        if (!ls) return false;
        ls.removeItem(key);
        return true;
      } catch { return false; }
    },
    urlParams() {
      const merged = new URLSearchParams();
      const searchKeys = new Set();
      const sp = new URLSearchParams(globalThis.location?.search || "");
      for (const [k, v] of sp.entries()) {
        merged.append(k, v);
        searchKeys.add(k);
      }
      const hash = globalThis.location?.hash || "";
      const qIdx = hash.indexOf("?");
      const hashQuery = qIdx >= 0
        ? hash.slice(qIdx + 1)
        : (!hash.startsWith("#/") && hash.includes("=") ? hash.slice(1) : "");
      if (hashQuery) {
        const hp = new URLSearchParams(hashQuery);
        for (const [k, v] of hp.entries()) {
          if (!searchKeys.has(k)) merged.append(k, v);
        }
      }
      return merged;
    },
    urlHash() {
      return globalThis.location?.hash || "";
    },
    setUrlHash(hash) {
      if (!globalThis.location) return false;
      const s = typeof hash === "string" ? hash : String(hash ?? "");
      if (s.length > 2048) return false;
      const norm = s.length === 0 ? "" : (s.startsWith("#") ? s : `#${s}`);
      try {
        globalThis.location.hash = norm;
        return true;
      } catch {
        return false;
      }
    },
    replaceUrl(url) {
      if (typeof url !== "string" || url.length === 0 || url.length > 2048) return false;
      for (let i = 0; i < url.length; i++) {
        const c = url.charCodeAt(i);
        if (c <= 0x20 || c === 0x7F || c === 0x22 || c === 0x27 || c === 0x60) return false;
      }
      if (!globalThis.history || typeof globalThis.history.replaceState !== "function") return false;
      try {
        const loc = globalThis.location;
        const base = loc?.href || "http://localhost/";
        const baseUrl = new URL(base);
        const baseOrigin = (loc?.origin && loc.origin !== "null") ? loc.origin : baseUrl.origin;
        if (baseOrigin === "null") {
          if (/^[a-zA-Z][a-zA-Z0-9+.-]*:/.test(url) || url.startsWith("//") || url.startsWith("/\\") || url.startsWith("\\\\")) {
            return false;
          }
        } else {
          const parsed = new URL(url, base);
          if ((parsed.protocol !== "http:" && parsed.protocol !== "https:") || parsed.origin !== baseOrigin) {
            return false;
          }
        }
        globalThis.history.replaceState(null, "", url);
        return true;
      } catch {
        return false;
      }
    },
    playGamepadRumble(pad, leftMotor, rightMotor, durationSec) {
      if (!Number.isInteger(pad) || pad < 0 || pad >= 4) return false;
      if (typeof globalThis.navigator?.getGamepads !== "function") return false;
      const lm = Number.isFinite(leftMotor) ? Math.max(0, Math.min(1, leftMotor)) : 0;
      const rm = Number.isFinite(rightMotor) ? Math.max(0, Math.min(1, rightMotor)) : 0;
      const dur = Number.isFinite(durationSec) ? Math.max(0, Math.min(60, durationSec)) : 0;
      try {
        const pads = globalThis.navigator.getGamepads();
        const gp = pads ? pads[pad] : null;
        if (!gp || gp.connected === false) return false;
        const act = gp.vibrationActuator;
        if (!act || typeof act.playEffect !== "function") return false;
        const durMs = dur <= 0 ? 0 : Math.max(1, Math.round(dur * 1000));
        if (durMs <= 0 || (lm === 0 && rm === 0)) {
          if (typeof act.reset !== "function") return false;
          Promise.resolve(act.reset()).catch(() => {});
          return true;
        }
        Promise.resolve(act.playEffect("dual-rumble", {
          startDelay: 0,
          duration: durMs,
          strongMagnitude: lm,
          weakMagnitude: rm,
        })).catch(() => {});
        return true;
      } catch {
        return false;
      }
    },
    async clipboardReadText() {
      if (!globalThis.navigator?.clipboard?.readText) return null;
      try { return await globalThis.navigator.clipboard.readText(); } catch { return null; }
    },
    async clipboardWriteText(text) {
      if (!globalThis.navigator?.clipboard?.writeText) return false;
      try { await globalThis.navigator.clipboard.writeText(String(text)); return true; } catch { return false; }
    },
    openUrl(url) {
      if (typeof url !== "string" || url.length === 0 || url.length > 2048) return false;
      for (let i = 0; i < url.length; i++) {
        const c = url.charCodeAt(i);
        if (c <= 0x20 || c === 0x7F || c === 0x22 || c === 0x27 || c === 0x60) return false;
      }
      const lower = url.toLowerCase();
      if (!((lower.startsWith("http://") && url.length > 7) || (lower.startsWith("https://") && url.length > 8) || (lower.startsWith("mailto:") && url.length > 7))) {
        return false;
      }
      if (typeof globalThis.open !== "function") return false;
      try {
        globalThis.open(url, "_blank", "noopener,noreferrer");
        return true;
      } catch {
        return false;
      }
    },
    attachFileDrop(element, onFiles) {
      if (!element || typeof element.addEventListener !== "function" || typeof onFiles !== "function") {
        return () => {};
      }
      const onDragOver = (ev) => {
        ev.preventDefault();
        if (ev.dataTransfer) ev.dataTransfer.dropEffect = "copy";
      };
      const onDrop = (ev) => {
        ev.preventDefault();
        const files = ev.dataTransfer?.files ? Array.from(ev.dataTransfer.files) : [];
        if (files.length > 0) onFiles(files);
      };
      element.addEventListener("dragover", onDragOver);
      element.addEventListener("drop", onDrop);
      return () => {
        element.removeEventListener?.("dragover", onDragOver);
        element.removeEventListener?.("drop", onDrop);
      };
    },
    openFilePicker({ accept = "", multiple = false } = {}) {
      if (typeof document === "undefined" || !document.body) return Promise.resolve([]);
      return new Promise((resolve) => {
        const input = document.createElement("input");
        input.type = "file";
        if (accept) input.accept = String(accept);
        if (multiple) input.multiple = true;
        input.style.display = "none";
        let settled = false;
        const finish = (files) => {
          if (settled) return;
          settled = true;
          try { input.remove(); } catch {}
          resolve(files);
        };
        input.addEventListener("change", () => finish(input.files ? Array.from(input.files) : []), { once: true });
        input.addEventListener("cancel", () => finish([]), { once: true });
        document.body.appendChild(input);
        try {
          input.click();
        } catch {
          finish([]);
        }
      });
    },
    downloadBlob(filename, bytes, mime = "application/octet-stream") {
      if (typeof document === "undefined" || !document.body || typeof Blob === "undefined" || typeof URL?.createObjectURL !== "function") return false;
      const blob = bytes instanceof Blob ? bytes : new Blob([bytes], { type: mime });
      const url = URL.createObjectURL(blob);
      let removed = false;
      const a = document.createElement("a");
      try {
        a.href = url;
        a.download = filename;
        a.style.display = "none";
        document.body.appendChild(a);
        a.click();
      } catch {
        try { URL.revokeObjectURL(url); } catch {}
        return false;
      } finally {
        try { a.remove(); removed = true; } catch {}
      }
      if (removed) {
        setTimeout(() => { try { URL.revokeObjectURL(url); } catch {} }, 15000);
      }
      return true;
    },
  };
}

export async function createM15WebRenderer({
  canvas,
  width = 640,
  height = 480,
  preferredBackend = "auto",
}) {
  canvas.width = width;
  canvas.height = height;
  let backend = null;
  if (preferredBackend === "auto" || preferredBackend === "webgpu") {
    backend = await createM15WebGpuBackend(canvas, width, height);
    if (!backend && preferredBackend === "webgpu") throw new Error("WebGPU requested but unavailable for M15");
  }
  if (!backend && (preferredBackend === "auto" || preferredBackend === "webgl2")) {
    backend = createM15WebGl2Backend(canvas, width, height);
    if (!backend && preferredBackend === "webgl2") throw new Error("WebGL2 requested but unavailable for M15");
  }
  if (!backend) throw new Error("neither WebGPU nor WebGL2 available for M15");
  return {
    backend: backend.name,
    compressedTexMask: backend.compressedTexMask || 3,
    syncMeshes: backend.syncMeshes,
    syncCompressedTextures: backend.syncCompressedTextures,
    setExt3D: backend.setExt3D,
    syncShaders3D: backend.syncShaders3D,
    renderPrepared: backend.renderPrepared,
    render: backend.render,
    dispose: backend.dispose,
  };
}

export async function mountM15Web({
  wasmUrl,
  canvas,
  width = 640,
  height = 480,
  preferredBackend = "auto",
  limits = null,
  onBeforeRender = null,
  onFrame = null,
}) {
  const res = await fetch(wasmUrl);
  if (!res.ok) throw new Error(`fetch ${wasmUrl} failed (${res.status})`);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const s = allocM15Scratch(e, limits);

  let backend = null;
  try {
    if (preferredBackend === "auto" || preferredBackend === "webgpu") {
      backend = await createM15WebGpuBackend(canvas, width, height);
      if (!backend && preferredBackend === "webgpu") throw new Error("WebGPU requested but unavailable for M15");
    }
    if (!backend && (preferredBackend === "auto" || preferredBackend === "webgl2")) {
      backend = createM15WebGl2Backend(canvas, width, height);
      if (!backend && preferredBackend === "webgl2") throw new Error("WebGL2 requested but unavailable for M15");
    }
    if (!backend) throw new Error("neither WebGPU nor WebGL2 available for M15");
  } catch (err) {
    freeM15Scratch(e, s);
    throw err;
  }

  let tick = 0;
  let rafId = 0;
  let disposed = false;
  function stepFrame() {
    if (disposed) return;
    if (onBeforeRender) onBeforeRender(e, s, backend, tick >>> 0);
    const out = backend.render(e, s, tick >>> 0);
    if (out && onFrame) onFrame(out);
    if (disposed) return;
    tick = (tick + 1) >>> 0;
    rafId = requestAnimationFrame(stepFrame);
  }
  const dispose = () => {
    if (disposed) return;
    disposed = true;
    cancelAnimationFrame(rafId);
    backend.dispose();
    freeM15Scratch(e, s);
  };
  try {
    stepFrame();
  } catch (err) {
    dispose();
    throw err;
  }

  return {
    backend: backend.name,
    compressedTexMask: backend.compressedTexMask || 3,
    syncMeshes: backend.syncMeshes,
    syncCompressedTextures: backend.syncCompressedTextures,
    dispose,
  };
}
