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
- Static winter base coating is now separate from snowfall accumulation: detected exposed surfaces render snow immediately, even when falling particles are disabled.
- Time-sliced collision sampling now scans a 9x9 local grid (16 vertical rays per 0.25-second update) and samples side-facing prop surfaces in eight directions at two height bands.
- Surface patches are smaller to reduce spill-over on narrow props; the pool remains bounded at 2,048 surfaces.
- Rendering distance now follows GTA's live far-clip setting (`CDraw::ms_fFarClipZ`) instead of a fixed 55m radius.
- Vertical collision queries originate above the camera and stop at the first collision, so overhead bridges/roofs can occlude the ground below them.
- RenderWare snow surface overlay is drawn at frame end; memory and collision work remain bounded.

## Important limitations

This is still an integration prototype, not proof of complete city coverage. The new base coating only covers collision surfaces discovered around the active camera; it does not yet blanket every map polygon. Small props, fences, traffic lights, complex facades, tree canopies, and vehicles need broader object/geometry coverage. The current vertical first-hit query helps keep ground under bridges and roofs uncoated, but canopy-level occlusion is not yet fully classified. The texture improves the appearance of patches but does not replace reliable surface discovery.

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
