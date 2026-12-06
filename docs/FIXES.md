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
- [ ] **Merge `m1-repo-cleanup` and confirm CI passes** on Linux (GCC and Clang) and Windows (MSVC).
- [ ] **Remove junk from the repo.**
  - [x] `venv/`, `*.tracy`, `log*.txt`, `Testing/`, `np` and `random` are now in `.gitignore`.
  - [x] The empty `null.cpp` and `core/null.cpp` have been removed with `git rm`.
  - [ ] Delete `np` and `random`. They are accidental ImageMagick `import` screenshots.
  - [ ] Decide whether to keep `Simple Pixelated Fire shader/`, `godot-pixel-outline-shader/` and
        `outline_masked_shader.glsl` (reference material?): commit them, ignore them or delete them.
- [x] **Pin the floating dependencies.** tracy, wren and imgui_node_editor are now pinned to the commits the
      local build was already using.

## P1 – Architecture

- [ ] **Split up `game_layer`.** Its constructor is about 450 lines (`src/game_layer.cpp:431-883`).
  - [ ] Move the mob-prefab loop (`:525-639`) and `createEntityFromPrefab` into `src/rl/` so the gameplay
        tests can cover them. It keeps taking the JSON that `src/wren_prefabs.*` already produces.
  - [ ] Move turn system registration into `rl::registerTurnSystems(...)` so the order turns resolve in can
        be tested. The order is: player action → combat and over-time effects → AI → movement.
- [ ] **Improve the mob AI** (`game_layer.cpp:785-809`).
  - [ ] Check line of sight instead of Manhattan distance only, so mobs stop noticing the player through walls.
  - [ ] When the main direction is blocked, try the other axis so mobs don't get stuck.
  - [ ] Add tests for the stop conditions and the no-progress case.
- [ ] **Move hard-coded spawning and player setup into config.** That covers `"Goblin Warrior"`, the enemy
      count of 10, the goblin name list (`:655-709`) and the player's stats (`:504-515`).
- [ ] **Fill components by field name.** Use designated initializers (`.str = …`) for `stats` and other
      components instead of positional values.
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
- [ ] **Give loot and XP on kill.** The `lootable` component is set but never used.
- [ ] **Add real player death:** a game-over screen or a restart.
- [ ] **Bind hotbar slots to abilities.** Key `1` is hard-coded to Fireball and key `2` does nothing.
- [ ] **Delete dead code.**
  - [ ] In `game_layer`: `loadComponents`, `drawable`, `collectible`, `regeneration`, `entity_signal`,
        `m_signal_queue`, `m_world_items` and the commented-out blocks.
  - [ ] `src/hq3x.cpp` and `src/hqx*.h`, which are not in any build target.
  - [ ] `core/custom_throw_template.h`.
  - [ ] The unused `resources/*.yml` files.
  - [ ] `.github/copilot-instructions.md`, which is stale.
- [ ] **Simplify `map_location`.** Use `auto operator<=>(...) const = default;` and make `location_t` an `int`.
- [ ] **Cut down config formats.** Delete the unused YAML files. JSON (`.cfg`, `map.json`) holds the game
      data and TOML holds the texture and atlas configs. Either keep that split on purpose or move one to the
      other.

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
- [ ] **Turn off debug-only features in release builds:** GL debug output (`enableDebugging(true)`) and the
      ImGui debug layer.

## Instruction files

- [ ] **Clean up `CLAUDE.md`.** Remove the rules copied from another project (`tools/playtest_bot.py`,
      `src/core/settings.cpp`, glyphs, the itch.io zip).
- [x] **Clarify the sub-agent review rule in `CLAUDE.md`.** Say it doesn't apply to review-only tasks.
- [ ] **Commit the agent instruction files.** `CLAUDE.md` and the `AGENTS.md` symlink to it are untracked.
