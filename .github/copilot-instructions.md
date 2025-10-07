# Game05 Development Guide for AI Agents

## Architecture Overview
- Modular structure with core libraries in `core/` and game logic in `src/`
- Layered architecture: `debug_layer`, `game_layer`, `ui_layer` in `src/` directory
- Resource loading pipeline: 
  `resources/*.yml` -> `src/map_render.cpp` -> `ui_layer.h`
- Build system: CMake with Debug/Release configurations in `build-*/` directories

## Critical Workflows
1. **Build**: `cmake --build build-Debug --target game05`
2. **Debug**: Use `cppdbg` terminal configuration
3. **Test**: Look for test executables in `build-Debug/bin/` directory

## Project Conventions
- Header-first C++ files (`.h` before `.cpp`)
- Resource files use YAML format with `.cfg`/`.yml` extensions
- Graphics assets follow `images/` -> `resources/` -> `fonts/` hierarchy

## Key Integration Points
- CMake-managed dependencies in `_deps/` directory
- SDL3 graphics pipeline in `libthorvg.so` shared library
- Configuration system using `resources/game.cfg` and `ui.cfg`

## Code Patterns
```cpp
// Layer architecture pattern
class GameLayer : public Layer {
  void on_attach() override {
    // Initialize from YAML config
    load_config("resources/game.cfg");
  }
};
```

## Development Tips
- Use `ctest` in `build-Debug/` directory for running tests
- Debug memory issues using `libdwarf` in build system
- Font rendering pipeline: `test_thorvg.png` -> `square_font.png` -> `font_shader.glsl`

Would you like me to expand on any specific section or add additional project details?