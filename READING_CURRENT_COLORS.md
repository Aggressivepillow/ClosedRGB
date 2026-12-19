# Reading Current Colors

## What is possible

**Saving what we set**  
ClosedRGB can save the colors it last applied (see `save` / `load` in the CLI and the buttons in the GUI). These are stored in `defaults.cfg`.

## What is difficult

**Reading the colors currently set by manufacturer software** (GCC, iCUE, L-Connect, etc.) is generally not practical:

1. Most vendor apps do not expose their current lighting state through a public API.
2. Many RGB controllers are effectively write-only for color — they do not reliably report the color they are currently displaying.
3. OpenRGB’s SDK can report the colors *it* last set, but only if OpenRGB is running and has applied them. It cannot read the live state from iCUE/GCC/etc.

## Practical workflow

1. Set the colors you want (in ClosedRGB or temporarily in another tool).
2. In ClosedRGB run `save` (CLI) or click **Save Defaults** (GUI).
3. On next launch ClosedRGB will load and re-apply those colors.

Once real device controllers are implemented, some devices may support limited read-back. That can be added per-controller later if the protocol allows it.
