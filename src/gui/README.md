# GUI

Lightweight Dear ImGui + GLFW + OpenGL frontend.

## Theme
- Background: dark grey (`~0.12, 0.12, 0.14`)
- Accents / buttons: lilac (`~0.72, 0.55, 0.85`)

## Build
The GUI target is enabled by default (`BUILD_GUI=ON`).

```bash
cmake -B build -DBUILD_GUI=ON
cmake --build build --config Release
```

The executable will be `ClosedRGB_GUI`.

## Notes
- ImGui and GLFW are fetched automatically via CMake FetchContent.
- The current GUI is a skeleton. Device list rendering and more controls will be added once real controllers exist.
