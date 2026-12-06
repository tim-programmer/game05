# game05

A C++ roguelike prototype with an OpenGL renderer, RmlUi HUD, and ImGui debug tools.

## Build and run

Install a C++23 compiler, CMake 3.25 or newer for the presets, Ninja, Git, and your platform's OpenGL development files. CMake fetches the project dependencies on the first configure.

From the repository root:

```sh
cmake --preset debug
cmake --build --preset debug
./build-Debug/game05 --windowed
ctest --test-dir build-Debug --output-on-failure
```

Use the `release` preset for an optimized build. The game resolves assets from `resources/` relative to the working directory by default. Pass `--resources /path/to/resources` when launching from elsewhere. Debug builds include the developer tools (the ~ console and ImGui editors); release builds need `--debug-tools` for them.

The third-party art packs in `resources/textures/` are not in git because their licences vary. Copy them in locally before running the game. You don't need them to build or to run the tests.

## Gameplay-only build

```sh
cmake -S . -B build-gameplay -G Ninja -DGAME05_BUILD_DESKTOP=OFF
cmake --build build-gameplay
ctest --test-dir build-gameplay --output-on-failure
```

The gameplay build needs no window system or OpenGL. The desktop build registers a separate renderer integration test, which CTest reports as skipped when SDL cannot create a GL context. On Linux with Mesa, use `SDL_VIDEODRIVER=offscreen` to run it without a desktop session.

## Source layout

- `src/rl/` contains gameplay actions, map generation, terrain, and visibility.
- `src/` contains the game layer, HUD, and game-specific rendering. `src/debug/` contains the editors and visualizers.
- `core/` contains the SDL application and reusable graphics code.
- `resources/` contains runtime assets and configuration. `tests/` contains gameplay and OpenGL regression tests.

## Generators

- `game05 lines [--seed N] [--size 64] [--preview dungeon.png] sheet.png` writes a scribble tile sheet, and optionally a
  small dungeon drawn with it.
- `game05 character [--seed N] [--size 128] [--lineup] out.png` writes a generated character, or 16 of them on paper.
- `game05 monster [--seed N] [--size 128] [--lineup | --catalogue] out.png` writes a generated monster, 16 of them, or
  a catalogue of every species and creature.

Both are also in the debug tools (~, then "Show Tile Edit Window"), with live previews.

## Game data

Game data is JSON: `resources/game.cfg` and `map.json`. Texture and atlas descriptions used by the texture editor are TOML. The `resources/*.yml` files are inputs for `scripts/combat_sim.py`, not the game.

In `game.cfg`:

- `player.tags` sets the player's health, mana, stamina, starting `inventory`, `stats` and `perceptive`, in the same format as mob tags.
- `hotbar` lists the abilities bound to keys 1, 2, … 9, 0 at startup. Players can drag others from the spellbook (P).
- `spawns` lists the mobs placed at startup. Each entry has a `mob` prefab name, a `count`, and optional `names`, which are given out in order.
- A new mob type needs an entry under `mobs` (or a Wren prefab) plus a sprite. The game plays the `idle-east`, `hurt` and `walk-east` animations and ignores any that a sprite lacks.

## Wren mob prefabs

The startup script selected by `script` in `resources/game.cfg` can call
`World.prefab(name, definition)`. Import `World` from `"world"`. A definition
contains a `tags` map with the same native mob fields as `game.cfg`, such as
`harmable`, `mana`, `stamina`, `stats`, `perceptive`, `inventory`, and
`lootable`. An optional `render` map defines the sprite. Omit it to reuse the
configured appearance for the same name. A script definition replaces that
prefab’s configured tags.

[The Goblin Warrior example](resources/init.wren) registers the prefab used
by the arena. Registration runs during startup. Flecs creates instances with
the usual C++ components. Script-defined component types, entity creation,
and entity behavior callbacks are future extensions.
