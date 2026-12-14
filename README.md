# Physical Snow — GTA San Andreas Android

**Author: Damz**

Target: GTA SA Android 2.10 ARM64 with AML.

## Implemented prototype pieces
- AML plugin scaffold and ImGui in-game controls.
- Screen-space snowfall using a fixed particle pool.
- Adjustable snowfall density, flake size and wind.
- Random snowstorm cycle: calm interval, wind-up warning, variable-intensity storm, and gradual fade-out.
- In-game controls for random storm toggle, frequency, and strength; storms reuse the fixed particle pool.
- Draggable translucent snowflake launcher.
- Fixed-memory spatial snow-depth cache (4096 cells, 1 world-unit grid).
- Camera-area world snow simulation is connected to the AML `processCameraEvent`; it updates a 14-world-unit radius around the active camera at a bounded 4 Hz cadence, using the GUI snowfall toggle and game timestep.
- Random storm intensity now also scales the internal world snow accumulation rate (clamped multiplier), not only the screen-space particle effect.
- Gradual accumulation/melting API and world-coordinate depth query.
- Tire-track compression accepts the width of each individual tire; call separately for each wheel path.
- Footprint compression uses independently supplied foot width, length and heading, so footprints need not use one fixed universal size.
- No external texture files are required by this prototype; particles and launcher are drawn procedurally.

## Current storm behavior
The random storm controller runs from the ImGui frame update and changes the existing screen-space snowfall density and wind. It does not yet change GTA world weather, visibility/fog, ambient audio, or physical snow accumulation. Storm timing and visual behavior require in-game testing on the target device.

## Remaining world integration
The camera-driven accumulation simulation now updates the internal snow-depth cache around the active camera, and the dynamic storm multiplier changes its accumulation rate. However, the cache is not yet rendered onto road/dirt-road geometry, trees, buildings, or vehicles. Visible tire tracks and footprints are also not connected to vehicle/ped movement. GTA ped models and vehicle wheel dimensions must be measured/read from their actual model data or runtime collision/wheel data and passed into the APIs. No fixed size is assumed for every vehicle or pedestrian. The model cache is bounded and not persistent across sessions. GTA ped models and vehicle wheel dimensions must be measured/read from their actual model data or runtime collision/wheel data and passed into the APIs. No fixed size is assumed for every vehicle or pedestrian. The model cache is bounded and not persistent across sessions.

## Build
Use the GitHub Actions workflow **Build Physical Snow AML ARM64** on branch `aml-plugin-integration`. A successful compile does not by itself confirm in-game loading or visual integration.
