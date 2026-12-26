import wasmSizes from './wasm-sizes.json';

export interface BenchRow {
  label: string;
  sub: string;
  fletchVal: string;
  baselineVal: string;
  gain: string;
  barPct: number;
}

export interface BenchTab {
  id: string;
  label: string;
  headlineStamp: string;
  headlineCopy: string;
  leftHead: string;
  fletchHead: string;
  baselineHead: string;
  rows: BenchRow[];
}

export interface ProvedKernel {
  fn: string;
  module: string;
  proved: number;
  category: 'Physics' | 'Rendering & Anim' | 'World & Nav' | 'Cloth & Spatial';
  note: string;
}

export interface AbiField {
  name: string;
  type: string;
  offset: string;
  bytes: number;
  tone: 'mat' | 'cam' | 'pbr' | 'light' | 'geo' | 'col';
  note: string;
}

export interface AbiStruct {
  id: string;
  label: string;
  size: number;
  bindings: string;
  ruler: string[];
  fields: AbiField[];
}

export interface BackendTarget {
  pkg: string;
  platform: string;
  gpu: string;
  audio: string;
  input: string;
  ci: string;
}

export interface WasmDemo {
  id: 'terra' | 'nebula' | 'gpu';
  tabLabel: string;
  title: string;
  sizeLabel: string;
  bytes: string;
  summary: string;
  controls: string;
  poster: string;
  wasm: string;
  source: string;
  snippet: string[];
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
const nebulaPctVsBaseline = Math.abs(Math.round(((wasmSizes.nebula - 718244) / 718244) * 1000) / 10);

export const WASM_METRICS = {
  m15Bytes: wasmSizes.m15,
  nebulaBytes: wasmSizes.nebula,
  terraBytes: wasmSizes.terra,
  m15Kb: fmtKb(wasmSizes.m15),
  nebulaKb: fmtKb(wasmSizes.nebula),
  terraKb: fmtKb(wasmSizes.terra),
  nebulaPctVsBaseline: `${nebulaPctVsBaseline}%`,
  clangMajor: wasmSizes.clangMajor,
  lldMajor: wasmSizes.lldMajor,
} as const;

export const SITE_META = {
  name: 'Fletch',
  version: 'v0.1.0-beta.3',
  bloodVersion: '0.0.22',
  repoUrl: 'https://github.com/jonathanperis/fletch',
  releasesUrl: 'https://github.com/jonathanperis/fletch/releases',
  siteUrl: 'https://jonathanperis.dev/fletch/',
  authorName: 'Jonathan Peris',
  authorUrl: 'https://jonathanperis.dev/',
  authorGithub: 'https://github.com/jonathanperis',
  bmcUrl: 'https://buymeacoffee.com/jonathanperis',
  pixKey: '19362f78-50ac-49fc-ad02-a67527d15e5a',
  testCount: 281,
  propertyCount: 63,
  proofCount: 59,
  workloadCount: 44,
  sectionCount: 40,
} as const;

export const BENCH_TABS: BenchTab[] = [
  {
    id: 'metal',
    label: 'Metal 2D/3D',
    headlineStamp: '1.70×',
    headlineCopy: 'faster than Raylib v6.2 at 250,000 bunnies (1M verts/frame) on Apple M1 Metal — plus 307.2k-tri retained GpuMeshId scenes at 850 fps.',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'raylib / stream',
    rows: [
      {
        label: '250k bunnies (bulk)',
        sub: '1M verts/frame · 100 fps',
        fletchVal: '9.93 ms',
        baselineVal: '16.86 ms',
        gain: '1.70× faster',
        barPct: 58.9,
      },
      {
        label: '250k bunnies (per_quad)',
        sub: '3-slot warmed Metal ring',
        fletchVal: '10.70 ms',
        baselineVal: '16.86 ms',
        gain: '1.58× faster',
        barPct: 63.5,
      },
      {
        label: '100k bunnies (bulk)',
        sub: '400k verts/frame · 247 fps',
        fletchVal: '4.05 ms',
        baselineVal: '7.64 ms',
        gain: '1.89× faster',
        barPct: 53.0,
      },
      {
        label: '50k bunnies (bulk)',
        sub: '200k verts/frame · 454 fps',
        fletchVal: '2.20 ms',
        baselineVal: '4.49 ms',
        gain: '2.04× faster',
        barPct: 49.0,
      },
      {
        label: '307.2k tris (GpuMeshId)',
        sub: '256k static + 51.2k shadow · 850 fps',
        fletchVal: '1.18 ms',
        baselineVal: '1.37 ms',
        gain: '1.16× faster',
        barPct: 86.0,
      },
    ],
  },
  {
    id: 'collision',
    label: 'Collision',
    headlineStamp: '28.02×',
    headlineCopy: 'faster CollisionWorld2D BVH tracing with exact 902/902 parity — plus 58× faster GJK-Raycast swept hulls and a unified 64-body Source-inspired 3D world under 1 ms/frame.',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'brute / step',
    rows: [
      {
        label: 'CollisionWorld2D (2,000 rays)',
        sub: '256 static incl. Chain2D/TileGrid · 902/902',
        fletchVal: '1.20 ms',
        baselineVal: '33.65 ms',
        gain: '28.02× faster',
        barPct: 3.6,
      },
      {
        label: 'CollisionWorld3D (2,000 rays)',
        sub: '256 rotated static + 32 dyn · 655/655',
        fletchVal: '1.97 ms',
        baselineVal: '21.88 ms',
        gain: '11.10× faster',
        barPct: 9.0,
      },
      {
        label: 'GJK-Raycast (500 capsule hulls)',
        sub: 'exact f64 van den Bergen cast · 372 hits',
        fletchVal: '3.04 ms',
        baselineVal: '176.75 ms',
        gain: '58.08× faster',
        barPct: 1.7,
      },
      {
        label: 'Bvh3D.raycast (2,000 rays)',
        sub: '2,304-tri torus · 2,000/2,000 hits',
        fletchVal: '3.37 ms',
        baselineVal: '75.87 ms',
        gain: '22.50× faster',
        barPct: 4.4,
      },
      {
        label: 'TerrainField.raycast (2,000)',
        sub: '64×64 (8,192 tris) · f64 DDA',
        fletchVal: '0.67 ms',
        baselineVal: '75.87 ms',
        gain: '337 ns/ray',
        barPct: 0.9,
      },
      {
        label: 'Unified 3D World (64 × 100)',
        sub: 'bodies + joints + mover + cloth + decals',
        fletchVal: '97.84 ms',
        baselineVal: '0.978 ms/fr',
        gain: '16.3k contacts',
        barPct: 55.4,
      },
    ],
  },
  {
    id: 'physics',
    label: 'Physics',
    headlineStamp: '9.26×',
    headlineCopy: 'faster 2D CSR broadphase and bit-for-bit 3D SAP contact parity — plus 1.300 ms/step on a staggered 128-body GJK+EPA pile with 31,784 warmed contacts.',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'baseline',
    rows: [
      {
        label: 'PhysicsWorld2D (512 × 100)',
        sub: 'CSR SpatialGrid2D · 3,529/3,529 parity',
        fletchVal: '2.90 ms',
        baselineVal: '26.85 ms',
        gain: '9.26× faster',
        barPct: 10.8,
      },
      {
        label: 'PhysicsWorld3D (256 × 100)',
        sub: 'SAP broadphase · 55,648/55,648 parity',
        fletchVal: '73.12 ms',
        baselineVal: '141.06 ms',
        gain: '1.93× faster',
        barPct: 51.8,
      },
      {
        label: 'PhysicsWorld3D GJK (128 × 100)',
        sub: 'staggered pile · 31,784 warmed contacts',
        fletchVal: '129.95 ms',
        baselineVal: '1.300 ms/step',
        gain: 'zero-alloc',
        barPct: 92.1,
      },
      {
        label: 'Cloth3D XPBD (16×16 × 100)',
        sub: '256 particles, 1,378 constraints + mesh',
        fletchVal: '47.93 ms',
        baselineVal: '0.479 ms/frame',
        gain: 'zero-alloc',
        barPct: 34.0,
      },
      {
        label: 'Ragdoll3D (8×10 humanoids)',
        sub: '80 limbs, 72 joints × 100 steps',
        fletchVal: '50.78 ms',
        baselineVal: '0.508 ms/step',
        gain: '63.5 µs/rag',
        barPct: 36.0,
      },
    ],
  },
  {
    id: 'world',
    label: 'World & AI',
    headlineStamp: '23.9 µs',
    headlineCopy: 'per NavMesh3D funnel path query across 932 rolling polygons with obstacles — plus 60.5 µs FlowField2D rebuilds and 0.070 ms 10k-box frustum culling.',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'baseline',
    rows: [
      {
        label: 'NavMesh3D (32×32 × 200)',
        sub: '932 polys + walls · 200/200 reached',
        fletchVal: '4.77 ms',
        baselineVal: '32.66 ms',
        gain: '23.9 µs/query',
        barPct: 14.6,
      },
      {
        label: 'FlowField2D (64×64 × 200)',
        sub: 'multi-goal BFS · 797,600 cells',
        fletchVal: '12.11 ms',
        baselineVal: '32.66 ms',
        gain: '2.70× vs A*',
        barPct: 37.1,
      },
      {
        label: 'step_flock_2d (512 × 100)',
        sub: 'SpatialGrid2D + FlowField2D boids',
        fletchVal: '18.79 ms',
        baselineVal: '32.66 ms',
        gain: '187.9 µs/tick',
        barPct: 57.5,
      },
      {
        label: 'fletch.cull_boxes (10k × 100)',
        sub: 'ZO [0,1] frustum planes · 5/0 proved',
        fletchVal: '6.97 ms',
        baselineVal: '32.66 ms',
        gain: '0.070 ms/10k',
        barPct: 21.3,
      },
    ],
  },
  {
    id: 'audio',
    label: 'Audio',
    headlineStamp: '508.5×',
    headlineCopy: 'realtime mixing for 8 spatial 3D voices + QOA streaming — and 249.3× realtime with 8-comb reverb, chorus, and soft-clipper armed.',
    leftHead: 'workload (48,128 stereo frames)',
    fletchHead: 'render',
    baselineHead: '1× realtime',
    rows: [
      {
        label: 'Mixer 8×3D + QOA stream',
        sub: 'equal-power pan, Doppler, occlusion LPF',
        fletchVal: '1.97 ms',
        baselineVal: '1002.7 ms',
        gain: '508.5× RT',
        barPct: 6.0,
      },
      {
        label: 'Reverb + Chorus + SoftClip',
        sub: '8-comb/4-AP + quadrature chorus + Padé',
        fletchVal: '4.02 ms',
        baselineVal: '1002.7 ms',
        gain: '249.3× RT',
        barPct: 12.0,
      },
      {
        label: 'InputReplay.to_bytes (1k)',
        sub: '44,020 B little-endian "FRPL" v1',
        fletchVal: '0.012 ms',
        baselineVal: '16.67 ms',
        gain: '83k frames/ms',
        barPct: 3.0,
      },
    ],
  },
  {
    id: 'wasm',
    label: 'Wasm32',
    headlineStamp: WASM_METRICS.nebulaPctVsBaseline,
    headlineCopy: 'smaller Nebula Drift binary via lazy shader emission & ThinLTO — all three browser modules link with zero JS host imports.',
    leftHead: 'artifact (--release --opt z, thinlto)',
    fletchHead: 'raw size',
    baselineHead: 'unoptimized',
    rows: [
      {
        label: 'nebula_drift_web.wasm',
        sub: 'playable 3D canyon flyer · 0 imports',
        fletchVal: WASM_METRICS.nebulaKb,
        baselineVal: '718 KB',
        gain: `−${WASM_METRICS.nebulaPctVsBaseline}`,
        barPct: Math.round((wasmSizes.nebula / 718244) * 1000) / 10,
      },
      {
        label: 'fletch_web.wasm',
        sub: 'WebGPU + WebGL2 + 2D + PostFX · 0 imports',
        fletchVal: WASM_METRICS.m15Kb,
        baselineVal: '718 KB',
        gain: '0 imports',
        barPct: Math.round((wasmSizes.m15 / 718244) * 1000) / 10,
      },
      {
        label: 'terra_bot_web.wasm',
        sub: 'full 3D sandbox + GJK/EPA · 0 imports',
        fletchVal: WASM_METRICS.terraKb,
        baselineVal: '718 KB',
        gain: '0 imports',
        barPct: Math.round((wasmSizes.terra / 718244) * 1000) / 10,
      },
    ],
  },
];

export const ABI_STRUCTS: AbiStruct[] = [
  {
    id: 'uniforms3d',
    label: 'Uniforms3D · 400 B',
    size: 400,
    bindings: 'Metal [[buffer(1)]] · Vulkan binding 0 · D3D11 b0 · WebGPU @group(0) @binding(0) (512B dyn stride)',
    ruler: ['0x000', '0x060', '0x090', '0x110', '0x190'],
    fields: [
      { name: 'mvp[16]', type: 'mat4x4<f32>', offset: '0x000', bytes: 64, tone: 'mat', note: 'column-major ZO [0,1] clip transform' },
      { name: 'camera_pos', type: 'vec4<f32>', offset: '0x040', bytes: 16, tone: 'cam', note: 'xyz world eye · w packs PBR texture flags' },
      { name: 'ambient', type: 'vec4<f32>', offset: '0x050', bytes: 16, tone: 'cam', note: 'rgb ambient tint · w intensity' },
      { name: 'mat_albedo', type: 'vec4<f32>', offset: '0x060', bytes: 16, tone: 'pbr', note: 'linear RGBA base color factor' },
      { name: 'mat_pbr', type: 'vec4<f32>', offset: '0x070', bytes: 16, tone: 'pbr', note: 'metallic, roughness, normal_scale, occlusion' },
      { name: 'mat_emissive', type: 'vec4<f32>', offset: '0x080', bytes: 16, tone: 'pbr', note: 'rgb emissive · w packs alpha/flags' },
      { name: 'l0', type: '4 × vec4<f32>', offset: '0x090', bytes: 64, tone: 'light', note: 'light 0: Dir / Point / Spot + range + cone' },
      { name: 'l1', type: '4 × vec4<f32>', offset: '0x0D0', bytes: 64, tone: 'light', note: 'light 1: Dir / Point / Spot + range + cone' },
      { name: 'l2', type: '4 × vec4<f32>', offset: '0x110', bytes: 64, tone: 'light', note: 'light 2: Dir / Point / Spot + range + cone' },
      { name: 'l3', type: '4 × vec4<f32>', offset: '0x150', bytes: 64, tone: 'light', note: 'light 3: Dir / Point / Spot · cone[2] occl' },
    ],
  },
  {
    id: 'vertex3d',
    label: 'Vertex3D · 36 B',
    size: 36,
    bindings: 'Metal [[buffer(0)]] · Vulkan loc 0..3 · D3D11 IA slot 0 · WebGPU vertex attr 0..3',
    ruler: ['0x00', '0x0C', '0x18', '0x20', '0x24'],
    fields: [
      { name: 'pos', type: 'vec3<f32>', offset: '0x00', bytes: 12, tone: 'geo', note: 'local/world XYZ position' },
      { name: 'normal', type: 'vec3<f32>', offset: '0x0C', bytes: 12, tone: 'mat', note: 'unit outward surface normal' },
      { name: 'uv', type: 'vec2<f32>', offset: '0x18', bytes: 8, tone: 'pbr', note: 'primary texture coordinates' },
      { name: 'color', type: 'u32 (RGBA8)', offset: '0x20', bytes: 4, tone: 'col', note: 'packed little-endian vertex tint' },
    ],
  },
  {
    id: 'instance3d',
    label: 'Instance3D · 80 B',
    size: 80,
    bindings: 'Metal MTLBuffer · Vulkan SSBO · D3D11 StructuredBuffer · WebGPU stepMode:"instance" · WebGL2 divisor',
    ruler: ['0x00', '0x10', '0x20', '0x30', '0x50'],
    fields: [
      { name: 'model_x', type: 'vec4<f32>', offset: '0x00', bytes: 16, tone: 'mat', note: 'column 0 of instance model matrix' },
      { name: 'model_y', type: 'vec4<f32>', offset: '0x10', bytes: 16, tone: 'mat', note: 'column 1 of instance model matrix' },
      { name: 'model_z', type: 'vec4<f32>', offset: '0x20', bytes: 16, tone: 'mat', note: 'column 2 of instance model matrix' },
      { name: 'model_w', type: 'vec4<f32>', offset: '0x30', bytes: 16, tone: 'cam', note: 'column 3 (translation + w=1)' },
      { name: 'tint', type: 'vec4<f32>', offset: '0x40', bytes: 16, tone: 'col', note: 'normalized per-instance RGBA multiplier' },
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
  { fn: 'fletch.gjk3d_support_index', module: 'gjk3d.blood', proved: 4, category: 'Physics', note: 'convex hull support vertex' },
  { fn: 'fletch.convex_hull_world_aabb', module: 'gjk3d.blood', proved: 11, category: 'Physics', note: 'build-time + query_aabb hull AABB' },
  { fn: 'fletch.epa_find_closest_face', module: 'gjk3d.blood', proved: 5, category: 'Physics', note: 'EPA min-distance face scan' },
  { fn: 'fletch.epa_vis_has_edge', module: 'gjk3d.blood', proved: 3, category: 'Physics', note: 'EPA horizon edge lookup' },
  { fn: 'fletch.collision3d_bvh_ray_candidates', module: 'collision3d.blood', proved: 16, category: 'Cloth & Spatial', note: 'static BVH ray candidate scan' },
  { fn: 'fletch.collision3d_bvh_aabb_candidates', module: 'collision3d.blood', proved: 16, category: 'Cloth & Spatial', note: 'static BVH AABB candidate scan' },
  { fn: 'fletch.collision3d_sap_pair_candidates', module: 'collision3d.blood', proved: 9, category: 'Cloth & Spatial', note: 'dynamic SAP overlap pair scan' },
  { fn: 'fletch.collision2d_bvh_ray_candidates', module: 'collision2d.blood', proved: 16, category: 'Cloth & Spatial', note: '2D static BVH ray candidate scan' },
  { fn: 'fletch.collision2d_bvh_aabb_candidates', module: 'collision2d.blood', proved: 16, category: 'Cloth & Spatial', note: '2D static BVH AABB candidate scan' },
  { fn: 'fletch.collision2d_sap_pair_candidates', module: 'collision2d.blood', proved: 9, category: 'Cloth & Spatial', note: '2D dynamic SAP overlap pair scan' },
  { fn: 'fletch.world3d_count_body_contacts', module: 'world_synergy.blood', proved: 15, category: 'Physics', note: 'body-body + body-world contact count' },
  { fn: 'fletch.validate_gpu_mesh_indices', module: 'render3d.blood', proved: 3, category: 'Rendering & Anim', note: 'retained GpuMeshId index bounds' },
  { fn: 'fletch.agx_tonemap_buffer', module: 'postfx.blood', proved: 18, category: 'Rendering & Anim', note: 'linear HDR AgX tonemap kernel' },
  { fn: 'fletch.eval_pbr_ggx_fog_batch', module: 'render3d.blood', proved: 12, category: 'Rendering & Anim', note: 'GGX + clearcoat + SSS + fog batch' },
  { fn: 'fletch.ui_compute_virtual_row_rects', module: 'ui_studio.blood', proved: 5, category: 'Rendering & Anim', note: 'virtualized Studio list row rects' },
  { fn: 'fletch.meshopt_reconstruct_vertex_plane', module: 'meshopt.blood', proved: 8, category: 'Rendering & Anim', note: 'EXT_meshopt vertex plane decode' },
  { fn: 'fletch.srgb_rgba8_to_linear_batch', module: 'textures.blood', proved: 18, category: 'Rendering & Anim', note: 'sRGB-to-linear batch decode' },
  { fn: 'fletch.audio_apply_bus_gain_ramp_stereo', module: 'audio.blood', proved: 9, category: 'Rendering & Anim', note: 'stereo bus gain ramp kernel' },
];

export const PROOF_SAMPLE = {
  fn: 'fletch.physics3d_sap_pairs',
  file: 'pkg/fletch/physics3d.blood:1115',
  output: `$ blood profile fletch.physics3d_sap_pairs --prove
43 proved, 0 checked (100.0% loop-proved)

# CI strict gate across ubuntu-24.04 · macos-15 · windows-2022:
grep -Eq '(^|[^0-9])0 checked([^0-9]|$)'   # 59 / 59 kernels pass`,
} as const;

export const BACKEND_TARGETS: BackendTarget[] = [
  {
    pkg: 'pkg/fletch',
    platform: 'Headless Software',
    gpu: 'Pure-Blood RGBA8 + ZO depth + 2×2 MSAA',
    audio: 'Headless.Audio',
    input: 'InputReplay / synthetic',
    ci: 'linux · mac · win',
  },
  {
    pkg: 'pkg/fletch_mac',
    platform: 'macOS arm64',
    gpu: 'Metal (AppKit / CAMetalLayer)',
    audio: 'CoreAudio AudioQueue',
    input: 'NSEvent + GameController',
    ci: 'macos-15 + ASan',
  },
  {
    pkg: 'pkg/fletch_ios',
    platform: 'iOS arm64 / Sim',
    gpu: 'Metal (UIKit / CAMetalLayer)',
    audio: 'CoreAudio AudioQueue',
    input: 'UITouch (10) + GCController',
    ci: 'staticlib + ASan',
  },
  {
    pkg: 'pkg/fletch_linux',
    platform: 'Linux x64',
    gpu: 'Vulkan 1.0 + shaderc (Wayland/X11)',
    audio: 'PulseAudio / ALSA',
    input: 'xdg-shell / X11 + evdev',
    ci: 'Lavapipe + Weston',
  },
  {
    pkg: 'pkg/fletch_android',
    platform: 'Android arm64',
    gpu: 'Vulkan 1.0/1.1 + shaderc (NDK)',
    audio: 'AAudio ring',
    input: 'AMotionEvent + AKeyEvent',
    ci: 'NDK C23 + Lavapipe',
  },
  {
    pkg: 'pkg/fletch_win',
    platform: 'Windows x64',
    gpu: 'Direct3D 11 (WARP fallback)',
    audio: 'WASAPI event',
    input: 'Win32 + XInput',
    ci: 'windows-2022',
  },
  {
    pkg: 'pkg/fletch_web',
    platform: 'Wasm32 (0 imports)',
    gpu: 'WebGPU · WebGL2 · Canvas2D',
    audio: 'AudioWorklet',
    input: 'DOM / Touch / Gamepad',
    ci: 'ThinLTO + verify.mjs',
  },
];

export const WASM_DEMOS: WasmDemo[] = [
  {
    id: 'terra',
    tabLabel: `Terra Bot (${WASM_METRICS.terraKb})`,
    title: 'Terra Bot — 3D Sandbox',
    sizeLabel: WASM_METRICS.terraKb,
    bytes: fmtBytes(wasmSizes.terra),
    summary: 'Heightfield terrain, 4-leg two-bone IK gait, FABRIK arm, FlowField boids, 3D rigid bodies + tow spring & coupling rod joints, instanced boulders/pines, decals, and 512×512 PCF shadows — zero-import Wasm32.',
    controls: 'WASD move · Q/E turn · C camera · H shadows · R reset',
    poster: '/posters/terra-bot.png',
    wasm: '/wasm/terra_bot_web.wasm',
    source: 'examples/terra_bot_web/',
    snippet: [
      '// examples/terra_bot_web — pure Blood, 0 JS imports',
      'pub fn step_and_draw(game: mut TerraGame, dt: f32)',
      '    needs { fletch.Draw, fletch.Draw3D, fletch.Collision3D } {',
      '    terra_core.step_fixed(game, dt)',
      '    fletch.begin_shadow_pass(game.sun, game.shadow_rt)',
      '    terra_core.draw_casters(game)',
      '    fletch.end_shadow_pass()',
      '    fletch.begin_mode_3d(game.camera)',
      '    terra_core.draw_terrain_ik_and_boids(game)',
      '    fletch.end_mode_3d()',
      '}',
    ],
  },
  {
    id: 'nebula',
    tabLabel: `Nebula Drift (${WASM_METRICS.nebulaKb})`,
    title: 'Nebula Drift — Canyon Flyer',
    sizeLabel: WASM_METRICS.nebulaKb,
    bytes: fmtBytes(wasmSizes.nebula),
    summary: 'Pure-Blood canyon runner sharing one simulation core across Metal, Vulkan, D3D11, and zero-import Wasm32. Offscreen GPU PIP radar, procedural Perlin textures, brass PBR rings, and live stereo DSP audio.',
    controls: 'WASD/Arrows steer · Space boost · C camera · F DSP filter',
    poster: '/posters/nebula-drift.png',
    wasm: '/wasm/nebula_drift_web.wasm',
    source: 'examples/nebula_drift_web/',
    snippet: [
      '// examples/nebula_drift_web — shared core across 7 targets',
      'pub fn render_frame(sim: view NebulaSim)',
      '    needs { fletch.Draw, fletch.Draw3D, fletch.Audio } {',
      '    fletch.begin_texture_mode(sim.radar_rt)',
      '    nebula_core.draw_radar_pip(sim)',
      '    fletch.end_texture_mode()',
      '    fletch.begin_mode_3d(sim.chase_cam)',
      '    nebula_core.draw_canyon_and_rings(sim)',
      '    fletch.end_mode_3d()',
      '    fletch.draw_texture_pro(sim.radar_rt, hud_src, hud_dst)',
      '}',
    ],
  },
  {
    id: 'gpu',
    tabLabel: `Modern GPU (${WASM_METRICS.m15Kb})`,
    title: 'Modern GPU — PBR, Shadows & PostFX',
    sizeLabel: WASM_METRICS.m15Kb,
    bytes: fmtBytes(wasmSizes.m15),
    summary: 'Compact hardware-parity scene driving 3×3 PCF directional shadows, skybox hemisphere/reflection IBL, 80B GPU instancing, PBR material maps, offscreen RenderTexture2D passes, blend/scissor modes, and WGSL post-FX.',
    controls: 'Auto-orbiting showcase · switch WebGPU / WebGL2 host',
    poster: '/posters/gpu-showcase.png',
    wasm: '/wasm/fletch_web.wasm',
    source: 'examples/fletch_web_demo/',
    snippet: [
      '// examples/fletch_web_demo — universal 400B PBR ABI',
      'provide {',
      '    fletch_web.GpuPassCanvas(800u32, 600u32),',
      '    fletch.Collision3D.World(256u64),',
      '} {',
      '    fletch.set_skybox_ibl(env_cubemap, 0.42f32)',
      '    fletch.draw_mesh_gpu_instanced(pillar_id, pillars, mat)',
      '    fletch.draw_mesh_gpu(torus_id, torus_xf, gold_pbr)',
      '    fletch.apply_postfx(hdr_rt, fletch.PostFxKind.AgxTonemap)',
      '}',
    ],
  },
];

export const DOCS_NAV: DocNavEntry[] = [
  { slug: '', title: 'Getting Started', section: 'Start', order: 1, shortDesc: 'Install Blood 0.0.22, add v0.1.0-beta.3, run tests, and render your first headless or native frame.' },
  { slug: 'architecture', title: 'Architecture & Effects', section: 'Start', order: 2, shortDesc: 'caps: [] core boundary, service/layer/provide, generational handles, and 400B PBR ABI.' },
  { slug: 'rendering', title: 'Rendering & Shaders', section: 'Core Engine', order: 3, shortDesc: '2D batcher, retained GpuMeshId, in-place updates, sRGB/Linear color, RenderState3D, anisotropy, custom 3D WGSL shaders, HDR RGBA16F & Depth32F, GGX/clearcoat/SSS PBR, fog, CSM/PCSS, 16 lights, 15 PostFX passes, KTX2/meshopt, Studio UI kit, models, LOD, and fonts.' },
  { slug: 'simulation', title: 'Simulation & Physics', section: 'Core Engine', order: 4, shortDesc: 'FixedStepLoop, world_synergy unified step_with_collision, CollisionWorld2D/3D, PhysicsWorld2D/3D (GJK+EPA), Ragdoll3D, Cloth3D & IK.' },
  { slug: 'world-ai', title: 'World, Terrain & AI', section: 'Core Engine', order: 5, shortDesc: 'TerrainField DDA, decals, prop scatter, TileMap2D, GridAStar, FlowField2D, NavMesh3D & Bvh3D.' },
  { slug: 'audio-input', title: 'Audio, Input & Replays', section: 'Core Engine', order: 6, shortDesc: 'WAV/QOA/FLAC/Ogg/MP3 codecs, sub-buses, ducking, loop crossfade, 3D spatial audio, zero-alloc DSP, 82 keys, MouseCursor, async FileDialog, Clipboard/Shell/drops/IME, gestures, and FRPL replays.' },
  { slug: 'backends', title: 'Backends & Wasm32', section: 'Platform & Proof', order: 7, shortDesc: '7 hardware targets, OS platform layers, GpuPassCanvas/GpuPassCanvasLite, AudioWorklet, and zero-import Wasm32 ThinLTO builds.' },
  { slug: 'verification', title: 'Verification & Benchmarks', section: 'Platform & Proof', order: 8, shortDesc: '59/59 proved kernels, 63 std.Tape properties, macOS + Linux ASan suites, and v0.1.0-beta.3 benchmarks.' },
];
