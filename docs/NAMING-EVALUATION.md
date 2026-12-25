# Naming Evaluation — `jonlib` in the Blood Ecosystem

## 1. Context: `@thdxr`'s Post & Blood's Naming Culture

Source: `https://x.com/thdxr/status/2136285181896175848` (`dax (@thdxr)`, Dec 25, 2026):

> *"we had so many blood related projects in the works and you guys took all the names"*

Across `ExtraBinoss/awesome-blood` (1,191 entries) and `neiii/awesome-blood`, the obvious hematology, anatomy, and crimson vocabulary is heavily saturated — frequently 2–3× over:
- **Anatomy / crimson pileup:** `aorta`, `artery`, `vein`, `pulse` (`PULSE`, `blood-pulse`), `clot` (×3), `plasma`, `marrow` (×2), `ichor` (×2), `sanguine`, `crimson`, `tendon`, `bones` (`bones-games-engine`), `retina`, `vessel`, `hemo`, `thorn`, `vial`, `spatter`, `rakt`, `dreyri`.
- **Direct `Blood*` & game-engine names:** `BloodEngine` (×2), `BloodForge` (×2), `Bloody`, `Blood2D`, `blood-canvas`, `blood-arcade`, `raylib-blood`, `raylib-blood-bindings`, `Aionios Engine`, `Cabal Engine`, `bitey`, `threert`, `integra`, `bbox3d`, `bp`.

By contrast, Anomaly's own Blood repository rewards:
1. **Plain, concrete, lowercase nouns for `pkg/`:** `math`, `color`, `image`, `shader`, `noise`, `materials`, `audio`, `gpu`, `ui`, `tui`, `motion`, `sketch`, `bitmap`, `svg`, `timeline`, `verify`, `core` (89 packages in `v0.0.22`, 91 on `main`).
2. **`b`-prefixed names strictly for CLI ports** in `apps/` (`bgrep`, `bfd`, `bdu`, `bjq`, `bsqlite`, `bterm`, `btoml`). Avoid `b`-prefixes for an original engine.
3. **Standalone brand names** for ecosystem projects (`PsychoScript`, not `blood-script`).

## 2. Verdict: Rename or Keep `jonlib`?

**Recommendation:** Rename **once, cleanly, in an isolated commit** before going public or submitting to `awesome-blood` (or tagging `1.0`). Keep `jonlib` only if it remains a private/personal repo.

- **Case for keeping `jonlib`:** Zero collisions in `awesome-blood` / `anomalyco/blood`, easy to type, and mirrors `raylib`'s origin (`raylib` = Ramon + `lib`; `jonlib` = Jonathan + `lib`).
- **Why renaming wins publicly:** Dropped cold into a 1,191-repo ecosystem, `jonlib` reads like a personal utility library rather than a 7-target pure-Blood (`caps: []`) 2D/3D engine with physics, IK, QEM LOD, terrain, audio streaming, zero-import Wasm32, `37/37` proved kernels, and Metal 2D throughput `1.70×` faster than Raylib `v6.2`.

## 3. Top 8 Candidates

Every candidate clears `anomalyco/blood` (`v0.0.22` & `main`), `ExtraBinoss/awesome-blood` (1,191 entries), and `neiii/awesome-blood` (0 hits).

| Rank | Name | API & Package Ergonomics | Culture / Scope Fit | Collision Check (Blood / Global) | Honest Tradeoff |
|---|---|---|---|---|---|
| **#1 Pick** | **`palco`** | `palco.draw_circle(...)`, `pkg/palco_mac`, `palco_web`, `palco_linux`, `palco_win`, `palco_ios`, `palco_android` | Literally "stage" (PT/IT). Plain lowercase noun alongside `shader`/`motion`/`sketch`; covers 2D, 3D PBR, terrain, IK actors, cameras, audio, replay, and 7 targets with a subtle PT-BR signature. | Blood: clean (0 hits). Global: clean (no notable game engine/graphics library). | Non-English word for US devs, though 2 syllables (`PAL-ko`) and easy to remember/pronounce. |
| **Runner-up #1** | **`platen`** | `platen.draw_circle(...)`, `pkg/platen_mac`, `platen_web`, `platen_linux` | Printing-press flat bed that stamps every deterministic frame cleanly; fits Blood's systems/verification ethos (`Headless.Software`, deterministic replay, `37/37` proved kernels). | Blood: clean (0 hits). Global: clean (`platenio/platen` is a Hugo tabletop toolkit; `winchxyz/platen` is a Three.js demo). | Drier/more industrial than `palco`. |
| **Runner-up #2** | **`fletch`** | `fletch.draw_circle(...)`, `pkg/fletch_mac`, `fletch_web`, `fletch_linux` | Feathers stabilizing an arrow/*ray* in flight — oblique nod to Raylib without stealing `ray`. Crisp 1-syllable punch. | Blood: clean (0 hits). Global: clean for engines (`Kitware/fletch` is a CV build superbuild; `floitschG/fletch` is archived Dart VM). | Ray-flight metaphor is clever once explained rather than immediately obvious. |
| **4** | **`gobo`** | `gobo.draw_circle(...)`, `pkg/gobo_mac`, `gobo_web` | Stage/film lighting stencil ("go-between"). Memorable 4-letter indie charm. | Blood: clean (0 hits). Global: minor neighbors (`Gobu`, `Gobo` Eiffel libs). | Slightly lighting/2D-centric; playful/goofy vibe. |
| **5** | **`pinion`** | `pinion.draw_circle(...)`, `pkg/pinion_mac`, `pinion_web` | Drive gear — strong fit for physics, joints, motors, `Ragdoll3D`, `TransformGraph3D`, and IK. | Blood: clean (0 hits). Global: minor phonetic neighbors (`pinyon-shift`, `Pinyon` C++ solver). | Skews mechanical over shaders, text, audio, and creative coding. |
| **6** | **`skiff`** | `skiff.draw_circle(...)`, `pkg/skiff_mac`, `skiff_web` | Nimble, featherlight boat matching `199 KB` Wasm32 and fast native speed. | Blood: clean (0 hits). Global: no major game engine. | Generic speed metaphor; doesn't cue graphics or games. |
| **7** | **`claret`** | `claret.draw_circle(...)`, `pkg/claret_mac`, `claret_web` | Subtle crimson pigment nod without hematology cringe. | Blood: clean (0 hits). Global: clean. | Leans wine-bar/editorial over arcade/indie engine energy. |
| **8** | **`gesso`** | `gesso.draw_circle(...)`, `pkg/gesso_mac`, `gesso_web` | Painter's primer coat under every drawing — strong pure-graphics metaphor. | Blood: clean (0 hits). Global: **collision caveat** (`0xdsqr/gesso` Go CPU graphics lib; `smilack/purescript-gesso` canvas wrapper). | Shares name cross-ecosystem with smaller graphics/canvas libs. |

## 4. Cut Candidates

- **Global/engine collisions:** `plinth`, `scrim`, `fresco`, `brasa`, `plumb`, `chisel`, `trama`, `tela`, `balsa`, `ferro`, `gimbal`, `quadro`.
- **Taken inside Blood:** `slate`, `keel`, `hearth`, `lantern`, `folio`, `forge`, `etch`, `canvas`, `arcade`, `atelier`, `beacon`, `lens`, `mesa`, `mesh`, `reel`, `stage`, `drop`, `beat`, plus the hematology pileup in §1.

*(Note: unauthenticated GitHub repo search API hit HTTP 403 rate limits after the first 10 terms, so `claret` and `fletch` were verified against the full `awesome-blood` lists and web search rather than live GitHub API search.)*
