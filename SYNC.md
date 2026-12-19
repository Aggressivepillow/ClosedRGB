# Advanced Lighting Synchronization

## Features Added

### Sync Groups
Devices can be placed in named groups that share the same effect, speed, and brightness.

### Spatial Layout
Each device can be assigned a position (Front, Rear, Left, Right, Top, Bottom, Center) plus normalized X/Y coordinates. This allows directional effects (waves traveling left-to-right, etc.).

### Shared Timeline
A single shared clock advances all effects together so they stay in phase.

### Audio-Reactive (Stub)
- Bass / Mid / Treble bands (0-1)
- Simple beat detection
- Hue and brightness driven by the bands
- Currently uses a simulated source; real WASAPI/loopback can be added later.

### Hardware-Stat Color Mapping
Map CPU temp, GPU temp, usage, FPS, or RAM usage to a cool-to-warm color gradient.

## Not Included
- Cross-PC synchronization (as requested)

## Next Steps
- Wire Sync Groups and Spatial positions into the GUI
- Connect real audio capture
- Use spatial positions in wave/raindrop effects
