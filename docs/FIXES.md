# Fixes

Issues found in the 2026-12-07 architecture review. Tick each one off when it is done.
This file is the source of truth for the work; [MILESTONES.md](MILESTONES.md) groups these items into goals.
Priority: **P0** = risk now, **P1** = architecture, **P2** = bugs and loose ends, **P3** = build and CI.

## P0 – Risks to fix now

- [x] **Commit the untracked files the build needs.** Done on branch `m1-repo-cleanup`.
      `resources/textures/` is deliberately left out: it holds third-party packs and the repo is public.
- [x] **Push the local imgui-node-editor fix to the fork.** Pushed as `376d002` and pinned. The checkout in `build-Debug/_deps/imgui_node_editor-src`
      has about 150 unpushed lines (the json change in `imgui_node_editor.cpp` and `imgui_node_editor_internal.h`).
      Without them a fresh clone fails to compile. Commit and push them to `tim-programmer/imgui-node-editor`,
      then update the `GIT_TAG` hash in `CMakeLists.txt`.
- [x] **Merge `m1-repo-cleanup` and confirm CI passes.** Green on Linux GCC and Clang from `2b1c9b0`. Windows
      was dropped from CI; see P3.
- [x] **Remove junk from the repo.**
  - [x] `venv/`, `*.tracy`, `log*.txt`, `Testing/`, `np` and `random` are now in `.gitignore`.
  - [x] The empty `null.cpp` and `core/null.cpp` have been removed with `git rm`.
  - [x] Deleted `np` and `random`, the accidental ImageMagick `import` screenshots.
  - [x] The two Godot reference shaders are deleted. The GLSL port is now `resources/shaders/outline_masked_shader.glsl`.
- [x] **Pin the floating dependencies.** tracy, wren and imgui_node_editor are now pinned to the commits the
      local build was already using.

## P1 – Architecture

- [x] **Split up `game_layer`.** `game_layer.cpp` went from 1274 to 967 lines.
  - [x] Mob prefab loading and spawning live in `src/rl/prefabs.*` and are tested.
  - [x] `rl::registerTurnSystems(...)` in `src/rl/turn_systems.*` owns combat, over-time effects, waking the AI,
        AI choice and movement. It reports back through `rl::turn_hooks`, and a test covers a full turn.
- [x] **Improve the mob AI** (the `ActionSystem` in `src/rl/turn_systems.cpp`).
  - [x] Mobs need the player within their sight radius (Euclidean, like the player's) and a clear line of sight.
  - [x] When the main step is blocked by a wall or an ally, movement tries the other axis.
  - [x] Tests cover chasing around a wall, both steps blocked, no line of sight, out of range, an adjacent
        attack, and a downed player.
- [x] **Move hard-coded spawning and player setup into config.** `game.cfg` now has `player.tags` (stats,
      health, gear) and a `spawns` list (mob, count, names). The free-tile search is `rl::findFreeSpawn` and is tested.
- [x] **Fill components by field name.** `stats`, `perceptive` and the resource pools use designated
      initializers in `rl::applyActorTags` and the tests.
- [x] **Type the layer messages.** `messages.h` defines `ui_message` and `game_message` variants, posted with
      `postToUi`/`postToGame` and handled with `std::visit`, so an unhandled type fails to compile. The engine
      queue stays type-erased (it shouldn't know game types) but lost its mutex and `pollMessage`.
- [x] **Move debug keys out of the engine core.** The C culling toggle is in `debug_layer`; the empty R branch is gone.

## P2 – Bugs and loose ends

- [x] **Fix the animation-signal leak.** `animated_sprites::onUpdate` now processes every instance's queue.
- [x] **Fix or remove hot reload.** Removed, along with `file_notifier`.
- [x] **Give loot and XP on kill.** The killer takes the mob's experience, and its copper into a `purse`. Both show in the HUD.
- [x] **Add real player death.** A game-over panel shows turns, XP and copper; Enter starts a fresh run (`game_layer::restart`).
- [x] **Bind hotbar slots to abilities.** The spellbook lists the real abilities. Dragging one onto a slot binds it,
      `hotbar` in `game.cfg` sets the defaults, and keys 1-0 send `UseAbility` to the game.
- [x] **Delete dead code.**
  - [x] In `game_layer`: `loadComponents`, `drawable`, `collectible`, `regeneration`, `entity_signal`,
        `m_signal_queue`, `m_world_items` and the commented-out blocks.
  - [x] `src/hq3x.cpp` and `src/hqx*.h`, which are not in any build target.
  - [x] `core/custom_throw_template.h`.
  - [x] ~~The unused `resources/*.yml` files.~~ Not unused: `scripts/combat_sim.py` loads them, so they stay.
  - [x] `.github/copilot-instructions.md`, which is stale.
- [ ] **Simplify `map_location`.** Use `auto operator<=>(...) const = default;` and make `location_t` an `int`.
- [x] **Cut down config formats.** The game uses JSON for game data and TOML for texture and atlas configs,
      kept on purpose and documented in the Readme. The YAML files belong to `scripts/combat_sim.py`, not the game.

## P3 – Build and CI

- [x] **Remove unused dependencies.**
  - [x] assimp has been removed, along with its zlib settings. The zlib build itself stays, because
        libdwarf (via cpptrace) still uses it.
  - [x] The Vulkan UI backend (`RmlUi_Renderer_VK.cpp`) is no longer compiled.
- [x] **Fix the renderer test failing in Debug.** It runs with `ASAN_OPTIONS=detect_leaks=0`: the leaks belong to
      libdbus and the GL driver, and the gameplay tests still check our own allocations.
- [x] **Remove the repeated warning and sanitizer flags.** `game05_target_defaults()` covers every target built
      from this repo, including `tr`, the tests and `wren-prefabs`.
- [x] **Run CI with the CMake presets.** The desktop job uses `--preset release`; a gameplay-only job builds
      with `GAME05_BUILD_DESKTOP=OFF`.
- [ ] **Make the Windows (MSVC) build work, then put it back in CI.** It was dropped from the CI matrix on
      2026-12-07.
  - [ ] `core/src/tr/resource.cpp:151` and `:208` build a `std::string` from `std::filesystem::path`, which is
        wide on Windows; use `path.string()`. `:228` calls `glob::rglob` with the wrong argument types.
  - [ ] `/W4 /WX` turns warnings into errors in `map_generation.cpp:131`, `rl_map.cpp:41`, `tr_color.cpp:76`,
        `tr_texture.cpp:189`, `tr_font.cpp:144`, `glapi/framebuffer.h:64` and the vendored
        `stb_image_write.h:782`. MSVC stops at the first warning per file, so expect more. Silence the vendored
        header's warnings rather than editing it.
- [x] **Turn off debug-only features in release builds.** GL debug output is Debug-only. The ImGui debug layer
      (the ~ console and editors) is on in Debug builds and opt-in in Release with `--debug-tools`.

## T – Tile generator (`src/lines.cpp`)

Found by rendering a sheet with `game05 lines` and comparing it with Kenney's Scribble Dungeons preview. All fixed in
M7 by replacing the three line algorithms with one stroke routine.

- [x] **Blend instead of overwrite.** Strokes mark an ink coverage layer (strongest coverage wins), which is blended
      over the fills once, so every pixel stays opaque.
- [x] **Fix the colour scale.** All colours are 0-1.
- [x] **Replace per-pixel jitter with a smooth wobble.** Seeded 1D value noise, eased in from straight ends so strokes
      meet exactly.
- [x] **Fix the Wu endpoints.** Gone: strokes are stamped anti-aliased discs, so ends are round and full strength.
- [x] **Use one stroke for every direction.** One routine draws all directions at the same weight.
- [x] **Fill tiles consistently.** Every tile fills floor paper, then its wall area (with inner-corner notches).
- [x] **Add a seed.** `lines::setSeed`, the Tile Editor's Seed field, and `game05 lines --seed`.
- [x] **Generate only the distinct tiles.** 47 wall shapes plus a floor tile, 8 per row; `lines::tileIndex(mask)`
      maps any 8-neighbour mask to its tile.
- [x] **Default to 64px tiles** (`game05 lines --size`, and the editor).
- [x] **Add tests.** `tests/tiles.cpp` checks the 47-tile reduction, seed determinism, opaque pixels and that outlines
      continue across every seam of an assembled wall map. The generator is now the `tilegen` library.
- [x] **Remove the divide by zero in the dash code.** The dash code is gone.
- [x] **Floor variants** (M8): four floor styles and two wall styles, picked per cell with `lines::pickVariant`.
- [ ] **Use generated characters in the game.** The player and mobs still use the old sprite sheets, which face east;
      generated characters face the viewer, so the walk and idle animations will need redoing with them.
- [ ] **Use the sheet in the map renderer.** `map_render` still draws its old tiles; `lines::assembleMap` shows how
      to pick tiles for a map.

## Instruction files

- [ ] **Clean up `CLAUDE.md`.** Remove the rules copied from another project (`tools/playtest_bot.py`,
      `src/core/settings.cpp`, glyphs, the itch.io zip).
- [x] **Clarify the sub-agent review rule in `CLAUDE.md`.** Say it doesn't apply to review-only tasks.
- [ ] **Commit the agent instruction files.** `CLAUDE.md` and the `AGENTS.md` symlink to it are untracked.
