# Quirewise Geometry

Quirewise Geometry is the dependency-free C11 planar geometry library of the
Quirewise document stack. It owns rectangles, affine matrices, quadratic and
cubic Bezier evaluation with tight axis-aligned bounds, interior axis-extrema
parameters, de Casteljau subdivision and adaptive polyline flattening;
rectangle normalize/width/height/intersection plus union, expand and
inclusive point containment and axis-aligned bounds of matrix-transformed
rectangles; exact axis-aligned bounds of rotated elliptical arcs (endpoints
plus axis extrema inside the swept parameter range) and a uniform-parameter
chord-error-bounded polyline flattening of those arcs, with direct point and
unnormalized-tangent evaluation at any parameter angle, an inverse
angle-at-point lookup through the ellipse's normalized coordinates and the
Euclidean distance between two finite points; and exact page/display/device
mapping. It does not
link Quirewise Core, Types, IR, PDF, a codec, or any third-party project.

**Version** `0.1.0`, ABI `1`, Apache-2.0 License. Interfaces are
implemented and tested; this is not a 1.0 compatibility commitment.

## Quick start

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix /some/empty/prefix
```

Pass `-DQUIREWISE_GEOMETRY_BUILD_SHARED=ON` for a shared library. External
consumers use the installed CMake package:

```cmake
find_package(QuirewiseGeometry CONFIG REQUIRED)
target_link_libraries(app PRIVATE Quirewise::Geometry)
```

```c
#include "quirewise/geometry/geometry.h"

QwgMatrix matrix = qwg_matrix_translate(72.0, 36.0);
QwgPoint point;
if (qwg_matrix_apply_point(&matrix, 1.0, 2.0, &point) != QWG_OK) {
    return 1;
}
```

## Contract summary

- Every function is reentrant and thread-safe. There is no allocator, global
  state, file access, or hidden ownership.
- Status values are `QWG_OK` and stable non-zero errors. Outputs are left
  unchanged on failure unless explicitly documented.
- Matrices use the PDF row-vector convention. `qwg_matrix_multiply(left,
  right)` applies `left` first, then `right`.
- Display mapping handles arbitrary crop boxes, `/UserUnit`, clockwise
  rotations normalised modulo 360, clipped fractional viewports, mirrors,
  tile-local device mappings, pixel-centre back projection, and point/matrix
  consistency.

See [docs/API.md](docs/API.md) for the full public contract and
[CHANGELOG.md](CHANGELOG.md) for this release.

## Build options

| Option | Default | Effect |
|---|---|---|
| `QUIREWISE_GEOMETRY_BUILD_SHARED` | `OFF` | Build `quirewise_geometry` as a shared library |
| `QUIREWISE_GEOMETRY_WARNINGS_AS_ERRORS` | `OFF` | Treat warnings as errors |
| `QUIREWISE_GEOMETRY_BUILD_EXAMPLES` | `OFF` | Build `examples/quickstart.c` |

## Tests

`geometry_test.c` covers constants, rectangles, matrix composition/inverse,
Bezier evaluation, all four rotations, user-unit scaling, fractional
viewports, both mirror axes, tile/full identity, bounds, invalid and
non-finite arguments, and unchanged outputs on failure. `cpp_test.cpp` checks
C++ inclusion. `install_consumer.cmake` installs into a fresh prefix, rejects
unrelated Quirewise libraries, then builds and runs external C11 and C++11
consumers through `find_package(QuirewiseGeometry CONFIG REQUIRED)`.

## Attribution

Quirewise Geometry is licensed under [Apache-2.0](LICENSE). Earlier Quirewise code retains the following notice.

```text
MIT License

Copyright (c) 2026 Quirewise contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
