// Zero-bundler browser host presenting jonlib_web's Wasm32 command stream via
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

function allocScratch(e) {
  const ptrs = {
    v3: e.blood_alloc(MAX_V3 * 36, 16) >>> 0,
    i3: e.blood_alloc(MAX_I3 * 4, 16) >>> 0,
    c3: e.blood_alloc(MAX_C3 * 16, 16) >>> 0,
    u3: e.blood_alloc(UNIFORMS_3D_BYTES, 16) >>> 0,
    v2: e.blood_alloc(MAX_V2 * 20, 16) >>> 0,
    i2: e.blood_alloc(MAX_I2 * 4, 16) >>> 0,
    c2: e.blood_alloc(MAX_C2 * 16, 16) >>> 0,
    tex: e.blood_alloc(TEX_BYTES, 16) >>> 0,
    desc: e.blood_alloc(FRAME_DESC_BYTES, 16) >>> 0,
  };
  for (const [k, p] of Object.entries(ptrs)) {
    if (!p) throw new Error(`blood_alloc failed for ${k}`);
  }
  return ptrs;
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
  if (!ctx) return null;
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
      const ok = e.jonlib_web_build_gpu_scene(width, height, tick >>> 0, p.v3, MAX_V3, p.i3, MAX_I3, p.c3, MAX_C3, p.u3, p.v2, MAX_V2, p.i2, MAX_I2, p.c2, MAX_C2, p.tex, TEX_BYTES, p.desc);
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
      const ok = e.jonlib_web_build_gpu_scene(width, height, tick >>> 0, p.v3, MAX_V3, p.i3, MAX_I3, p.c3, MAX_C3, p.u3, p.v2, MAX_V2, p.i2, MAX_I2, p.c2, MAX_C2, p.tex, TEX_BYTES, p.desc);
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
      gl.deleteTexture(whiteTex); gl.deleteTexture(checkerTex);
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
      e.jonlib_web_render_demo_rgba(width, height, tick >>> 0, fbPtr, byteLen);
      const view = new Uint8ClampedArray(e.memory.buffer, fbPtr, byteLen);
      ctx.putImageData(new ImageData(new Uint8ClampedArray(view), width, height), 0, 0);
    },
    dispose() {
      if (fbPtr) { e.blood_free(fbPtr, byteLen); fbPtr = 0; }
    },
  };
}

export async function mountJonlibWeb({
  wasmUrl,
  canvas,
  width = 320,
  height = 240,
  preferredBackend = "auto",
}) {
  const res = await fetch(wasmUrl);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const scratch = allocScratch(e);

  let backend = null;
  if (preferredBackend === "auto" || preferredBackend === "webgpu") {
    backend = await createWebGpuBackend(canvas, width, height);
  }
  if (!backend && (preferredBackend === "auto" || preferredBackend === "webgl2")) {
    backend = createWebGl2Backend(canvas, width, height);
  }
  if (!backend) {
    backend = createCanvas2dBackend(canvas, width, height, e);
  }

  const inputState = { keys: new Set(), mouseX: 0, mouseY: 0, mouseDown: false, gamepads: [] };
  const onKeyDown = (ev) => inputState.keys.add(ev.code);
  const onKeyUp = (ev) => inputState.keys.delete(ev.code);
  const onMouseMove = (ev) => {
    const r = canvas.getBoundingClientRect();
    inputState.mouseX = ev.clientX - r.left;
    inputState.mouseY = ev.clientY - r.top;
  };
  const onMouseDown = () => { inputState.mouseDown = true; };
  const onMouseUp = () => { inputState.mouseDown = false; };
  window.addEventListener("keydown", onKeyDown);
  window.addEventListener("keyup", onKeyUp);
  canvas.addEventListener("mousemove", onMouseMove);
  canvas.addEventListener("mousedown", onMouseDown);
  window.addEventListener("mouseup", onMouseUp);

  let tick = 0;
  let rafId = 0;
  let audioCtx = null;

  function renderFrame() {
    if (typeof navigator.getGamepads === "function") {
      inputState.gamepads = Array.from(navigator.getGamepads()).filter(Boolean);
    }
    backend.render(e, scratch, tick >>> 0);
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
    backend: backend.name,
    input: inputState,
    playTestTone,
    dispose() {
      cancelAnimationFrame(rafId);
      window.removeEventListener("keydown", onKeyDown);
      window.removeEventListener("keyup", onKeyUp);
      canvas.removeEventListener("mousemove", onMouseMove);
      canvas.removeEventListener("mousedown", onMouseDown);
      window.removeEventListener("mouseup", onMouseUp);
      backend.dispose();
      freeScratch(e, scratch);
      if (audioCtx) audioCtx.close();
    },
  };
}

// =====================================================================
// M10 Interactive Wasm32 Game Runtime (multi-material 3D + dynamic textures)
// =====================================================================

const NEB_MAX_V3 = 8192;
const NEB_MAX_I3 = 24576;
const NEB_MAX_D3 = 64;
const NEB_MAX_U3 = 64;
const NEB_U3_STRIDE = 512; // >= 400 bytes, 256-byte aligned for WebGPU dynamic uniform offsets
const NEB_MAX_V2 = 8192;
const NEB_MAX_I2 = 24576;
const NEB_MAX_D2 = 128;
const NEB_MAX_TEX = 32;
const NEB_MAX_TEX_PX = 262144;
const NEB_INPUT_BYTES = 32;
const NEB_HDR_BYTES = 64;

const WGSL_NEB_3D = WGSL_COMMON + `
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
@group(1) @binding(0) var samp: sampler;
@group(1) @binding(1) var tex: texture_2d<f32>;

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

function allocNebulaScratch(e) {
  const must = (bytes) => {
    const p = e.blood_alloc(bytes, 16) >>> 0;
    if (!p) throw new Error(`blood_alloc(${bytes}) failed`);
    return { p, bytes };
  };
  const stateBytes = e.nebula_web_state_bytes() >>> 0;
  return {
    state: must(stateBytes),
    input: must(NEB_INPUT_BYTES),
    v3: must(NEB_MAX_V3 * 36),
    i3: must(NEB_MAX_I3 * 4),
    d3: must(NEB_MAX_D3 * 16),
    u3: must(NEB_MAX_U3 * UNIFORMS_3D_BYTES),
    v2: must(NEB_MAX_V2 * 20),
    i2: must(NEB_MAX_I2 * 4),
    d2: must(NEB_MAX_D2 * 16),
    td: must(NEB_MAX_TEX * 16),
    tp: must(NEB_MAX_TEX_PX),
    hdr: must(NEB_HDR_BYTES),
  };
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
  return e.nebula_web_frame(
    s.state.p, s.input.p, dt, width >>> 0, height >>> 0,
    s.v3.p, NEB_MAX_V3, s.i3.p, NEB_MAX_I3, s.d3.p, NEB_MAX_D3, s.u3.p, NEB_MAX_U3,
    s.v2.p, NEB_MAX_V2, s.i2.p, NEB_MAX_I2, s.d2.p, NEB_MAX_D2,
    s.td.p, NEB_MAX_TEX, s.tp.p, NEB_MAX_TEX_PX, s.hdr.p,
  ) >>> 0;
}

async function createNebulaWebGpuBackend(canvas, width, height) {
  if (!navigator.gpu) return null;
  const adapter = await navigator.gpu.requestAdapter();
  if (!adapter) return null;
  const device = await adapter.requestDevice();
  const ctx = canvas.getContext("webgpu");
  const format = navigator.gpu.getPreferredCanvasFormat();
  ctx.configure({ device, format, alphaMode: "opaque" });

  const mod3 = device.createShaderModule({ code: WGSL_NEB_3D });
  const mod2 = device.createShaderModule({ code: WGSL_2D });
  const u3Bgl = device.createBindGroupLayout({
    entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: UNIFORMS_3D_BYTES } }],
  });
  const texBgl = device.createBindGroupLayout({
    entries: [
      { binding: 0, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
    ],
  });
  const blend = {
    color: { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha", operation: "add" },
    alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" },
  };
  const pipe3 = device.createRenderPipeline({
    layout: device.createPipelineLayout({ bindGroupLayouts: [u3Bgl, texBgl] }),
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
    fragment: { module: mod3, entryPoint: "fs_main", targets: [{ format, blend }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
    depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
  });
  const pipe2 = device.createRenderPipeline({
    layout: "auto",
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
    fragment: { module: mod2, entryPoint: "fs_main", targets: [{ format, blend }] },
    primitive: { topology: "triangle-list", cullMode: "none" },
  });

  const vb3 = device.createBuffer({ size: NEB_MAX_V3 * 36, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  const ib3 = device.createBuffer({ size: NEB_MAX_I3 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
  const ub3 = device.createBuffer({ size: NEB_MAX_U3 * NEB_U3_STRIDE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const vb2 = device.createBuffer({ size: NEB_MAX_V2 * 20, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  const ib2 = device.createBuffer({ size: NEB_MAX_I2 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
  const ub2 = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  device.queue.writeBuffer(ub2, 0, new Float32Array([width, height, 0, 0]));
  const depthTex = device.createTexture({ size: [width, height], format: "depth24plus", usage: GPUTextureUsage.RENDER_ATTACHMENT });
  const sampNear = device.createSampler({ magFilter: "nearest", minFilter: "nearest", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
  const sampLin = device.createSampler({ magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
  const sampNearRep = device.createSampler({ magFilter: "nearest", minFilter: "nearest", addressModeU: "repeat", addressModeV: "repeat" });
  const sampLinRep = device.createSampler({ magFilter: "linear", minFilter: "linear", addressModeU: "repeat", addressModeV: "repeat" });

  const whiteTex = device.createTexture({ size: [1, 1], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
  device.queue.writeBuffer(ub2, 0, new Float32Array([width, height, 0, 0]));
  device.queue.writeTexture({ texture: whiteTex }, new Uint8Array([255, 255, 255, 255]), { bytesPerRow: 4 }, [1, 1]);
  const whiteBg3 = device.createBindGroup({ layout: texBgl, entries: [{ binding: 0, resource: sampNear }, { binding: 1, resource: whiteTex.createView() }] });
  const whiteBg2 = device.createBindGroup({ layout: pipe2.getBindGroupLayout(0), entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampNear }, { binding: 2, resource: whiteTex.createView() }] });
  const u3Bg = device.createBindGroup({ layout: u3Bgl, entries: [{ binding: 0, resource: { buffer: ub3, offset: 0, size: UNIFORMS_3D_BYTES } }] });
  const u3Staging = new Uint8Array(NEB_MAX_U3 * NEB_U3_STRIDE);

  return {
    name: "webgpu",
    render(e, s) {
      const d = readSceneHdr(e.memory, s.hdr.p);
      const texMap = new Map();
      const frameTexs = [];
      const td = new Uint32Array(e.memory.buffer, s.td.p, d.texCount * 4);
      for (let i = 0; i < d.texCount; i++) {
        const slot = td[i * 4];
        const tw = td[i * 4 + 1];
        const th = td[i * 4 + 2];
        const off = td[i * 4 + 3];
        if (!tw || !th) continue;
        const t = device.createTexture({ size: [tw, th], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
        device.queue.writeTexture({ texture: t }, new Uint8Array(e.memory.buffer, s.tp.p + off, tw * th * 4), { bytesPerRow: tw * 4 }, [tw, th]);
        frameTexs.push(t);
        const view = t.createView();
        texMap.set(slot, {
          bg3: device.createBindGroup({ layout: texBgl, entries: [{ binding: 0, resource: sampLin }, { binding: 1, resource: view }] }),
          bg2Near: device.createBindGroup({ layout: pipe2.getBindGroupLayout(0), entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampNear }, { binding: 2, resource: view }] }),
          bg2Lin: device.createBindGroup({ layout: pipe2.getBindGroupLayout(0), entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampLin }, { binding: 2, resource: view }] }),
          bg2NearRep: device.createBindGroup({ layout: pipe2.getBindGroupLayout(0), entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampNearRep }, { binding: 2, resource: view }] }),
          bg2LinRep: device.createBindGroup({ layout: pipe2.getBindGroupLayout(0), entries: [{ binding: 0, resource: { buffer: ub2 } }, { binding: 1, resource: sampLinRep }, { binding: 2, resource: view }] }),
        });
      }
      if (d.v3Count > 0) device.queue.writeBuffer(vb3, 0, new Uint8Array(e.memory.buffer, s.v3.p, d.v3Count * 36));
      if (d.i3Count > 0) device.queue.writeBuffer(ib3, 0, new Uint8Array(e.memory.buffer, s.i3.p, d.i3Count * 4));
      for (let ui = 0; ui < d.u3Count; ui++) {
        const src = new Uint8Array(e.memory.buffer, s.u3.p + ui * UNIFORMS_3D_BYTES, UNIFORMS_3D_BYTES);
        u3Staging.set(src, ui * NEB_U3_STRIDE);
      }
      if (d.u3Count > 0) device.queue.writeBuffer(ub3, 0, u3Staging, 0, d.u3Count * NEB_U3_STRIDE);
      if (d.v2Count > 0) device.queue.writeBuffer(vb2, 0, new Uint8Array(e.memory.buffer, s.v2.p, d.v2Count * 20));
      if (d.i2Count > 0) device.queue.writeBuffer(ib2, 0, new Uint8Array(e.memory.buffer, s.i2.p, d.i2Count * 4));

      const d2 = new Uint32Array(e.memory.buffer, s.d2.p, d.d2Count * 4);
      const d3 = new Uint32Array(e.memory.buffer, s.d3.p, d.d3Count * 4);
      const enc = device.createCommandEncoder();
      const targetView = ctx.getCurrentTexture().createView();

      const passBg = enc.beginRenderPass({ colorAttachments: [{ view: targetView, clearValue: unpackClear(d.clearRgba), loadOp: "clear", storeOp: "store" }] });
      passBg.setPipeline(pipe2);
      passBg.setVertexBuffer(0, vb2);
      passBg.setIndexBuffer(ib2, "uint32");
      for (let i = 0; i < d.d2Count; i++) {
        const flags = d2[i * 4 + 3];
        if ((flags & 1) !== 0) continue;
        const tslot = d2[i * 4 + 2];
        const ent = texMap.get(tslot);
        const lin = (flags & 2) !== 0;
        const rep = (flags & 4) !== 0;
        const bg = ent ? (rep ? (lin ? ent.bg2LinRep : ent.bg2NearRep) : (lin ? ent.bg2Lin : ent.bg2Near)) : whiteBg2;
        passBg.setBindGroup(0, bg);
        passBg.drawIndexed(d2[i * 4 + 1], 1, d2[i * 4], 0, 0);
      }
      passBg.end();

      const pass3 = enc.beginRenderPass({
        colorAttachments: [{ view: targetView, loadOp: "load", storeOp: "store" }],
        depthStencilAttachment: { view: depthTex.createView(), depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "store" },
      });
      pass3.setPipeline(pipe3);
      pass3.setVertexBuffer(0, vb3);
      pass3.setIndexBuffer(ib3, "uint32");
      for (let i = 0; i < d.d3Count; i++) {
        const ui = d3[i * 4 + 2];
        const tslot = d3[i * 4 + 3];
        const ent = texMap.get(tslot);
        pass3.setBindGroup(0, u3Bg, [ui * NEB_U3_STRIDE]);
        pass3.setBindGroup(1, ent ? ent.bg3 : whiteBg3);
        pass3.drawIndexed(d3[i * 4 + 1], 1, d3[i * 4], 0, 0);
      }
      pass3.end();

      const passHud = enc.beginRenderPass({ colorAttachments: [{ view: targetView, loadOp: "load", storeOp: "store" }] });
      passHud.setPipeline(pipe2);
      passHud.setVertexBuffer(0, vb2);
      passHud.setIndexBuffer(ib2, "uint32");
      for (let i = 0; i < d.d2Count; i++) {
        const flags = d2[i * 4 + 3];
        if ((flags & 1) === 0) continue;
        const tslot = d2[i * 4 + 2];
        const ent = texMap.get(tslot);
        const lin = (flags & 2) !== 0;
        const rep = (flags & 4) !== 0;
        const bg = ent ? (rep ? (lin ? ent.bg2LinRep : ent.bg2NearRep) : (lin ? ent.bg2Lin : ent.bg2Near)) : whiteBg2;
        passHud.setBindGroup(0, bg);
        passHud.drawIndexed(d2[i * 4 + 1], 1, d2[i * 4], 0, 0);
      }
      passHud.end();

      device.queue.submit([enc.finish()]);
      for (const t of frameTexs) t.destroy();
      return d;
    },
    dispose() {
      vb3.destroy(); ib3.destroy(); ub3.destroy();
      vb2.destroy(); ib2.destroy(); ub2.destroy();
      depthTex.destroy(); whiteTex.destroy();
      device.destroy();
    },
  };
}

function createNebulaWebGl2Backend(canvas, width, height) {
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
  gl.bufferData(gl.ARRAY_BUFFER, NEB_MAX_V3 * 36, gl.DYNAMIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, 36, 24);
  gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 36, 32);
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, NEB_MAX_I3 * 4, gl.DYNAMIC_DRAW);

  const vao2 = gl.createVertexArray();
  const vb2 = gl.createBuffer();
  const ib2 = gl.createBuffer();
  gl.bindVertexArray(vao2);
  gl.bindBuffer(gl.ARRAY_BUFFER, vb2);
  gl.bufferData(gl.ARRAY_BUFFER, NEB_MAX_V2 * 20, gl.DYNAMIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 20, 0);
  gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 20, 8);
  gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, 16);
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib2);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, NEB_MAX_I2 * 4, gl.DYNAMIC_DRAW);
  gl.bindVertexArray(null);

  const mkTex = (tw, th, bytes, lin) => {
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    const f = lin ? gl.LINEAR : gl.NEAREST;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, tw, th, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes);
    return t;
  };
  const whiteTex = mkTex(1, 1, new Uint8Array([255, 255, 255, 255]), false);

  return {
    name: "webgl2",
    render(e, s) {
      const d = readSceneHdr(e.memory, s.hdr.p);
      const texMap = new Map();
      const frameTexs = [];
      const td = new Uint32Array(e.memory.buffer, s.td.p, d.texCount * 4);
      for (let i = 0; i < d.texCount; i++) {
        const slot = td[i * 4];
        const tw = td[i * 4 + 1];
        const th = td[i * 4 + 2];
        const off = td[i * 4 + 3];
        if (!tw || !th) continue;
        const t = mkTex(tw, th, new Uint8Array(e.memory.buffer, s.tp.p + off, tw * th * 4), true);
        texMap.set(slot, t);
        frameTexs.push(t);
      }
      const c = unpackClear(d.clearRgba);
      gl.viewport(0, 0, width, height);
      gl.enable(gl.BLEND);
      gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      gl.clearColor(c.r, c.g, c.b, c.a);
      gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      gl.activeTexture(gl.TEXTURE0);

      gl.bindBuffer(gl.ARRAY_BUFFER, vb2);
      if (d.v2Count > 0) gl.bufferSubData(gl.ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, s.v2.p, d.v2Count * 20));
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib2);
      if (d.i2Count > 0) gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, s.i2.p, d.i2Count * 4));
      const d2 = new Uint32Array(e.memory.buffer, s.d2.p, d.d2Count * 4);

      gl.disable(gl.DEPTH_TEST);
      gl.useProgram(prog2);
      gl.uniform2f(uVpLoc, width, height);
      gl.uniform1i(uTex2Loc, 0);
      gl.bindVertexArray(vao2);
      for (let i = 0; i < d.d2Count; i++) {
        const flags = d2[i * 4 + 3];
        if ((flags & 1) !== 0) continue;
        const t = texMap.get(d2[i * 4 + 2]) || whiteTex;
        const f = (flags & 2) !== 0 ? gl.LINEAR : gl.NEAREST;
        const wmode = (flags & 4) !== 0 ? gl.REPEAT : gl.CLAMP_TO_EDGE;
        gl.bindTexture(gl.TEXTURE_2D, t);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wmode);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wmode);
        gl.drawElements(gl.TRIANGLES, d2[i * 4 + 1], gl.UNSIGNED_INT, d2[i * 4] * 4);
      }

      gl.enable(gl.DEPTH_TEST);
      gl.depthFunc(gl.LESS);
      gl.useProgram(prog3);
      gl.uniform1i(uTex3Loc, 0);
      gl.bindVertexArray(vao3);
      gl.bindBuffer(gl.ARRAY_BUFFER, vb3);
      if (d.v3Count > 0) gl.bufferSubData(gl.ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, s.v3.p, d.v3Count * 36));
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib3);
      if (d.i3Count > 0) gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, new Uint8Array(e.memory.buffer, s.i3.p, d.i3Count * 4));
      const d3 = new Uint32Array(e.memory.buffer, s.d3.p, d.d3Count * 4);
      for (let i = 0; i < d.d3Count; i++) {
        const ui = d3[i * 4 + 2];
        gl.uniform4fv(uDataLoc, new Float32Array(e.memory.buffer, s.u3.p + ui * UNIFORMS_3D_BYTES, 100));
        gl.bindTexture(gl.TEXTURE_2D, texMap.get(d3[i * 4 + 3]) || whiteTex);
        gl.drawElements(gl.TRIANGLES, d3[i * 4 + 1], gl.UNSIGNED_INT, d3[i * 4] * 4);
      }

      gl.disable(gl.DEPTH_TEST);
      gl.useProgram(prog2);
      gl.uniform2f(uVpLoc, width, height);
      gl.uniform1i(uTex2Loc, 0);
      gl.bindVertexArray(vao2);
      for (let i = 0; i < d.d2Count; i++) {
        const flags = d2[i * 4 + 3];
        if ((flags & 1) === 0) continue;
        const t = texMap.get(d2[i * 4 + 2]) || whiteTex;
        const f = (flags & 2) !== 0 ? gl.LINEAR : gl.NEAREST;
        const wmode = (flags & 4) !== 0 ? gl.REPEAT : gl.CLAMP_TO_EDGE;
        gl.bindTexture(gl.TEXTURE_2D, t);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wmode);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wmode);
        gl.drawElements(gl.TRIANGLES, d2[i * 4 + 1], gl.UNSIGNED_INT, d2[i * 4] * 4);
      }
      gl.bindVertexArray(null);
      for (const t of frameTexs) gl.deleteTexture(t);
      return d;
    },
    dispose() {
      gl.deleteProgram(prog3); gl.deleteProgram(prog2);
      gl.deleteBuffer(vb3); gl.deleteBuffer(ib3); gl.deleteVertexArray(vao3);
      gl.deleteBuffer(vb2); gl.deleteBuffer(ib2); gl.deleteVertexArray(vao2);
      gl.deleteTexture(whiteTex);
    },
  };
}

export async function mountNebulaWeb({
  wasmUrl,
  canvas,
  width = 640,
  height = 480,
  preferredBackend = "auto",
  onFrame = null,
}) {
  const res = await fetch(wasmUrl);
  const bytes = await res.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

  canvas.width = width;
  canvas.height = height;
  const s = allocNebulaScratch(e);
  e.nebula_web_init(42, s.state.p);

  let backend = null;
  if (preferredBackend === "auto" || preferredBackend === "webgpu") {
    backend = await createNebulaWebGpuBackend(canvas, width, height);
  }
  if (!backend) {
    backend = createNebulaWebGl2Backend(canvas, width, height);
  }
  if (!backend) throw new Error("neither WebGPU nor WebGL2 available for nebula_drift_web");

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
  window.addEventListener("keydown", onKeyDown);
  window.addEventListener("keyup", onKeyUp);

  let lastTs = performance.now();
  let rafId = 0;
  let audioCtx = null;

  function stepFrame(ts) {
    const dt = Math.min(Math.max((ts - lastTs) / 1000, 0.004), 0.05);
    lastTs = ts;
    let gpX = 0, gpY = 0, gpBtns = 0;
    if (typeof navigator.getGamepads === "function") {
      const pads = navigator.getGamepads();
      if (pads && pads[0]) {
        gpX = Math.abs(pads[0].axes[0] || 0) > 0.15 ? pads[0].axes[0] : 0;
        gpY = Math.abs(pads[0].axes[1] || 0) > 0.15 ? pads[0].axes[1] : 0;
        if (pads[0].buttons[0] && pads[0].buttons[0].pressed) gpBtns |= 1;
      }
    }
    const iu = new Uint32Array(e.memory.buffer, s.input.p, 8);
    const ifl = new Float32Array(e.memory.buffer, s.input.p, 8);
    iu[0] = keyMask;
    iu[1] = pressedMask;
    ifl[2] = 0; ifl[3] = 0;
    iu[4] = 0;
    ifl[5] = gpX; ifl[6] = gpY;
    iu[7] = gpBtns;
    pressedMask = 0;

    if (callNebulaFrame(e, s, dt, width, height)) {
      const hdr = backend.render(e, s);
      if (onFrame) onFrame(hdr);
    }
    rafId = requestAnimationFrame(stepFrame);
  }

  function playMusicSlice(frames = 24000, sampleRate = 48000) {
    if (!audioCtx) audioCtx = new AudioContext({ sampleRate });
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const ptr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!ptr) return;
    e.nebula_web_mix_audio(s.state.p, sampleRate, ptr, floats);
    const pcm = new Float32Array(e.memory.buffer, ptr, floats);
    const buf = audioCtx.createBuffer(2, frames, sampleRate);
    const l = buf.getChannelData(0), r = buf.getChannelData(1);
    for (let i = 0; i < frames; i++) { l[i] = pcm[i * 2]; r[i] = pcm[i * 2 + 1]; }
    e.blood_free(ptr, pcmBytes);
    const src = audioCtx.createBufferSource();
    src.buffer = buf;
    src.connect(audioCtx.destination);
    src.start();
  }

  stepFrame(lastTs);
  return {
    backend: backend.name,
    playMusicSlice,
    dispose() {
      cancelAnimationFrame(rafId);
      window.removeEventListener("keydown", onKeyDown);
      window.removeEventListener("keyup", onKeyUp);
      backend.dispose();
      freeNebulaScratch(e, s);
      if (audioCtx) audioCtx.close();
    },
  };
}
