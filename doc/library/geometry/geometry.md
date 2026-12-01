# Geometry

## Deterministic angle directions

`Angle::GetPointDeterministic(distance)` evaluates the exact 16-bit angle using
fixed binary64 arithmetic. `SinDeterministic()` and `CosDeterministic()` expose
the corresponding unit components. Zero points upward, matching `GetPoint`.
The existing `Sin`, `Cos`, `Tan`, and `GetPoint` methods retain their behavior.

Exact cross-host reproducibility requires IEEE binary64, round-to-nearest,
floating-point contraction disabled (`-ffp-contract=off`), and no fast-math.
The portability regression compares all 65,536 angles between native and wasm32.

## Portable bodies and native drawings

`SurfaceBody` and `PhysicsBody` provide explicit `SerializePortable` methods;
see the serialization guide for activity handling and wire-format boundaries.
`emp/geometry/svg_utils.hpp` draws square/hex grids from a style callback and
wrapped circles from numeric world geometry. It uses native `emp::SVG` documents
and has no dependency on a browser or a specific population implementation.
