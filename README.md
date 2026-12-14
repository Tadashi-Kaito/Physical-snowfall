# Physical Snow — GTA San Andreas Android

**Author: Damz**

Target: GTA SA Android 2.10 (64-bit ARM64), intended for AML integration.

## Planned features

- Adjustable snowfall density.
- Gradual snow accumulation on roads, dirt roads, vegetation, buildings, and vehicles.
- Vehicle tire tracks through accumulated snow.
- Performance-conscious simulation and rendering.
- In-game GUI controls.

## Build status

This repository contains an initial native simulation core and an Android ARM64 build workflow. The produced `libPhysicalSnowCore.so` is a **development core library, not an installable AML plugin**.

A game-ready release still requires the matching AML SDK headers/API, GTA SA 2.10 ARM64 hooks, rendering integration, GUI integration, and testing on the target game/device.

## Build

1. Open the **Actions** tab.
2. Select **Build Android ARM64 core**.
3. Press **Run workflow**.
4. Download the artifact named `PhysicalSnowCore-android-arm64` after the run succeeds.

GitHub Actions downloads the Android NDK on its hosted runner; no local NDK upload is required.
