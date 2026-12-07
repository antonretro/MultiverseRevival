# Credits: outside code and formulas

Multiverse Revival is a rebuild of neoarc's Mario Multiverse. This file lists outside code, data formats and formulas the
rebuild uses, with their licences.

## Wonder live 3D backgrounds (game/render/Backdrop3DGL.cpp, tools/wonder/)

- **SuperWonders** by BelmanteGu (MIT licence): the tone map of Super Mario Bros. Wonder's composite pass, the per-channel
  rational curve `y = (a x + b) / (c x + d)` in two pieces (x < 0.3: `0.356x / (0.3 - 0.2x)`; x >= 0.3:
  `(0.889x - 0.133) / (0.75x + 0.075)`), followed by an sRGB write (docs/HDR.md, tools/renodx_wonder.py). Used in the GL
  path's tone map pass (`kHdrFns` / `kToneFrag`) and its inverse `b3Unmap`.
- **Ryujinx** (MIT licence) shader translator: the player's own shader cache is translated to GLSL on the player's machine.
  No translated or adapted Wonder shader code is in this repository; `tools/wonder/wonder_shaders.py` (ours) adapts it
  next to the player's own .mvb3 file (bring-your-own).
- Published formulas the adapter uses to rebuild each program's literal pool (`wonder_shaders.const_block`):
  Brian Karis, "Real Shading in Unreal Engine 4" (SIGGRAPH 2013): the Schlick-Gaussian Fresnel fit (-5.55473, -6.98316);
  Krzysztof Narkowicz, "Analytical DFG Term for IBL" (2014): the environment BRDF polynomial coefficients;
  the GGX normal distribution (Walter et al. 2007).
- **SuperWonders** docs/nvn/SHADERS.md (MIT, BelmanteGu): the FSHA / BNSH container layout `tools/wonder/bfsha.py` (ours)
  follows to read the player's own shader archive (program per material, each stage's constant data). Nothing read from
  the archive is committed.
