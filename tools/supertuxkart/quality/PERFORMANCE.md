# STK FENIX quality tuning

The optional Labs renderer still uses RGB565, the CPU, the same framebuffer,
the same mip levels, 256x256 directional shadow map and depth-aware AA.
The original FAST rasterizer, PocketOS RC1 and Neverball remain unchanged.

- Normalize texture coordinates once, avoid modulo for adjacent texel taps,
  interpolate native RGB565 channels before normalization, and evaluate only
  alpha for shadow casters. Skip occluded shadow-map fragments before sampling.
- Project shadow coordinates per triangle instead of per fragment; use the
  existing perspective-correct interpolation planes.
- Reject planar interiors before color-based AA; retain the 70/15/15 kernel
  in integer RGB565. The rounding difference can be one channel unit.
- Increase diffuse sky fill; use two-sided diffuse and less shadow attenuation
  for alpha-tested vegetation. This is a fixed-function approximation, not PBR.

## Controlled native benchmark

Run from the checkout with absolute generated renderer directories:

```sh
sh tools/supertuxkart/quality/bench.sh /absolute/baseline/graphics/fenix /absolute/candidate/graphics/fenix
```

Baseline: renderer generated in source bundle for commit
`54d0da000abba8264ebb47afe0ce9da93cab4825`. Candidate: this tuning.
Same native host, GCC 14, -O3, 800x600, 40 measured frames per profile,
5 warm-up frames, two alternating baseline/candidate runs.

| Mode | Baseline ms/frame, mean | Candidate ms/frame, mean |
| --- | ---: | ---: |
| FAST | 22.26 | 21.69 |
| QUALITY | 57.09 | 38.18 |
| QUALITY+AA | 59.05 | 38.78 |

FAST framebuffer FNV-1a checksum unchanged: `3c34bb362647efb9`.
QUALITY+AA CPU render time reduced by about 34% (1.52x throughput).
This synthetic benchmark includes textured geometry, shadows and AA but
not game physics, JS canvas presentation, actual track complexity, or iPad
thermal behavior. No physical-device frame-rate guarantee is implied.
