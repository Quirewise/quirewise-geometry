# Quirewise Geometry 0.1 public API

Header: `quirewise/geometry/geometry.h`. Library target:
`Quirewise::Geometry`. Version `0.1.0`, ABI `1`.

## General rules

- The library is pure C11, has no dependencies beyond libc/libm, allocates no
  memory, performs no I/O, and has no mutable global state.
- All functions are reentrant and may be called concurrently.
- Inputs are borrowed for the call only. Outputs are caller-owned values or
  caller-provided pointers.
- On failure a function returns a non-zero `QwgStatus` and leaves output
  parameters unchanged unless stated. `qwg_rect_intersection` uses `0` for no
  non-empty overlap; callers test the boolean result, not a status.
- `qwg_status_name` never returns NULL. Numeric status codes are stable in
  ABI 1; unknown enum values return `"geometry/unknown"`.

| Status | Name | Meaning |
|---|---|---|
| `QWG_OK` | `ok` | Success |
| `QWG_E_INVALID_ARGUMENT` | `geometry/invalid_argument` | NULL/out-of-domain argument |
| `QWG_E_NONFINITE` | `geometry/nonfinite` | NaN/infinity input or non-finite result |
| `QWG_E_DEGENERATE` | `geometry/degenerate` | Matrix determinant is exactly zero |
| `QWG_E_LIMIT` | `geometry/limit` | Reserved for an explicit domain limit |

## Rectangles

`QwgRect` stores `x0, y0, x1, y1`. `qwg_rect_normalize` swaps inverted axes so
`x0 <= x1` and `y0 <= y1`; it preserves an already normalized rectangle
bit-for-bit. `qwg_rect_width` and `qwg_rect_height` require finite, normalized
input. `qwg_rect_intersection` returns 1 and writes the non-empty finite
intersection only when both normalized rectangles overlap; it returns 0 and
leaves `out` untouched otherwise.

## Matrices and curves

`QwgMatrix` follows `x' = a*x + c*y + e`, `y' = b*x + d*y + f`.

- `qwg_matrix_identity`, `qwg_matrix_translate`, `qwg_matrix_scale` and
  `qwg_matrix_rotate` construct matrices. Positive rotation is
  counter-clockwise in y-up space; angle is degrees.
- `qwg_matrix_multiply(left, right, out)` writes `left * right` in row-vector
  order: apply `left` first, then `right`. All inputs and the result must be
  finite.
- `qwg_matrix_apply_point(matrix, x, y, out)` validates finite inputs and
  result. `qwg_matrix_inverse` returns `QWG_E_DEGENERATE` for determinant zero
  and does not modify `out`. All outputs are computed in temporaries first.
- `qwg_point_lerp` uses `a + (b-a)*t` and permits extrapolation. Quadratic and
  cubic curves use repeated linear interpolation (de Casteljau) at a finite
  `t`. Endpoints return the corresponding control points exactly.

## Page, display and device mapping

`QwgPageInfo` is the format-neutral geometry input: a raw user-space
`crop_box` with `x1 > x0`, `y1 > y0`; an authored clockwise rotation in
degrees; and a `/UserUnit` in `(0, 1e6]`. Rotation is reduced modulo 360 and
must be a multiple of 90.

User space is y-up before rotation. Display space is top-left origin, y-down,
in points after user-unit scaling. With crop lower-left `(cx0, cy0)`, upper
right `(cx1, cy1)`, `u=(x-cx0)*U`, `v=(cy1-y)*U`, `W0=(cx1-cx0)*U`,
`H0=(cy1-cy0)*U`:

| Rotation | Display point | Display page size |
|---:|---|---|
| 0 | `(u, v)` | `(W0, H0)` |
| 90 | `(H0-v, u)` | `(H0, W0)` |
| 180 | `(W0-u, H0-v)` | `(W0, H0)` |
| 270 | `(v, W0-u)` | `(H0, W0)` |

`qwg_display_mapping_init` validates the page and takes an optional display
viewport clipped to the display page. `NULL` selects the full page. A clipped
viewport must stay non-empty. `scale` is finite pixels per display point and
`mirror_x`/`mirror_y` are exactly 0 or 1. Device dimensions are
`ceil(viewport_extent * scale)` and must fit positive `int`.

Device mapping subtracts the (possibly mirrored) viewport origin, then
multiplies by scale. `qwg_display_mapping_tile` chooses an integer rectangle
`[x0,x1) x [y0,y1)` inside the device extent and yields the mapping whose
device point is `full_device - (x0,y0)`. Row bands are the special case
`x0=0, x1=width`.

`qwg_display_mapping_device_center_to_user` back-projects pixel centre
`(px+0.5, py+0.5)` and rejects out-of-range integer pixel indices. The four
matrix accessors are whole-space affine matrices valid for sub-viewports.
Round-trip points and matrices are covered by tests; display mapping formulas
are bit-for-bit compatible with the PDF implementation they replace.

## Versioning

`qwg_version_number()` returns `0x000100`; `qwg_version_string()` returns
`"0.1.0"`; `qwg_abi_version()` returns `1`. Struct layout changes require an
ABI/version change and migration notes. Prototype 0.x releases do not promise
long-term source or binary compatibility.
