import wasmSizes from './wasm-sizes.json';

export interface BenchRow {
  label: string;
  sub: string;
  fletchMs: string;
  rivalLabel: string;
  rivalMs?: string;
  gain: string;
  fletchPct: number;
  rivalPct?: number;
}

export interface BenchTab {
  id: string;
  label: string;
  leftHead: string;
  fletchHead: string;
  rivalHead: string;
  gainHead: string;
  rows: BenchRow[];
}

export interface ProvedKernel {
  fn: string;
  module: string;
  proved: number;
  category: 'Physics' | 'Rendering & Anim' | 'World & Nav' | 'Cloth & Spatial';
  note: string;
}

export interface BackendTarget {
  pkg: string;
  platform: string;
  gpu: string;
  audio: string;
  input: string;
  parity: string;
  ci: string;
}

export interface WasmDemo {
  id: 'terra' | 'nebula' | 'm15';
  tabLabel: string;
  title: string;
  sizeLabel: string;
  bytes: string;
  summary: string;
  controls: string;
  poster: string;
  wasm: string;
  source: string;
}

export interface DocNavEntry {
  slug: string;
  title: string;
  section: 'Start' | 'Core Engine' | 'Platform & Proof';
  order: number;
  shortDesc: string;
}

const fmtKb = (b: number) => `${Math.round(b / 1000)} KB`;
const fmtBytes = (b: number) => `${b.toLocaleString('en-US')} B`;
const nebulaPctVsM18 = Math.round(((wasmSizes.nebula - 718244) / 718244) * 1000) / 10;

export const SITE_META = {
  name: 'Fletch',
  milestone: 'M45',
  bloodVersion: '0.0.22',
  repoUrl: 'https://github.com/jonathanperis/fletch',
  siteUrl: 'https://jonathanperis.dev/fletch/',
  heroStats: [
    { value: '43/43', label: 'loop-proved kernels' },
    { value: '7', label: 'hardware targets' },
    { value: '0', label: 'Wasm32 imports' },
    { value: '188', label: 'tests · 52 properties' },
    { value: 'caps: []', label: 'pure simulation core' },
  ],
} as const;

export const BENCH_TABS: BenchTab[] = [
  {
    id: 'metal',
    label: '2D Metal',
    leftHead: 'workload (Apple M1, --release)',
    fletchHead: 'Fletch',
    rivalHead: 'Raylib v6.2',
    gainHead: 'vs rival',
    rows: [
      {
        label: '250k bunnies (bulk)',
        sub: '1,000,000 verts/frame, zero-mutex ring',
        fletchMs: '9.93 ms',
        rivalMs: '16.86 ms',
        rivalLabel: 'Raylib v6.2 (59 fps)',
        gain: '1.70× faster',
        fletchPct: 58.9,
        rivalPct: 100,
      },
      {
        label: '250k bunnies (per_quad)',
        sub: '3-slot warmed Metal ring',
        fletchMs: '10.70 ms',
        rivalMs: '16.86 ms',
        rivalLabel: 'Raylib v6.2',
        gain: '1.58× faster',
        fletchPct: 63.5,
        rivalPct: 100,
      },
      {
        label: '100k bunnies (bulk)',
        sub: '400,000 verts/frame (247 fps)',
        fletchMs: '4.05 ms',
        rivalMs: '7.64 ms',
        rivalLabel: 'Raylib v6.2 (131 fps)',
        gain: '1.89× faster',
        fletchPct: 53.0,
        rivalPct: 100,
      },
      {
        label: '50k bunnies (bulk)',
        sub: '200,000 verts/frame (454 fps)',
        fletchMs: '2.20 ms',
        rivalMs: '4.49 ms',
        rivalLabel: 'Raylib v6.2 (223 fps)',
        gain: '2.04× faster',
        fletchPct: 49.0,
        rivalPct: 100,
      },
    ],
  },
  {
    id: 'physics',
    label: 'Spatial & Physics',
    leftHead: 'workload (Apple M1, --release)',
    fletchHead: 'time',
    rivalHead: 'baseline',
    gainHead: 'result',
    rows: [
      {
        label: 'Bvh3D.raycast (2,000 rays)',
        sub: '2,304-tri torus, 2000/2000 hits',
        fletchMs: '3.37 ms',
        rivalMs: '75.87 ms',
        rivalLabel: 'brute force',
        gain: '22.50× faster',
        fletchPct: 4.4,
        rivalPct: 100,
      },
      {
        label: 'PhysicsWorld2D (512 × 100)',
        sub: 'SpatialGrid2D CSR, 3529/3529 parity',
        fletchMs: '2.90 ms',
        rivalMs: '26.85 ms',
        rivalLabel: 'O(N²)',
        gain: '9.26× faster',
        fletchPct: 10.8,
        rivalPct: 100,
      },
      {
        label: 'PhysicsWorld3D (256 × 100)',
        sub: 'SAP broadphase, 55,648/55,648 parity',
        fletchMs: '73.73 ms',
        rivalMs: '187.15 ms',
        rivalLabel: 'brute force',
        gain: '2.54× faster',
        fletchPct: 39.4,
        rivalPct: 100,
      },
      {
        label: 'PhysicsWorld3D GJK (128 × 100)',
        sub: 'Sphere/Box/Capsule/ConvexHull + floor',
        fletchMs: '30.41 ms',
        rivalLabel: '0.304 ms/step',
        gain: '17,960 contacts',
        fletchPct: 16.3,
      },
      {
        label: 'Ragdoll3D (8×10 humanoids)',
        sub: '80 limbs, 72 joints, 100 steps',
        fletchMs: '50.78 ms',
        rivalLabel: '0.508 ms/step',
        gain: '63.5 µs/rag',
        fletchPct: 27.5,
      },
      {
        label: 'Cloth3D XPBD (16×16 × 100)',
        sub: '256 particles, 1,378 constraints + mesh',
        fletchMs: '47.93 ms',
        rivalLabel: '0.479 ms/frame',
        gain: 'zero-alloc',
        fletchPct: 26.0,
      },
    ],
  },
  {
    id: 'world',
    label: 'World & AI',
    leftHead: 'workload (Apple M1, --release)',
    fletchHead: 'time',
    rivalHead: 'throughput',
    gainHead: 'metric',
    rows: [
      {
        label: 'NavMesh3D (32×32 × 200)',
        sub: '932 polys + obstacles, 200/200 reached',
        fletchMs: '4.77 ms',
        rivalLabel: 'A* + SSFA funnel',
        gain: '23.9 µs/query',
        fletchPct: 14.6,
      },
      {
        label: 'GridAStar (64×64 × 200)',
        sub: 'double-wall diagonal maze, binary heap',
        fletchMs: '32.66 ms',
        rivalLabel: 'indexed heap',
        gain: '0.163 ms/op',
        fletchPct: 100,
      },
      {
        label: 'FlowField2D (64×64 × 200)',
        sub: 'multi-goal BFS, 797,600 cells',
        fletchMs: '12.11 ms',
        rivalLabel: '2.7× vs A*',
        gain: '60.5 µs/build',
        fletchPct: 37.1,
      },
      {
        label: 'TerrainField.raycast (2k)',
        sub: '64×64 heightfield (8,192 tris), f64 DDA',
        fletchMs: '0.67 ms',
        rivalLabel: '2000/2000 hits',
        gain: '337 ns/ray',
        fletchPct: 2.1,
      },
      {
        label: 'solve_fabrik_3d (10k)',
        sub: '4-bone chain, 10,000/10,000 reached',
        fletchMs: '2.43 ms',
        rivalLabel: 'warm-started',
        gain: '243 ns/solve',
        fletchPct: 7.4,
      },
      {
        label: 'fletch.cull_boxes',
        sub: '10,000 AABBs × 100 passes',
        fletchMs: '6.97 ms',
        rivalLabel: '100% proved',
        gain: '0.070 ms/10k',
        fletchPct: 21.3,
      },
    ],
  },
  {
    id: 'audio',
    label: 'Audio & Wasm32',
    leftHead: 'workload / artifact',
    fletchHead: 'measured',
    rivalHead: 'baseline',
    gainHead: 'result',
    rows: [
      {
        label: 'Mixer 8×3D + QOA (48k)',
        sub: '48,128 stereo frames, zero-alloc',
        fletchMs: '1.97 ms',
        rivalMs: '1002.7 ms',
        rivalLabel: '1× realtime',
        gain: '508.5× RT',
        fletchPct: 4,
        rivalPct: 100,
      },
      {
        label: 'Mixer Reverb+Chorus+Clip',
        sub: '8-comb/4-AP + quadrature chorus',
        fletchMs: '4.02 ms',
        rivalMs: '1002.7 ms',
        rivalLabel: '1× realtime',
        gain: '249.3× RT',
        fletchPct: 8,
        rivalPct: 100,
      },
      {
        label: 'nebula_drift_web.wasm',
        sub: '--release --opt z ThinLTO, 0 imports',
        fletchMs: fmtKb(wasmSizes.nebula),
        rivalMs: '718 KB',
        rivalLabel: 'M18 baseline',
        gain: `${nebulaPctVsM18}% smaller`,
        fletchPct: Math.round((wasmSizes.nebula / 718244) * 1000) / 10,
        rivalPct: 100,
      },
      {
        label: 'fletch_web.wasm',
        sub: '--release --opt z ThinLTO, 0 imports',
        fletchMs: fmtKb(wasmSizes.m15),
        rivalLabel: 'WebGPU+GL2+2D',
        gain: '0 imports',
        fletchPct: Math.round((wasmSizes.m15 / 718244) * 1000) / 10,
      },
      {
        label: 'terra_bot_web.wasm',
        sub: '--release --opt z ThinLTO, 0 imports',
        fletchMs: fmtKb(wasmSizes.terra),
        rivalLabel: 'full 3D sandbox',
        gain: '0 imports',
        fletchPct: Math.round((wasmSizes.terra / 718244) * 1000) / 10,
      },
    ],
  },
];

export const PROVED_KERNELS: ProvedKernel[] = [
  { fn: 'fletch.Bvh3D.raycast', module: 'bvh.blood', proved: 36, category: 'World & Nav', note: 'iterative 64-slot traversal' },
  { fn: 'fletch.ParticleEmitter2D.update', module: 'particles.blood', proved: 9, category: 'Rendering & Anim', note: 'swap-remove update loop' },
  { fn: 'fletch.skin_mesh_into', module: 'anim.blood', proved: 30, category: 'Rendering & Anim', note: '4-bone LBS + cofactor normals' },
  { fn: 'fletch.blend_morph_targets_into', module: 'anim.blood', proved: 12, category: 'Rendering & Anim', note: 'zero-alloc morph blend' },
  { fn: 'fletch.cull_boxes', module: 'frustum.blood', proved: 5, category: 'Rendering & Anim', note: 'ZO [0,1] frustum cull' },
  { fn: 'fletch.GridAStar.find_path', module: 'tilemap.blood', proved: 36, category: 'World & Nav', note: 'indexed binary heap A*' },
  { fn: 'fletch.PhysicsWorld2D.step', module: 'physics2d.blood', proved: 3, category: 'Physics', note: 'outer 2D step loop' },
  { fn: 'fletch.PhysicsWorld2D.step_broadphase', module: 'physics2d.blood', proved: 13, category: 'Physics', note: 'CSR broadphase step' },
  { fn: 'fletch.physics2d_integrate', module: 'physics2d.blood', proved: 11, category: 'Physics', note: 'semi-implicit 2D integration' },
  { fn: 'fletch.physics2d_solve_and_correct', module: 'physics2d.blood', proved: 13, category: 'Physics', note: 'sequential impulse solver' },
  { fn: 'fletch.physics2d_narrowphase_brute', module: 'physics2d.blood', proved: 6, category: 'Physics', note: 'O(N²) fallback loop' },
  { fn: 'fletch.SpatialGrid2D.rebuild', module: 'spatial.blood', proved: 58, category: 'Cloth & Spatial', note: 'counting-sort CSR build' },
  { fn: 'fletch.SpatialGrid2D.query_pairs', module: 'spatial.blood', proved: 36, category: 'Cloth & Spatial', note: 'flat pair emission' },
  { fn: 'fletch.SpatialGrid2D.query_active_pairs', module: 'spatial.blood', proved: 40, category: 'Cloth & Spatial', note: 'active-body pair query' },
  { fn: 'fletch.SpatialGrid2D.query_aabb', module: 'spatial.blood', proved: 25, category: 'Cloth & Spatial', note: 'region box query' },
  { fn: 'fletch.SpatialGrid2D.query_radius', module: 'spatial.blood', proved: 25, category: 'Cloth & Spatial', note: 'radius circle query' },
  { fn: 'fletch.step_sprite_animators', module: 'sprite_anim.blood', proved: 5, category: 'Rendering & Anim', note: 'batch flipbook tick' },
  { fn: 'fletch.TransformGraph3D.update_world_transforms', module: 'scene.blood', proved: 27, category: 'Rendering & Anim', note: 'dirty-pruned hierarchy pass' },
  { fn: 'fletch.FlowField2D.build_from_goals', module: 'nav.blood', proved: 122, category: 'World & Nav', note: 'multi-goal BFS + gradients' },
  { fn: 'fletch.step_flock_2d', module: 'nav.blood', proved: 22, category: 'World & Nav', note: 'spatial boids steering' },
  { fn: 'fletch.physics2d_solve_joints', module: 'physics2d.blood', proved: 17, category: 'Physics', note: 'distance & spring joints' },
  { fn: 'fletch.terrain_build_grid_into', module: 'terrain.blood', proved: 70, category: 'World & Nav', note: 'chunk mesh builder' },
  { fn: 'fletch.cull_terrain_chunks', module: 'terrain.blood', proved: 5, category: 'World & Nav', note: 'frustum chunk culling' },
  { fn: 'fletch.solve_fabrik_3d', module: 'ik.blood', proved: 67, category: 'Rendering & Anim', note: 'pole-stabilized FABRIK IK' },
  { fn: 'fletch.trail2d_build_mesh_into', module: 'trails.blood', proved: 66, category: 'Rendering & Anim', note: 'tapered 2D strip builder' },
  { fn: 'fletch.ribbon3d_build_mesh_into', module: 'trails.blood', proved: 50, category: 'Rendering & Anim', note: 'camera-facing 3D ribbon' },
  { fn: 'fletch.terrain_collide_capsule_cells', module: 'terrain.blood', proved: 43, category: 'World & Nav', note: 'direct heightfield capsule' },
  { fn: 'fletch.gen_prop_scatter', module: 'terrain.blood', proved: 8, category: 'World & Nav', note: 'slope/spacing prop scatter' },
  { fn: 'fletch.decal_build_terrain_mesh_into', module: 'decal.blood', proved: 76, category: 'World & Nav', note: 'terrain-conforming decals' },
  { fn: 'fletch.physics3d_integrate', module: 'physics3d.blood', proved: 35, category: 'Physics', note: '3D rigid-body integration' },
  { fn: 'fletch.physics3d_sap_pairs', module: 'physics3d.blood', proved: 43, category: 'Physics', note: 'sweep-and-prune broadphase' },
  { fn: 'fletch.physics3d_solve_contacts', module: 'physics3d.blood', proved: 72, category: 'Physics', note: 'accumulated impulse solver' },
  { fn: 'fletch.physics3d_solve_joints', module: 'physics3d.blood', proved: 10, category: 'Physics', note: 'coupled 3D constraint loop' },
  { fn: 'fletch.solve_single_joint_vel', module: 'physics3d.blood', proved: 28, category: 'Physics', note: 'velocity constraint kernel' },
  { fn: 'fletch.project_single_joint_pos', module: 'physics3d.blood', proved: 18, category: 'Physics', note: 'position projection kernel' },
  { fn: 'fletch.blend_skeleton_poses_into', module: 'anim.blood', proved: 17, category: 'Rendering & Anim', note: 'masked slerp pose blend' },
  { fn: 'fletch.lod_accumulate_quadrics', module: 'lod.blood', proved: 19, category: 'Rendering & Anim', note: 'Garland-Heckbert QEM sum' },
  { fn: 'fletch.nav3d_compute_poly_bounds', module: 'nav3d.blood', proved: 11, category: 'World & Nav', note: 'NavPoly3D AABBs & centers' },
  { fn: 'fletch.cloth_xpbd_predict', module: 'cloth.blood', proved: 10, category: 'Cloth & Spatial', note: 'XPBD Euler prediction' },
  { fn: 'fletch.cloth_xpbd_solve_constraints', module: 'cloth.blood', proved: 5, category: 'Cloth & Spatial', note: 'XPBD Gauss-Seidel solve' },
  { fn: 'fletch.cloth_solve_one_constraint', module: 'cloth.blood', proved: 6, category: 'Cloth & Spatial', note: 'XPBD inner constraint kernel' },
  { fn: 'fletch.gjk3d_support_index', module: 'gjk3d.blood', proved: 3, category: 'Physics', note: 'convex hull support vertex' },
  { fn: 'fletch.convex_hull_world_aabb', module: 'gjk3d.blood', proved: 5, category: 'Physics', note: 'oriented hull world AABB' },
];

export const BACKEND_TARGETS: BackendTarget[] = [
  {
    pkg: 'pkg/fletch',
    platform: 'Headless Software',
    gpu: 'Pure-Blood RGBA8 + ZO depth + 2×2 MSAA',
    audio: 'Headless.Audio mixer',
    input: 'InputReplay / synthetic',
    parity: 'Reference + CPU WGSL',
    ci: 'macOS · Linux · Win',
  },
  {
    pkg: 'pkg/fletch_mac',
    platform: 'macOS arm64',
    gpu: 'Metal (AppKit / CAMetalLayer)',
    audio: 'CoreAudio AudioQueue',
    input: 'NSEvent + GameController',
    parity: '400B PBR · Shadows · IBL · PostFX · MSL',
    ci: 'macos-15 + ASan',
  },
  {
    pkg: 'pkg/fletch_ios',
    platform: 'iOS arm64 / Sim',
    gpu: 'Metal (UIKit / CAMetalLayer)',
    audio: 'CoreAudio AudioQueue',
    input: 'UITouch (10) + GCController',
    parity: '400B PBR · Shadows · IBL · PostFX · MSL',
    ci: 'staticlib + ASan',
  },
  {
    pkg: 'pkg/fletch_linux',
    platform: 'Linux x64',
    gpu: 'Vulkan 1.0 + shaderc (Wayland/X11)',
    audio: 'PulseAudio / ALSA thread',
    input: 'xdg-shell / X11 + evdev',
    parity: '400B PBR · Shadows · IBL · PostFX · GLSL',
    ci: 'Lavapipe + Weston ASan',
  },
  {
    pkg: 'pkg/fletch_android',
    platform: 'Android arm64',
    gpu: 'Vulkan 1.0/1.1 + shaderc (NDK)',
    audio: 'AAudio ring callback',
    input: 'AMotionEvent + AKeyEvent',
    parity: '400B PBR · Shadows · IBL · PostFX · GLSL',
    ci: 'NDK C23 + Lavapipe ASan',
  },
  {
    pkg: 'pkg/fletch_win',
    platform: 'Windows x64',
    gpu: 'Direct3D 11 (WARP fallback)',
    audio: 'WASAPI event buffer',
    input: 'Win32 + XInput',
    parity: '400B PBR · Shadows · IBL · PostFX · HLSL',
    ci: 'windows-2022 WARP',
  },
  {
    pkg: 'pkg/fletch_web',
    platform: 'Wasm32 (0 imports)',
    gpu: 'WebGPU · WebGL2 · Canvas2D',
    audio: 'WebAudio AudioWorklet',
    input: 'DOM Keyboard/Mouse/Touch/Pad',
    parity: '400B PBR · Shadows · IBL · PostFX',
    ci: 'ThinLTO + verify.mjs (Chrome 159 manual)',
  },
];

export const WASM_DEMOS: WasmDemo[] = [
  {
    id: 'terra',
    tabLabel: `Terra Bot (${fmtKb(wasmSizes.terra)})`,
    title: 'Terra Bot — 3D Sandbox',
    sizeLabel: fmtKb(wasmSizes.terra),
    bytes: fmtBytes(wasmSizes.terra),
    summary: 'Heightfield terrain, 4-leg two-bone IK gait, FABRIK arm, FlowField boids, 3D rigid bodies + tow spring & coupling rod joints, instanced boulders/pines, decals, and 512×512 PCF shadows — compiled straight to zero-import Wasm32.',
    controls: 'WASD move · Q/E turn · C camera · H shadows · R reset',
    poster: '/posters/terra-bot.png',
    wasm: '/wasm/terra_bot_web.wasm',
    source: 'examples/terra_bot_web/',
  },
  {
    id: 'nebula',
    tabLabel: `Nebula Drift (${fmtKb(wasmSizes.nebula)})`,
    title: 'Nebula Drift — Canyon Flyer',
    sizeLabel: fmtKb(wasmSizes.nebula),
    bytes: fmtBytes(wasmSizes.nebula),
    summary: 'Pure-Blood canyon runner sharing one simulation core across Metal, Vulkan, D3D11, and zero-import Wasm32. Features GPU offscreen PIP radar, procedural Perlin textures, brass PBR rings, and live stereo DSP audio.',
    controls: 'WASD/Arrows steer · Space boost · C camera · F DSP filter',
    poster: '/posters/nebula-drift.png',
    wasm: '/wasm/nebula_drift_web.wasm',
    source: 'examples/nebula_drift_web/',
  },
  {
    id: 'm15',
    tabLabel: `M15 Modern GPU (${fmtKb(wasmSizes.m15)})`,
    title: 'M15 Modern GPU Feature Test',
    sizeLabel: fmtKb(wasmSizes.m15),
    bytes: fmtBytes(wasmSizes.m15),
    summary: 'Compact hardware-parity scene driving 3×3 PCF directional shadows, skybox hemisphere/reflection IBL, 80B GPU instancing, PBR material maps, offscreen RenderTexture2D passes, blend/scissor modes, and WGSL post-FX.',
    controls: 'Auto-orbiting showcase · switch WebGPU / WebGL2 host',
    poster: '/posters/m15-modern.png',
    wasm: '/wasm/fletch_web.wasm',
    source: 'pkg/fletch_web/',
  },
];

export const DOCS_NAV: DocNavEntry[] = [
  { slug: '', title: 'Getting Started', section: 'Start', order: 1, shortDesc: 'Install Blood 0.0.22, run tests, render your first headless frame and native window.' },
  { slug: 'architecture', title: 'Architecture & Effects', section: 'Start', order: 2, shortDesc: 'caps: [] core boundary, service/layer/provide, generational handles, and 400B PBR ABI.' },
  { slug: 'rendering', title: 'Rendering & Shaders', section: 'Core Engine', order: 3, shortDesc: '2D batcher, 3D PBR, shadows, IBL, WGSL transpilation, PostFX, models, LOD, UI, and fonts.' },
  { slug: 'simulation', title: 'Simulation & Physics', section: 'Core Engine', order: 4, shortDesc: 'FixedStepLoop, PhysicsWorld2D/3D (GJK+EPA hulls/capsules), Ragdoll3D, Cloth3D & IK.' },
  { slug: 'world-ai', title: 'World, Terrain & AI', section: 'Core Engine', order: 5, shortDesc: 'TerrainField DDA, decals, prop scatter, TileMap2D, GridAStar, FlowField2D, NavMesh3D & Bvh3D.' },
  { slug: 'audio-input', title: 'Audio, Input & Replays', section: 'Core Engine', order: 6, shortDesc: 'WAV/QOA/FLAC/Ogg/MP3 codecs, 3D spatial audio, zero-alloc DSP, gestures, and FRPL replays.' },
  { slug: 'backends', title: 'Backends & Wasm32', section: 'Platform & Proof', order: 7, shortDesc: '7 hardware targets, GpuPassCanvas, AudioWorklet, and zero-import Wasm32 ThinLTO builds.' },
  { slug: 'verification', title: 'Verification & Benchmarks', section: 'Platform & Proof', order: 8, shortDesc: '43/43 proved kernels, 52 std.Tape properties, 8/8 ASan suites, and full M45 benchmarks.' },
];
