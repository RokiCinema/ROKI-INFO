# ROKI INFO

ROKI INFO is a plugin for [S5 Unlocker](https://github.com/rileydeacon/s5-unlocker). It displays important recording information and camera temperatures directly on the camera's Live View screen.

![ROKI INFO overlay in camera Live View](rokiinfo-v1.jpg)

## Features

- **CINE: ARIA** – Displayed only when the ARIA plugin is detected. This makes it easy to see whether ARIA is active.
- **REC** – Displays the currently selected recording quality.
- **QID** – Displays the numeric recording quality ID reported by the camera. The mapping between QIDs and recording formats can be modified or extended in `rokiinfo.c` if needed.
- **CMOS / BODY 1 / BODY 2** – Displays the respective camera temperatures.
- **Automatic Hiding** – The entire overlay is automatically hidden during video recording, in menus and during playback.
- **Configurable Position** – The overlay position can be adjusted using an optional configuration file.

## Installation

ROKI INFO is installed as a plugin through S5 Unlocker.

For information about installing and using plugins, see the [S5 Unlocker project](https://github.com/rileydeacon/s5-unlocker).

## Configuration

An optional configuration file can be created at:

`S5PLUG/INFO.TXT`

| Setting | Description |
|---|---|
| `x` | Horizontal position (`-1` for centered, `0–450` for a fixed position) |
| `y` | Vertical position (default: `80`) |

Example:

```ini
x=5
y=80
```
