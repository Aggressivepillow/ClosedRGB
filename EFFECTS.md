# Effects

ClosedRGB supports several built-in effects. Each effect has speed, brightness, and direction controls.

## Available Effects

| Name          | Type         | Default Speed | Description                              |
|---------------|--------------|---------------|------------------------------------------|
| Static        | Static       | 1.0           | Solid color                              |
| Breathing     | Breathing    | 1.0           | Smooth pulse of the selected color       |
| Color Cycle   | ColorCycle   | 0.5           | Cycles through the hue spectrum          |
| Starlight     | Starlight    | 1.5           | Occasional bright twinkles               |
| Raindrops     | Raindrops    | 1.2           | Soft falling intensity pulses            |
| Wave          | Wave         | 0.8           | Shifting color intensity                 |
| Spectrum      | Spectrum     | 0.6           | Smooth rainbow shift                     |
| Off           | Off          | 0.0           | Turns lighting off                       |
| Color Fade    | ColorFade    | 1.0           | Smooth loop through 2-16 colours (15 s)  |
| Pattern       | Pattern      | 1.0           | Colours repeated LED by LED, no animation |
| Spin          | Spin         | 1.0           | Colours circle round the LEDs (15 s)     |
| Glitch        | Glitch       | 1.0           | Starry twinkle with short glitch bursts  |
| Solid Glitch  | SolidGlitch  | 1.0           | One solid colour, one glitch every 15 s  |

The last five use a palette of colours. On devices without per-LED control, Pattern shows its first
colour and Spin fades instead.

## Controls

- **Speed** — Higher = faster animation (default values shown above).
- **Brightness** — 0.0 (off) to 1.0 (full). Applied after the effect is calculated.
- **Reverse** — Flips the animation direction (negative time).

## Usage

**CLI**
```
effect Breathing
effect 0 Starlight
effect Spectrum
```

**GUI**
- Global effect dropdown
- Per-device effect dropdown
- Brightness slider (applies to current effect)
- Reverse checkbox
- "Animate effects in this window" (Settings) drives the animation

Effects are applied through `EffectEngine` and pushed to devices via `DeviceManager::UpdateEffects()`.
