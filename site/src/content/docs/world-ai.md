---
title: World, Terrain & AI
description: Chunked TerrainField heightfields, DDA raycasting, capsule controllers, prop scatter, decals, 2D tilemaps/A*, flow-fields, boids, 3D NavMesh + funnel, and BVH3D.
section: Core Engine
order: 5
---

Fletch provides complete spatial indexing, terrain authoring, and 2D/3D AI navigation — all pure (`caps: []`), zero-allocation in query hot paths, and verified with `std.Tape` property tests.

## Terrain Heightfields (`terrain.blood`, `decal.blood`)

- **`TerrainField`:** Piecewise-linear heightfield matching `gen_mesh_heightmap` diagonal splitting, constructed via `new`, `flat`, or `from_image` (up to `2049×2049`).
- **Sampling & DDA Raycast:** Exact `f64` `sample_height` / `sample_height_clamped`, face/smooth normals, slope cosine, and Amanatides-Woo DDA `raycast` (**`337 ns`/ray** on an `8,192`-tri rolling heightfield).
- **Chunked Meshing:** `build_chunk_metas`, `cull_terrain_chunks` (`5/0` proved), and zero-alloc `terrain_build_grid_into` (`70/0` proved).
- **Direct Collision:** `collide_sphere` and `terrain_collide_capsule_cells` (`43/0` proved) drive BVH-free `CharacterState3D.step_on_terrain` (**`1.72 µs`/step**).
- **Prop Scatter:** Deterministic `gen_prop_scatter` (`8/0` proved) filters by slope, altitude, avoid-radius, and minimum spacing into `Instance3D` buffers (`51.2 µs` for 128 props).
- **Dynamic Decals (`decal.blood`):** Chronological zero-alloc `DecalPool3D` conforms 3×3 decals to terrain triangles (`decal_build_terrain_mesh_into` `76/0` proved, `45.4 µs` for 64 decals), plus oriented wall/surface decals via `DecalPool3D.draw_oriented` and `spawn_decal_from_trace3d`.

## 3D Character Controller & BVH (`character3d.blood`, `bvh.blood`)

- **`Bvh3D`:** Flat iterative `[u32; 64]` stack traversal (zero recursion, cycle-guarded) with `raycast` (`36/0` proved, **`22.50×` speedup** vs brute force on 2,304-tri torus), `raycast_transformed`, `query_aabb`, and `query_aabb_capped`.
- **`CharacterState3D`:** `Capsule3D` controller supporting wall slide, slope limit, 8-iteration vertical-bisection stair step-up, coyote time, jump buffer, variable jump cut, and downhill ground snapping across `Bvh3D`, direct `TerrainField`, or unified `CollisionWorld3D` (`CharacterState3D.step_in_world` with water drag/buoyancy, `SURF_SLIPPERY`, and `SURF_CLIMBABLE`).

## 2D Tilemaps, A*, Flow-Fields & Boids (`tilemap.blood`, `nav.blood`)

- **`TileMap2D`:** Camera-culled drawing, swept axis-separated `move_and_slide` (**`17.7 ns`/move**), and one-call `CollisionWorld2D.spawn_tilemap` registration into the unified 2D collision world.
- **`GridAStar`:** Reusable generation-stamped indexed binary min-heap (`find_path` `36/0` proved, diagonal corner-cutting blocked, **`0.163 ms`/search** on a 64×64 double-wall maze).
- **`FlowField2D`:** Multi-goal BFS cost field + corner-safe 8-direction vector field (`build_from_goals` `122/0` proved, **`60.5 µs`/64×64 rebuild**, `2.7×` faster than single A*).
- **Steering & Flocking:** Pure `seek_2d`, `flee_2d`, `arrive_2d`, `pursue_2d`, `evade_2d`, and `SpatialGrid2D`-accelerated `step_flock_2d` (`22/0` proved, `187.9 µs` for 512 boids).

## 3D NavMesh & SSFA Funnel (`nav3d.blood`)

Zero-alloc convex polygon navigation mesh supporting up to 6-vertex polygons, 32 area cost tags, and smooth string-pulled paths:

- **Builders:** `from_triangles`, `from_mesh`, `from_terrain`, `from_terrain_with_obstacles`, and `from_collision_terrain` (builds directly from a `CollisionWorld3D` heightfield, applies world translation, and carves around overlapping static obstacle colliders) with slope filtering, 13-axis `f64` SAT obstacle tests, bbox-shifted 14-cell `O(N log N)` union-find vertex welding, duplicate-triangle deduplication, global max-dot manifold half-edge adjacency linking, and convex quad merging.
- **Bounds Kernel:** `nav3d_compute_poly_bounds` (`11/0` proved).
- **Pathfinding:** `find_nearest_poly` (Ericson §5.1.5 closest-on-poly) + reusable `NavQuery3D.find_path_into` (indexed binary min-heap, portal-midpoint A* weights, generational stamps, triangle-fan-safe SSFA funnel string-pulling with 3D ridge points). Strictly zero heap allocations once sized.
- **Queries & Debug:** `nav3d_raycast` (2.5D Cyrus-Beck min-`t` polygon walking with monotonicity/cycle guards), `nav3d_move_along_surface` (`f64` inward-biased boundary sliding), and `NavMesh3D.debug_draw`.
- Measured: **`23.9 µs`/query** on a 32×32 rolling terrain with obstacles (`932` polys, `200/200` reached).

```blood
let nav = fletch.NavMesh3D.from_terrain_with_obstacles(terrain, 45.0f32, 1u32, obstacles)
let q = fletch.NavQuery3D.new(nav.poly_count())
let filter = fletch.NavFilter3D.default()
let waypoints: Vec<math.Vec3> = Vec.with_capacity(256u64)
let res = q.find_path_into(nav, start, goal, math.Vec3.new(2.5f32, 6.0f32, 2.5f32), filter, mut waypoints)
```
