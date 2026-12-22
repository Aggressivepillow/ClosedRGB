# Synchronized Lighting (not finished)

What exists in the code, and what it does today:

| Part | State |
|---|---|
| Sync groups, device positions, shared timeline (`Sync`) | Can be entered under Settings > Experimental, but the effects do not use them |
| Audio reactive (`AudioReactive`) | Demo with a made-up signal; it does not listen to sound |
| Colour from temperature (`StatMapping`) | Works in the window: blue at 30 °C to red at 90 °C, from the CPU or GPU temperature |

Cross-PC synchronization is left out on purpose.

Next steps: capture real audio (WASAPI loopback), and use groups and positions in the effects.
