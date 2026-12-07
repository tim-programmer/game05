# Milestones

[FIXES.md](FIXES.md) is the source of truth for the work. A "Now" milestone groups FIXES items and is done
when all of them are ticked and its "Done when" check passes. Only the milestone itself gets a checkbox
here, so nothing needs ticking twice.

## Now – can be done with the current code

- [x] **M1 – Clean, reproducible repo**
  - FIXES: all P0 items, plus "Remove unused dependencies" (P3).
  - Done when: a fresh clone builds and passes CI on `main`, and a clean build is measurably faster without assimp.
  - Result: a fresh clone builds, and CI is green on Linux. Build speed wasn't measured before assimp was removed;
    a clean Release build now takes about 2.5 minutes on the dev machine.

- [x] **M2 – Gameplay logic is testable**
  - FIXES: "Split up `game_layer`" (P1).
  - Done when: a gameplay test runs a full turn (player action → combat and over-time effects → AI → movement)
    without SDL or OpenGL, and `game_layer.cpp` only handles input, rendering and glue code.

- [x] **M3 – Mobs that behave**
  - FIXES: "Improve the mob AI" (P1).
  - Done when: the tests cover chasing, losing sight, a blocked mob that can't make progress, and an adjacent
    mob attacking.

- [x] **M4 – Data-driven content**
  - FIXES: "Move hard-coded spawning and player setup into config", "Fill components by field name" (P1),
    "Cut down config formats" (P2).
  - Done when: you can add a new mob type, or change the player's starting gear, without touching C++.

- [x] **M5 – Close the core loop**
  - FIXES: "Give loot and XP on kill", "Add real player death", "Bind hotbar slots to abilities" (P2).
  - Done when: you can kill mobs for loot and XP, die, see a game-over screen and restart.
  - **Risk (accepted 2026-12-07):** death is permadeath. Restarting throws away the whole run: map, gear, XP
    and copper. Anything that should survive a death (unlocks, meta-progression) needs a save system first (F6).

- [x] **M6 – Tidy engine core**
  - FIXES: "Type the layer messages", "Move debug keys out of the engine core" (P1), the animation-signal leak,
    hot reload and "Delete dead code" (P2), and the remaining P3 items except the Windows build, which was
    added later as its own piece of work.
  - Note: the C culling toggle now lives in the debug layer, so it's only available in Debug builds.
  - Done when: no message is silently dropped, and a release build runs without the debug UI or GL debug output.

- [x] **M7 – Scribble tile generator**
  - FIXES: all of "Tile generator" (T).
  - Goal: the Tile Editor (`src/lines.cpp`, "Tile Edit" in the debug layer) produces sheets in the style of
    Kenney's Scribble Dungeons: white paper tiles with smooth, slightly wobbly dark outlines that meet cleanly at
    corners and across tile edges, and light detail marks inside.
  - Done when: a seeded `game05 lines` run produces the same sheet every time; outlines are continuous at
    corners and across neighbouring tiles; every pixel is opaque; and tests check all three without a
    screenshot.

- [x] **M8 – Better scribble tiles**
  - Asked for after M7: a preview of the tiles in use, more variety, and softer ink.
  - Done: the Tile Editor has a live "Tile Preview" dungeon (`lines::assembleMap`, also `game05 lines --preview`);
    walls come in two variants (scuffs, pen hatching), floors in four (scuffs, crack, pebbles, specks), plus seven
    props (doors both ways, stairs, rubble, crate, chest, barrel); ink has pen pressure, a softer edge and slight
    translucency. Tests cover the sheet layout, variant spread, door orientation and seams across mixed variants.

- [x] **M9 – Character generator**
  - Front-facing, 128px characters in the scribble ink style, for in-game sprites (animation comes later).
  - Done: `drawCharacter(character_spec)` in `src/character.cpp`, with 18 features (sex, build, height, skin, face,
    eyes, brows, nose, mouth, hair and colour, beard, clothing and colour, armour, helmet, weapon, shield), a seeded
    `character_spec::random`, a Character tab in the Tile Editor and Tile View windows, and `game05 character`.
    Tests check determinism, that every option changes the drawing, and that ink stays inside a transparent frame.
  - The tiles and characters share one pen (`src/ink.{h,cpp}`).

- [x] **M10 – Monster generator**
  - Humanoid monsters are characters with a new Species feature: goblin, orc, troll, skeleton, zombie, lizardfolk,
    kobold, minotaur and demon, each with its own skin palette, proportions and features (ears, tusks, snouts, crests,
    horns, tails, wings, skulls, stitches), plus a Loincloth outfit. Random humans are unchanged, pixel for pixel.
  - Creatures (`src/monster.{h,cpp}`): slime, ooze, spider, beetle, bat, wolf, rat, floating eye and drake, front
    view, with colour, size, eyes, horns, teeth and pattern; each kind declares which traits it uses.
  - A Monster tab in the Tile Editor and Tile View windows, and `game05 monster [--lineup | --catalogue]`.
  - Tests: every used trait changes the drawing and unused ones don't, frames stay transparent at 32-256px,
    random humanoids are never human.

- [x] **M11 – Generated graphics in game**
  - The map draws scribble tiles generated at startup (`"scribble": { "tile_size", "seed" }` in a map layer), with
    walls auto-tiled from their 8 neighbours (`lines::mapTile`, shared with the Tile Preview).
  - The player and each mob type are drawn from a `"look": { "kind", "seed" }` (`monster_spec::named`: any species or
    creature name), as board game pieces (`drawStandee`: a white ink-edged card on an oval base), 1.5 tiles tall.
    Tiles are 64px. Wren prefabs need a look instead of a render map.
  - Sprites are still frames with procedural motion (`spriteMotion`): a hop and lean into each step, a flinch when hurt.
  - The old sprite sheets and `RA_Caverns.png` are no longer loaded, but still in `resources/`.

## Future – needs design work first

### F1 – Multiple levels
- [ ] Use `generate()` (BSP/caverns) instead of the 50×50 arena.
- [ ] Stairs, using the map's existing exit points (`getExitPoints()`), lead to a new level.
  - **Risk:** if old levels aren't kept, mobs and items left behind are lost. Decide whether levels persist.

### F2 – Items and inventory
- [ ] Items on the ground can be picked up.
- [ ] An inventory UI lets the player equip and unequip items.
- [ ] Every new ability is reachable by the player (background, shop, scroll or loot).

### F3 – Smarter AI
- [ ] A* pathfinding, with tests for no path and for blocked paths.
- [ ] Allegiance-driven behaviour: neutral mobs and fights between factions.

### F4 – Wren behaviour scripting
- [ ] Scripts can define components and entity callbacks (listed as future work in the Readme).

### F5 – Debugging and playtesting
- [ ] A `--seed` flag makes runs reproducible.
- [ ] A one-line state log entry each turn (turn, HP, mob count, errors) allows automated playtest checks.

### F6 – Save and load
- [ ] Serialize the map and entities between sessions.
  - **Risk:** a format change can corrupt or invalidate old saves, losing player progress. Version the save format.

### F7 – Release packaging
- [ ] A `VERSION` set in `project(game05)`, and a packaged build per platform.

### F8 – NVRHI rendering backend
- [ ] Decide what problem it solves first. A 2D tile game runs fine on GL 3.3, so the case would be
      D3D12/Vulkan support, modern debugging tools, or learning.
- [ ] Hide the remaining direct GL calls behind `tr` (`graphics_api` already has an `api` enum for
      opengl/vulkan/dx12).
- [ ] Have SDL create a Vulkan or D3D surface instead of a GL context, and bring up an NVRHI device.
- [ ] Compile shaders to SPIR-V/DXIL (for example with ShaderMake) instead of loading GLSL at runtime.
- [ ] Port the map, sprite and particle renderers, and add an NVRHI render interface for RmlUi and a backend
      for ImGui.
  - **Note:** M1 removed RmlUi's Vulkan renderer from the build. A Vulkan path could reuse it as a reference.
