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
- [ ] **Type the layer messages.** Replace `std::any` with `std::variant<std::string, HudSnapshot>` (drop
      the `const char*` case), remove `m_message_queue_mutex` since everything runs on one thread, and stop
      `game_layer::onUpdate` from silently dropping its messages. Keep the `file_notifier` mutex, which
      guards a real thread.
- [ ] **Move debug keys out of the engine core.** The C-key culling toggle and the empty R-key branch in
      `application::run` (`core/src/application.cpp:163-171`) belong in `debug_layer`.

## P2 – Bugs and loose ends

- [ ] **Fix the animation-signal leak.** `onAnimationFinished` queues are only processed for the player, so
      mob queues grow forever (`game_layer.cpp:1198-1203`).
- [ ] **Fix or remove hot reload.** It watches `test.wren`, which doesn't exist, while a watcher thread scans
      all of `resources/`.
- [x] **Give loot and XP on kill.** The killer takes the mob's experience, and its copper into a `purse`. Both show in the HUD.
- [x] **Add real player death.** A game-over panel shows turns, XP and copper; Enter starts a fresh run (`game_layer::restart`).
- [x] **Bind hotbar slots to abilities.** The spellbook lists the real abilities. Dragging one onto a slot binds it,
      `hotbar` in `game.cfg` sets the defaults, and keys 1-0 send `UseAbility` to the game.
- [ ] **Delete dead code.**
  - [ ] In `game_layer`: `loadComponents`, `drawable`, `collectible`, `regeneration`, `entity_signal`,
        `m_signal_queue`, `m_world_items` and the commented-out blocks.
  - [ ] `src/hq3x.cpp` and `src/hqx*.h`, which are not in any build target.
  - [ ] `core/custom_throw_template.h`.
  - [x] ~~The unused `resources/*.yml` files.~~ Not unused: `scripts/combat_sim.py` loads them, so they stay.
  - [ ] `.github/copilot-instructions.md`, which is stale.
- [ ] **Simplify `map_location`.** Use `auto operator<=>(...) const = default;` and make `location_t` an `int`.
- [x] **Cut down config formats.** The game uses JSON for game data and TOML for texture and atlas configs,
      kept on purpose and documented in the Readme. The YAML files belong to `scripts/combat_sim.py`, not the game.

## P3 – Build and CI

- [x] **Remove unused dependencies.**
  - [x] assimp has been removed, along with its zlib settings. The zlib build itself stays, because
        libdwarf (via cpptrace) still uses it.
  - [x] The Vulkan UI backend (`RmlUi_Renderer_VK.cpp`) is no longer compiled.
- [ ] **Fix the renderer test failing in Debug.** The test passes, but LeakSanitizer reports leaks in the
      system libdbus and the GL driver. `lsan.supp` exists, but ctest doesn't use it. Set `LSAN_OPTIONS` on
      the test in CMake, and suppress or skip the leak from the driver module LeakSanitizer can't name.
- [ ] **Remove the repeated warning and sanitizer flags.** Extend the existing `enable_game_sanitizers`
      helper to add the warning flags too, and use it for `tr` in `core/CMakeLists.txt`.
- [ ] **Run CI with the CMake presets,** and add a fast job with the desktop build turned off
      (`GAME05_BUILD_DESKTOP=OFF`) that runs only the gameplay tests.
- [ ] **Make the Windows (MSVC) build work, then put it back in CI.** It was dropped from the CI matrix on
      2026-12-07.
  - [ ] `core/src/tr/resource.cpp:151` and `:208` build a `std::string` from `std::filesystem::path`, which is
        wide on Windows; use `path.string()`. `:228` calls `glob::rglob` with the wrong argument types.
  - [ ] `/W4 /WX` turns warnings into errors in `map_generation.cpp:131`, `rl_map.cpp:41`, `tr_color.cpp:76`,
        `tr_texture.cpp:189`, `tr_font.cpp:144`, `glapi/framebuffer.h:64` and the vendored
        `stb_image_write.h:782`. MSVC stops at the first warning per file, so expect more. Silence the vendored
        header's warnings rather than editing it.
- [ ] **Turn off debug-only features in release builds:** GL debug output (`enableDebugging(true)`) and the
      ImGui debug layer.

## T – Tile generator (`src/lines.cpp`)

Found by rendering a sheet with `game05 lines` and comparing it with Kenney's Scribble Dungeons preview.

- [ ] **Blend instead of overwrite.** `image::plotPixel` (`lines.cpp:83-102`) writes the line colour and puts the
      coverage into the alpha channel. Anti-aliased edge pixels become partly transparent holes instead of grey
      pixels blended into the tile.
- [ ] **Fix the colour scale.** `m_color{ 0, 0, 0, 255 }` (`lines.h:82`, `debug_layer.h`) mixes 0-1 RGB with a
      0-255 alpha. `image::plot` multiplies coverage by that alpha, so anti-aliasing is lost.
- [ ] **Replace per-pixel jitter with a smooth wobble.** `drawLine` adds shuffled random offsets cumulatively
      (`intery += gradient + offset` at `:606`, `x1 += offset` at `:523`). That makes a random walk: hairy, kinked
      strokes whose ends drift away from where the next line starts. Use low-frequency 1D noise (FastNoiseLite is
      already vendored), scaled to zero at both ends so lines still meet.
- [ ] **Fix the Wu endpoints.** `yend` is an `int` (`:552`, `:564`), so endpoint anti-aliasing is wrong. `xgap`
      is always 0.5, so endpoints are half strength. The end columns are drawn 1px thin, which leaves notches
      at corners.
- [ ] **Use one stroke for every direction.** Vertical lines take a separate solid-pixel path (`:505-535`), while
      horizontal and diagonal ones use Wu, so the two look different. The thick-line band (`:590-605`) draws
      `thickness + 2` solid rows plus edges from a different base, so it's too heavy and uneven.
- [ ] **Fill tiles consistently.** Only the all-A (`bits == 0`) and all-B (`bits == 255`) tiles get a fill colour
      (`:750-766`), and every mixed tile stays white. Fill each tile's wall and floor regions, using paper white
      for floors to match the reference.
- [ ] **Add a seed.** Every slider change in the Tile Editor regenerates a different random sheet, and
      `game05 lines` can't reproduce one. Seed the generator and expose the seed in the editor and on the
      command line.
- [ ] **Generate only the distinct tiles.** `genTiles` draws all 256 neighbour masks, but a corner only matters when
      both adjacent edges are set, so there are 47 distinct tiles. Generate those, plus the mask→tile lookup the
      map renderer will need (its use of `genTiles` is commented out in `map_render.cpp`).
- [ ] **Default to 64px tiles** to match the reference; 32px leaves no room for wobble or interior detail.
- [ ] **Add tests** (no screenshot needed): the same seed gives the same sheet, every pixel is opaque, and the edge
      pixels of neighbouring tiles line up across each seam. `lines.cpp` currently lives in the game executable,
      so it needs a small library target first.
- [ ] **Remove the divide by zero in the dash code.** `image::plot` does `% (dash_interval - 1)` (`:69-70`), which
      divides by zero when `dash_interval == 1`. Every caller passes 0 today, so drop the dash code or fix it.

## Instruction files

- [ ] **Clean up `CLAUDE.md`.** Remove the rules copied from another project (`tools/playtest_bot.py`,
      `src/core/settings.cpp`, glyphs, the itch.io zip).
- [x] **Clarify the sub-agent review rule in `CLAUDE.md`.** Say it doesn't apply to review-only tasks.
- [ ] **Commit the agent instruction files.** `CLAUDE.md` and the `AGENTS.md` symlink to it are untracked.
