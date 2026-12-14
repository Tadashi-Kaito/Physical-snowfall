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
- Fixed-memory spatial snow-depth model using 8-world-unit cells and a bounded 4096-cell cache.
- World-area accumulation/melting API, world-coordinate depth query, and tire-track compression API.
- No external textures are required by the current prototype; snow particles and launcher icon are drawn procedurally.

## Not implemented / not yet integrated

This is an incremental prototype, not the complete physical snow system.

- The spatial snow model is not yet called by GTA's player/world update hooks.
- No snow is currently rendered onto roads, dirt roads, trees, buildings, or vehicles.
- Vehicle tire-track data can be stamped into the spatial model, but vehicle positions/wheel paths are not yet supplied by GTA hooks and no tracks are rendered.
- Snowfall is currently drawn in screen space; it is not world-positioned.
- No persistent save/load of accumulated snow is implemented.
- No in-game runtime/device compatibility test has been completed.

## Build and artifact

GitHub Actions builds the ARM64 AML shared library using Android NDK r27c. A successful workflow means the source compiled and the artifact was packaged; it does not prove that the plugin loads or behaves correctly in the target game.

1. Open the repository's **Actions** tab.
2. Select the latest successful **Build Physical Snow AML ARM64** run for `aml-plugin-integration`.
3. Download the `PhysicalSnow-AML-Android-2.10-ARM64` artifact.
4. Extract the archive to obtain `libPhysicalSnow.so`.

Do not treat this prototype as a complete release until it has been installed and tested with the exact GTA SA 2.10 ARM64 and AML setup.

## Technical notes

- The spatial core is a bounded fixed-memory cache. It is designed for incremental integration and may evict older cells when the cache fills.
- GTA world hooks and RenderWare surface/material integration still need to be verified against the exact Android plugin-sdk revision before any world rendering is enabled.
- The build workflow fetches AML template dependencies at build time. For reproducible release builds, those upstream dependencies should be pinned to a reviewed commit.
- The legacy CMake target builds `PhysicalSnowCore` only; it is not the AML plugin target. Use the GitHub Actions ndk-build workflow for the AML ARM64 prototype.
