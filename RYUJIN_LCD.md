# ASUS Ryujin II / III Screen

Choose what the cooler shows on the window's **Cooler screen** tab or with `ClosedRGB_CLI --lcd-mode`:

| Mode | What it shows |
|---|---|
| `stream` | ClosedRGB's live screen: CPU temperature, clock and load, sent twice a second as 320x240 pictures (Windows). Verified on the Ryujin III WB. |
| `text` | The screen's built-in text page: CPU and GPU temperature, plus the fan (III) or liquid temperature and pump (II). |
| `off` (default) | Leaves the screen to other programs such as AIDA64. |

- The startup copy drives the screen and follows the setting within a few seconds.
- It waits while another program holds the screen, and returns it to the ROG animation when it stops.
- The CPU temperature needs Administrator rights and PawnIO, or AIDA64's shared memory.
- Pump, fan, display power, media and firmware commands are never sent. Nothing is stored on the cooler.
- `--lcd-preview file.bmp` saves the live screen as a picture.

The older layouts (Stats, Clock, Minimal, Bars, Waveform, ROG Grid, Custom Text, Custom Mix, Gauges,
Dials) are only a preview in the window, with made-up numbers. They are not sent to the cooler.
