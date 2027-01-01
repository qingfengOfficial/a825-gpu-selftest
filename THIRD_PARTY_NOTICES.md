# Third-Party Notices

## AIO-Graphics-Test (scene shader ports)

- Project: AIO-Graphics-Test v2.5.1
- Author: The412Banner
- Source: https://github.com/The412Banner/AIO-Graphics-Test (commit `010df13`)
- License: Apache License 2.0 — full text in `LICENSE-AIO.txt`
- Copyright: Copyright (c) 2026 The412Banner

### What was reused

`A825GpuSelfTest` v4.0 ports six fullscreen procedural D3D11 pixel-shader scenes
from `src/cube_d3d11.c` of AIO-Graphics-Test into `src/shaders.hlsl`, adapting
only the constant-buffer and fullscreen-vertex conventions to this program's
`VSMain` + `Params` cbuffer, and prefixing helper symbols to avoid collisions:

| Scene | Ported entry point | Original shader |
|-------|--------------------|-----------------|
| 光线步进 | `PSRaymarch` | `kRaymarchHLSL` |
| 海洋渲染 | `PSOcean` | `kOcean2HLSL` |
| 分形灯泡 | `PSMandelbulb` | `kBulbHLSL` |
| 深空星云 | `PSNebula` | `kNebula2HLSL` |
| 太空行星 | `PSSpace` | `kSpaceHLSL` |
| 霓虹城市 | `PSCity` | `kCityHLSL` |

The surrounding application (Win32 GUI, task lifecycle, offscreen `PSCopy` path,
VRAM check, compatibility probe, 3D scene, logging, packaging) is this project's
own implementation; AIO-Graphics-Test's runner/ImGui interface is not used.
