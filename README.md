# Physical Snow — GTA San Andreas Android

**Author: Damz**

Target: GTA SA Android 2.10 ARM64 with AML.

## Project layout

```
DamzMods/
└── PhysicalSnow/
    ├── README.txt
    └── Textures/
        └── snow_surface.jpg
```

The runtime texture path is resolved from AML's Android game-files directory:
`<game files>/DamzMods/PhysicalSnow/Textures/snow_surface.jpg`

## Current implementation

- AML plugin scaffold and ImGui controls.
- Screen-space snowfall with a fixed particle pool and density/size/wind controls.
- Fixed-memory 3D snow-depth cache.
- Static winter base coating is separate from snowfall accumulation: discovered exposed surfaces can render snow even when falling particles are disabled.
- Ground sampling now uses a 17x17 grid with 1.25m spacing and a center-out spiral, prioritizing the player's immediate ground instead of spending the first updates at the edge of the scan area. It processes 24 vertical collision queries per 0.20-second update.
- The surface patch pool is bounded at 1,024 entries; patch width is sized to overlap neighboring ground samples more consistently.
- Render distance for the overlay is capped at 110m to control mobile GPU cost.
- Texture loading retries periodically if Android game files are not mounted or the asset is temporarily unavailable; snow geometry can still render as a plain fallback when the texture is missing.
- Vertical collision queries originate above the player and stop at the first collision, helping overhead bridges/roofs occlude the ground below them.
- RenderWare snow surface overlay is drawn at frame end; memory and collision work remain bounded.

## Important limitations

This remains an integration prototype, not proof of complete city coverage. The current pass prioritizes ground and upward-facing collision surfaces near the player; it is not yet a RenderWare material callback that modifies every world material. Small props, fences, traffic lights, complex facades, tree canopies, and vehicles still need dedicated geometry/material coverage. Overhead first-hit collision helps protect ground under bridges and roofs, but canopy occlusion is not fully classified. A true winter TXD/material replacement layer is a separate follow-up stage.

Contact response now uses local collision checks around the player's moving feet and the four estimated tire contact paths. Contact compresses only nearby upward-facing snow patches; compression recovers slowly and is rendered as a locally thinner/darker coating. This is a first contact-response pass, not yet full powder-particle displacement or vehicle-body snow interaction. Weather storms remain deferred.

## Installing the texture asset

Copy the included `DamzMods` folder into:

`Android_unprotected/data/com.rockstargames.gtasa/files/`

The final path must be:

`Android_unprotected/data/com.rockstargames.gtasa/files/DamzMods/PhysicalSnow/Textures/snow_surface.jpg`

Keep the directory and filename unchanged.

## Build

Use GitHub Actions workflow **Build Physical Snow AML ARM64** on branch `aml-plugin-integration`.

The workflow publishes two artifacts:
- `PhysicalSnow-AML-Android-2.10-ARM64` — plugin library.
- `PhysicalSnow-DamzMods-Assets` — the required external texture folder.

A successful compile does not by itself confirm in-game loading or visual coverage. Check the AML log for the message confirming that the snow texture loaded.
