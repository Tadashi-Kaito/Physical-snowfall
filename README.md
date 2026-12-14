# Physical Snowfall — GTA San Andreas Android

**Author: Damz**

Target: GTA SA Android 2.10 ARM64 with AML.

## Features retained

- Lightweight screen-space falling snow.
- Snowfall density control (off to heavy).
- Flake size control.
- Automatic weather gating for cloudy, rainy, thunderstorm, and foggy game weather.
- Automatic wind direction and strength sampled from GTA SA weather state with smoothed transitions.
- Live weather and wind indicators in the compact settings panel.
- Small translucent draggable snowflake launcher.
- The settings menu stays closed at startup and opens/closes only when the launcher is tapped.
- Fixed particle pool (300 flakes maximum) with no per-frame heap allocation.

## Deliberately excluded

World-surface snow coverage, snow accumulation textures, collision sampling, tire tracks, footprints, contact powder, and physical snow simulation have been removed from this simplified build. This plugin only renders falling snow.

## Build

Run the **Build Physical Snow AML ARM64** workflow on branch `snowfall-only`.

Artifact:
- `PhysicalSnow-AML-Android-2.10-ARM64` — AML plugin library.

A successful compile confirms the ARM64 library was built; in-game rendering still needs to be tested on the target device.
