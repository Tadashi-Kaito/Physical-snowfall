# Physical Snow — GTA San Andreas Android

**Author: Damz**

Target build: GTA SA Android 2.10, ARM64 (`arm64-v8a`), AML plugin scaffold.

## Current implementation

- AML shared-library target: `libPhysicalSnow.so`.
- ImGui-based in-game control window.
- Screen-space snowfall overlay with a fixed pool of 900 flakes.
- Snowfall enable/disable checkbox.
- Adjustable snowfall density (0–2x), flake size, and wind direction.
- Compact draggable snowflake-icon launcher for opening/closing the settings window.
- Frame-time delta is clamped to reduce large simulation jumps after pauses.

## Not implemented yet

The current version is an early visual prototype, not the complete physical snow system.

- Snow does **not** accumulate on roads, dirt roads, trees, buildings, or vehicles.
- No persistent surface snow state is connected to GTA world geometry.
- Vehicle tire tracks are not implemented.
- Snowfall is drawn in screen space; it is not world-positioned and will not behave like weather particles attached to the 3D scene.
- No in-game runtime/device compatibility test has been completed.

## Build and artifact

GitHub Actions builds the ARM64 AML shared library using Android NDK r27c. A successful workflow means the source compiled and the artifact was packaged; it does not prove that the plugin loads or behaves correctly in the target game.

1. Open the repository's **Actions** tab.
2. Select the latest successful **Build Physical Snow AML ARM64** run for `aml-plugin-integration`.
3. Download the `PhysicalSnow-AML-Android-2.10-ARM64` artifact.
4. Extract the archive to obtain `libPhysicalSnow.so`.

Do not treat this prototype as a complete release until it has been installed and tested with the exact GTA SA 2.10 ARM64 and AML setup.

## Technical notes

- The native accumulation simulation in `src/snow_core.cpp` is currently isolated core code. It is not connected to GTA's weather, world surfaces, vehicle rendering, or persistence.
- The build workflow fetches AML template dependencies at build time. For reproducible release builds, those upstream dependencies should be pinned to a reviewed commit.
- The legacy CMake target builds `PhysicalSnowCore` only; it is not the AML plugin target. Use the GitHub Actions ndk-build workflow for the AML ARM64 prototype.
