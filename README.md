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
- Time-sliced collision sampling for upward-facing world surfaces and a small horizontal sample fan for side-facing surfaces.
- RenderWare snow surface overlay using a tiled diffuse texture.
- Surface overlay is drawn at frame end so later object rendering does not overwrite the overlay.
- Surface patch storage and collision sampling are bounded to limit CPU and memory use.

## Important limitations

This is an integration prototype, not yet proof of complete city coverage. Collision sampling is local to the active camera and sparse; it cannot guarantee every road polygon, facade, roof, tree branch, or vehicle receives snow. Tree canopies and complex geometry need a dedicated geometry/material pass. The texture improves the appearance of patches but does not replace reliable surface discovery.

Tire tracks, footprints, vehicle coverage, and weather storms are not part of this surface-coverage milestone and remain deferred until the basic surface overlay is visually verified in game.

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
