# Fletch (Blood)

Native 2D/3D game and graphics engine written in **Blood `0.0.22`** *(originally inspired by raylib's immediate-mode ergonomics; prior Bend 2 archive preserved at git tag `archive/bend2`)*.

## Toolchain & References

- **Pinned compiler:** `toolchain: "0.0.22"` in [workspace.blood](workspace.blood).
- **PATH:** Always run `export PATH="$HOME/.blood/bin:$PATH"` before invoking `blood`.
- **Blood mastery skill:** Read `~/.agents/skills/blood-lang/SKILL.md` (and relevant `references/*.md`) before writing non-trivial Blood code.
- **Design docs:** [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and [docs/ROADMAP.md](docs/ROADMAP.md).
- **Canonical docs site:** [site/](site/) (`https://jonathanperis.github.io/fletch/`, deployed by `.github/workflows/pages.yml`) is the source of truth for external framework docs, live Wasm32 demos, benchmarks, and proved kernels — keep `site/src/data/fletch.ts` and `site/src/content/docs/` synced on milestones.
- **Live API lookup:** Never guess `v0.0.x` signatures from `dev` docs. Run `blood map --sig 'math.*'` / `blood show --docs <sym>` inside the workspace.

## Workflow

- **Inner loop:** `blood test` (auto-routes `std.Tape`/fiber tests to VM and host/MemFs/SimDisk tests to native, skipping cached unchanged tests).
- **Finish gate:** `blood check && blood lint pkg/ examples/` (always pass paths to `blood lint` so it doesn't lint `.blood/pkgs/`).
- **Run demo:** `blood run hello_frame.main`.
- **Hot-loop proof:** `blood profile <fn> --prove` (standalone — cannot mix with `--fn`/`--static`/`--asm`/`--release`).
- **Packages:** `pkg/fletch` stays pure (`caps: []`, zero FFI). Isolate OS/GPU/audio C or Obj-C shims in dedicated backend packages (e.g., `pkg/fletch_mac` with explicit minimal `ffi`).

## Non-Negotiable Conventions

1. **Compose on Blood first-party packages:** use `math`, `color`, `image`, `audio`, `gpu`, `objc`, and `abi` instead of reimplementing decoders, DSP, or vector math.
2. **No ambient mutable globals:** expose immediate-mode ergonomics via `service` + `layer` + `provide`, with explicit lower-level structs underneath.
3. **Handles:** use `@derive(Copy)` generational IDs backed by internal slotmaps (`TextureId`, etc.), never force game state into linear maps everywhere.
4. **No stored capturing closures** (Ownership Rule 15 unbuilt) and **no `dyn` traits**: model callbacks as `service`s and dispatch statically or via tagged `enum`s.
5. **Blood syntax reminders:** `pub`/`priv` explicit, no imports or `::`, no `let mut`, no `as`, no `usize`, `.Some(x)`/`.None`, `let v: view str = s` (no `.view_of()` on `str`), fallible tail calls still require `?`, wrap `provide` when layer init can fail, `@budget(max_heap_allocs: 0)` on hot-loop test wrappers, `priv fn` for test-only helpers.
6. **Pre-alpha discipline:** Blood has no back-compat before `1.0` and known ownership soundness gaps. Keep FFI shims tiny, verify with `--asan` when touching native code, and upgrade `toolchain` only at deliberate milestones.
7. **No AI attribution** in commits, tags, PRs, or issues.
