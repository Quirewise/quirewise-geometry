#ifndef QUIREWISE_GEOMETRY_GEOMETRY_H
#define QUIREWISE_GEOMETRY_GEOMETRY_H

/*
 * Quirewise Geometry - dependency-free planar geometry, affine matrices,
 * quadratic/cubic Bezier evaluation and page/display/device mappings.
 *
 * Version 0.1.0, ABI 1. Pure C11; no allocator, no global state, no I/O and
 * no dependency on PDF, Core, Types or any other Quirewise package. Every
 * function is reentrant and thread-safe: it reads only its input arguments
 * and writes only caller-provided outputs. Outputs are unchanged on failure
 * unless stated otherwise.
 *
 * Coordinate conventions
 * - Points and rects are double precision. A rect may be normalized with
 *   qwg_rect_normalize(); display mapping requires x1 > x0 and y1 > y0.
 * - QwgMatrix uses the PDF row-vector convention:
 *     x' = a*x + c*y + e, y' = b*x + d*y + f.
 *   qwg_matrix_multiply(left, right) is "apply left, then right".
 * - Display coordinates have a top-left origin with y downward, in points
 *   after /UserUnit. Device coordinates are top-left pixel coordinates.
 * - Angles are degrees; positive matrix rotation is counter-clockwise in a
 *   y-up coordinate system.
 */

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(QUIREWISE_GEOMETRY_SHARED)
#    if defined(QUIREWISE_GEOMETRY_EXPORTS)
#      define QWG_API __declspec(dllexport)
#    else
#      define QWG_API __declspec(dllimport)
#    endif
#  else
#    define QWG_API
#  endif
#elif defined(__GNUC__) && defined(QUIREWISE_GEOMETRY_SHARED)
#  define QWG_API __attribute__((visibility("default")))
#else
#  define QWG_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define QWG_VERSION_MAJOR 0
#define QWG_VERSION_MINOR 1
#define QWG_VERSION_PATCH 0
#define QWG_VERSION_STRING "0.1.0"
#define QWG_ABI_VERSION 1u

typedef enum QwgStatus {
    QWG_OK = 0,
    QWG_E_INVALID_ARGUMENT = 1,
    QWG_E_NONFINITE = 2,
    QWG_E_DEGENERATE = 3,
    QWG_E_LIMIT = 4
} QwgStatus;

typedef struct QwgPoint {
    double x;
    double y;
} QwgPoint;

typedef struct QwgRect {
    double x0;
    double y0;
    double x1;
    double y1;
} QwgRect;

typedef struct QwgMatrix {
    double a;
    double b;
    double c;
    double d;
    double e;
    double f;
} QwgMatrix;

/* Returns a constant type name for every status value (including unknown). */
QWG_API const char *qwg_status_name(QwgStatus status);
QWG_API unsigned int qwg_version_number(void);
QWG_API const char *qwg_version_string(void);
QWG_API uint32_t qwg_abi_version(void);

/* --------------------------------------------------------------------- */
/* Rectangles, matrices and curves                                       */
/* --------------------------------------------------------------------- */

/* Swaps inverted axes so x0 <= x1 and y0 <= y1. Non-finite input is rejected. */
QWG_API QwgStatus qwg_rect_normalize(const QwgRect *in, QwgRect *out);
QWG_API QwgStatus qwg_rect_width(const QwgRect *rect, double *out_width);
QWG_API QwgStatus qwg_rect_height(const QwgRect *rect, double *out_height);
/* Returns 1 only for non-empty, finite, normalized overlap; 0 otherwise. */
QWG_API int qwg_rect_intersection(const QwgRect *a, const QwgRect *b,
                                  QwgRect *out);

/*
 * Small rectangle algebra on normalized, finite rectangles (x0<=x1 and
 * y0<=y1, as produced by qwg_rect_normalize):
 *   qwg_rect_union: smallest axis-aligned rectangle containing both a and b;
 *     returns OK. NULL pointer -> QWG_E_INVALID_ARGUMENT, non-finite
 *     coordinate -> QWG_E_NONFINITE, inverted rectangle ->
 *     QWG_E_INVALID_ARGUMENT; out is untouched on error and may alias a/b.
 *     Degenerate (point/line) rectangles are valid operands.
 *   qwg_rect_expand: out = [x0-dx, y0-dy, x1+dx, y1+dy] with finite dx,dy>=0
 *     (negative or non-finite growth -> INVALID_ARGUMENT/NONFINITE). Error
 *     also when in is inverted or non-finite; a result that overflows to a
 *     non-finite value -> QWG_E_NONFINITE. out may alias in, untouched on
 *     error.
 *   qwg_rect_contains_point: 1 when rect is finite and normalized, x and y
 *     are finite, and x0<=x<=x1 and y0<=y<=y1 (edges and corners are
 *     inside; a degenerate rectangle contains its own point). 0 otherwise
 *     (NULL, non-finite, inverted or outside); no output parameter.
 */
QWG_API QwgStatus qwg_rect_union(const QwgRect *a, const QwgRect *b,
                                 QwgRect *out);
QWG_API QwgStatus qwg_rect_expand(const QwgRect *in, double dx, double dy,
                                  QwgRect *out);
QWG_API int qwg_rect_contains_point(const QwgRect *rect, double x, double y);

QWG_API QwgMatrix qwg_matrix_identity(void);
QWG_API QwgMatrix qwg_matrix_translate(double tx, double ty);
QWG_API QwgMatrix qwg_matrix_scale(double sx, double sy);
/* Counter-clockwise angle in degrees in a y-up coordinate system. */
QWG_API QwgMatrix qwg_matrix_rotate(double degrees);
/* out = left * right: apply left first, then right (row-vector convention). */
QWG_API QwgStatus qwg_matrix_multiply(const QwgMatrix *left,
                                      const QwgMatrix *right,
                                      QwgMatrix *out);
QWG_API QwgStatus qwg_matrix_apply_point(const QwgMatrix *matrix, double x,
                                         double y, QwgPoint *out);
/*
 * Axis-aligned bounds of a transformed rectangle: transforms the four
 * corners of `rect` by `matrix` (same formula as qwg_matrix_apply_point,
 * x' = a*x + c*y + e, y' = b*x + d*y + f) and writes the smallest
 * axis-aligned rectangle containing them. matrix and rect must be finite and
 * rect normalized (x1>=x0, y1>=y0). NULL pointer -> QWG_E_INVALID_ARGUMENT;
 * non-finite matrix/rect entry or non-finite transformed corner ->
 * QWG_E_NONFINITE; inverted rect -> QWG_E_INVALID_ARGUMENT; out is untouched
 * on error and may alias rect. Rotation/shear return the enclosing AABB,
 * not a rotated quad; singular matrices are allowed (e.g. a scale of 0).
 */
QWG_API QwgStatus qwg_matrix_transform_rect(const QwgMatrix *matrix,
                                            const QwgRect *rect,
                                            QwgRect *out);
QWG_API QwgStatus qwg_matrix_inverse(const QwgMatrix *matrix, QwgMatrix *out);

/* Linear interpolation; t may be outside [0,1] for extrapolation. */
QWG_API QwgStatus qwg_point_lerp(const QwgPoint *a, const QwgPoint *b,
                                 double t, QwgPoint *out);
/*
 * Euclidean distance between two finite points: sqrt((b.x-a.x)^2 +
 * (b.y-a.y)^2), computed directly in double without hypot() rescaling.
 * Returns QWG_OK with *out_distance set (always >= 0; identical points give
 * +0) on success. NULL a, b or out_distance -> QWG_E_INVALID_ARGUMENT. A
 * non-finite coordinate in a or b, a non-finite difference, or overflow of
 * dx*dx + dy*dy (e.g. two coordinates around 1e308) -> QWG_E_NONFINITE;
 * out_distance is untouched on any error. Extremely small differences may
 * underflow to 0. Pure arithmetic, no allocation.
 */
QWG_API QwgStatus qwg_point_distance(const QwgPoint *a, const QwgPoint *b,
                                     double *out_distance);
/* Stable de Casteljau evaluation for a quadratic/cubic Bezier at finite t. */
QWG_API QwgStatus qwg_curve_quadratic_eval(const QwgPoint *p0,
                                           const QwgPoint *p1,
                                           const QwgPoint *p2, double t,
                                           QwgPoint *out);
QWG_API QwgStatus qwg_curve_cubic_eval(const QwgPoint *p0,
                                       const QwgPoint *p1,
                                       const QwgPoint *p2,
                                       const QwgPoint *p3, double t,
                                       QwgPoint *out);

/*
 * Tight axis-aligned bounds of the whole quadratic/cubic Bezier segment:
 * endpoints plus every interior extremum where the derivative of either
 * coordinate vanishes (root of a linear/quadratic equation; extrema are
 * evaluated with the stable de Casteljau routine above). The result is a
 * normalized rectangle (x0<=x1, y0<=y1) containing the curve, which can be
 * smaller than the control-point hull. NULL arguments return
 * QWG_E_INVALID_ARGUMENT; non-finite control points (or a non-finite
 * extremum/evaluation) return QWG_E_NONFINITE; *out is written only on
 * success. A degenerate point or straight curve is valid and returns the
 * corresponding zero-area/flat rectangle.
 */
QWG_API QwgStatus qwg_curve_quadratic_bounds(const QwgPoint *p0,
                                             const QwgPoint *p1,
                                             const QwgPoint *p2,
                                             QwgRect *out);
QWG_API QwgStatus qwg_curve_cubic_bounds(const QwgPoint *p0,
                                         const QwgPoint *p1,
                                         const QwgPoint *p2,
                                         const QwgPoint *p3, QwgRect *out);

/*
 * Interior parameter values t in (0,1) where the derivative of the curve
 * vanishes on at least one axis (x'(t)==0 or y'(t)==0): the candidates for
 * axis-aligned extrema used by qwg_curve_*_bounds. Quadratic: at most 2
 * values, cubic: at most 4; written to t_out ascending, with exact duplicate
 * values (same extremum on both axes) reported once. out_count is required
 * and receives the count. t_out may be NULL to query only; otherwise it
 * must have room for 2 (quadratic) / 4 (cubic) doubles. Returns OK.
 * Non-finite control points -> QWG_E_NONFINITE; NULL control point or
 * out_count -> QWG_E_INVALID_ARGUMENT; out_count/t_out stay untouched on
 * those errors. A straight/monotone curve or a single point has no interior
 * extreme and returns OK with count 0. Axis derivative coefficients whose
 * magnitude is <= 1e-12 * (sum of absolute control-point deltas on that
 * axis) are treated as zero exactly as in the bounds functions (so a
 * numerically linear/degenerate axis contributes no extrema); double roots
 * and a slightly negative discriminant are handled by the same formulas as
 * the bounds functions. No allocation; the values are only candidate
 * parameters (the caller evaluates/splits at them).
 */
QWG_API QwgStatus qwg_curve_quadratic_extrema(const QwgPoint *p0,
                                              const QwgPoint *p1,
                                              const QwgPoint *p2,
                                              double t_out[2],
                                              size_t *out_count);
QWG_API QwgStatus qwg_curve_cubic_extrema(const QwgPoint *p0,
                                          const QwgPoint *p1,
                                          const QwgPoint *p2,
                                          const QwgPoint *p3,
                                          double t_out[4], size_t *out_count);

/*
 * de Casteljau subdivision of one quadratic/cubic Bezier at finite t.
 * left[0..2]/left[0..3] and right[0..2]/right[0..3] receive the control
 * points of the sub-curves covering [0,t] and [t,1]; both share the split
 * point (left[n] == right[0]). For any finite t outside [0,1] the formulas
 * still define extrapolated sub-curves (left(u)=original(t*u) etc.). NULL
 * arguments return QWG_E_INVALID_ARGUMENT; non-finite control points or t,
 * or a non-finite intermediate/result, return QWG_E_NONFINITE and leave both
 * output arrays untouched. The inputs may alias the output arrays; left and
 * right themselves must not overlap. No allocation.
 */
QWG_API QwgStatus qwg_curve_quadratic_split(const QwgPoint *p0,
                                            const QwgPoint *p1,
                                            const QwgPoint *p2, double t,
                                            QwgPoint left[3],
                                            QwgPoint right[3]);
QWG_API QwgStatus qwg_curve_cubic_split(const QwgPoint *p0,
                                        const QwgPoint *p1,
                                        const QwgPoint *p2,
                                        const QwgPoint *p3, double t,
                                        QwgPoint left[4], QwgPoint right[4]);

/*
 * Adaptive flattening of one quadratic/cubic Bezier into a polyline.
 * The polyline starts at p0, ends at the last control point, and each of
 * its chords approximates a de Casteljau sub-curve that is flat enough that
 * every control point of the sub-curve lies within `tolerance` of the chord
 * line (degenerate chords measure distance to p0). The curve therefore
 * stays within `tolerance` of the polyline; the subdivision is midpoint
 * binary and the segment count is sufficient, not minimal. tolerance must
 * be finite and > 0 (non-finite -> QWG_E_NONFINITE, <=0 ->
 * QWG_E_INVALID_ARGUMENT). Subdivision stops at depth 20; a tolerance too
 * small to become flat by then (e.g. 1e-300) returns QWG_E_LIMIT.
 *
 * Output semantics: with out==NULL the call only counts and writes the
 * required point count (>=2) to *out_count, returning QWG_OK. With out!=NULL
 * and capacity < required, nothing is written, *out_count receives the
 * required count and QWG_E_LIMIT is returned. Otherwise the points are
 * written in curve order (start, then each leaf end) and *out_count is the
 * count. *out_count is required and is untouched on argument/non-finite
 * errors. Inputs may alias `out` (they are copied before any write); no
 * allocation. A point or straight curve yields just {p0, pEnd}.
 */
QWG_API QwgStatus qwg_curve_quadratic_flatten(const QwgPoint *p0,
                                              const QwgPoint *p1,
                                              const QwgPoint *p2,
                                              double tolerance, QwgPoint *out,
                                              size_t capacity,
                                              size_t *out_count);
QWG_API QwgStatus qwg_curve_cubic_flatten(const QwgPoint *p0,
                                          const QwgPoint *p1,
                                          const QwgPoint *p2,
                                          const QwgPoint *p3, double tolerance,
                                          QwgPoint *out, size_t capacity,
                                          size_t *out_count);

/*
 * Elliptical arc: point(angle) = center + R(rotation) * (rx*cos(angle),
 * ry*sin(angle)). rotation_degrees rotates the ellipse's x axis from the
 * page x axis; start_degrees is the starting parameter angle (0 = the
 * ellipse's +x axis) and sweep_degrees is the signed swept parameter
 * (positive counter-clockwise in the formula above, negative clockwise;
 * |sweep| >= 360 is the full ellipse). rx and ry must be >= 0.
 */
typedef struct QwgEllipseArc {
    double cx, cy;
    double rx, ry;
    double rotation_degrees;
    double start_degrees;
    double sweep_degrees;
} QwgEllipseArc;
/*
 * Exact axis-aligned bounds of an elliptical arc: writes the smallest
 * axis-aligned rectangle containing the arc to out. The bounds are taken
 * over the two arc endpoints and those of the four ellipse axis extrema
 * (x and y are each extremal twice per turn) that lie inside the swept
 * parameter range; a full ellipse (|sweep|>=360) includes all four extrema.
 * NULL arc/out or a negative radius -> QWG_E_INVALID_ARGUMENT; any
 * non-finite field or non-finite evaluated point -> QWG_E_NONFINITE; out is
 * untouched on error. Zero radii are allowed (the arc degenerates to a
 * segment or a point). The ellipse is not stroked/widened: this is the
 * bounds of the center-line arc itself. No allocation.
 */
QWG_API QwgStatus qwg_arc_bounds(const QwgEllipseArc *arc, QwgRect *out);
/*
 * Uniform-parameter polyline approximation of the same elliptical arc.
 * tolerance is the requested chord-error bound in page units and must be
 * finite and > 0. With r_max = max(rx, ry), S = min(|sweep|, 360) in radians,
 * the segment count is n = max(1, ceil(S * sqrt(r_max / (8*tolerance)))) and
 * the required point count is n + 1 (the starting point plus one endpoint per
 * segment); a zero sweep needs exactly one point. The chord error of each
 * segment is at most r_max * (S/n)^2 / 8 <= tolerance (using the arc's
 * second-derivative bound). out_count is required. out==NULL only queries:
 * *out_count receives the required count and QWG_OK is returned. Otherwise,
 * if capacity < required nothing is written, *out_count receives the
 * required count and QWG_E_LIMIT is returned; with enough capacity the
 * points are written in arc order (start first, then one per segment) and
 * *out_count is the count. If the required count cannot be represented in
 * size_t, *out_count is set to SIZE_MAX and QWG_E_LIMIT is returned.
 * NULL arc/out_count, a negative radius or a non-finite/non-positive
 * tolerance -> QWG_E_INVALID_ARGUMENT; non-finite arc fields ->
 * QWG_E_NONFINITE (out_count untouched for these errors); a non-finite
 * evaluated point while writing returns QWG_E_NONFINITE (a prefix may have
 * been written). Full ellipses (|sweep|>=360) are flattened over 360 degrees
 * only. No allocation.
 */
QWG_API QwgStatus qwg_arc_flatten(const QwgEllipseArc *arc, double tolerance,
                                  QwgPoint *out, size_t capacity,
                                  size_t *out_count);
/*
 * Point on an elliptical arc at parameter angle `degrees`
 * (center + R(rotation) * (rx*cos t, ry*sin t), t = degrees in radians). The
 * angle is any finite value (periodic, not normalized to [0,360)).
 * NULL arc/out or a negative radius -> QWG_E_INVALID_ARGUMENT; a non-finite
 * arc field, non-finite degrees or non-finite computed point ->
 * QWG_E_NONFINITE. out is untouched on error. Zero radii are allowed.
 */
QWG_API QwgStatus qwg_arc_point(const QwgEllipseArc *arc, double degrees,
                                QwgPoint *out);
/*
 * Unnormalized derivative of the same parameterization with respect to the
 * parameter t in radians, written as a vector (dx/dt, dy/dt) in page units:
 * x' = -rx*sin(t)*cos(rot) - ry*cos(t)*sin(rot), y' = -rx*sin(t)*sin(rot) +
 * ry*cos(t)*cos(rot). (0,0) for a fully degenerate arc (rx==ry==0). The
 * vector is not normalized and its magnitude varies along an ellipse; NULL
 * arc/out, a negative radius or non-finite degrees/arc fields have the same
 * error codes as qwg_arc_point, and out is untouched on error.
 */
QWG_API QwgStatus qwg_arc_tangent(const QwgEllipseArc *arc, double degrees,
                                  QwgPoint *out);
/*
 * Inverse of qwg_arc_point's parameterization by normalized coordinates:
 * for `point`, let (dx,dy) = point - center, (u,v) = R(-rotation)*(dx,dy),
 * then *out_degrees = atan2(v/ry, u/rx) in degrees, in (-180, 180].
 * The point need not lie on the ellipse or inside the swept range; every
 * finite point (except the center, which gives 0) maps to its ellipse-
 * parameter angle in this normalized sense. Requires rx > 0 and ry > 0:
 * NULL arc/out_degrees or rx/ry <= 0 -> QWG_E_INVALID_ARGUMENT; a non-finite
 * arc field (any of the 7, including start/sweep), non-finite point.x/y, or
 * a non-finite intermediate/result (dx, dy, u, v, u/rx, v/ry, angle) ->
 * QWG_E_NONFINITE; *out_degrees is untouched on error. No allocation.
 */
QWG_API QwgStatus qwg_arc_angle_at_point(const QwgEllipseArc *arc,
                                         QwgPoint point,
                                         double *out_degrees);

/* --------------------------------------------------------------------- */
/* Page / display / device mapping                                       */
/* --------------------------------------------------------------------- */

typedef struct QwgPageInfo {
    QwgRect crop_box;     /* raw user-space box, x1 > x0 and y1 > y0 */
    int32_t rotation;     /* clockwise /Rotate multiple of 90 degrees */
    double user_unit;     /* /UserUnit, finite > 0 and <= 1e6 */
} QwgPageInfo;

typedef struct QwgDisplayMapping {
    QwgRect crop_box;     /* raw user-space CropBox */
    int32_t rotation;     /* normalized to 0, 90, 180 or 270 */
    double user_unit;
    double page_width;    /* display page width in display points */
    double page_height;   /* display page height in display points */
    QwgRect viewport;     /* display-space viewport clipped to the page */
    double scale;         /* device pixels per display point, finite > 0 */
    int mirror_x;         /* 0/1: mirror viewport left <-> right */
    int mirror_y;         /* 0/1: mirror viewport top <-> bottom */
    int width;            /* ceil(viewport width * scale) */
    int height;           /* ceil(viewport height * scale) */
} QwgDisplayMapping;

/*
 * Builds a mapping from user space to a device viewport. `viewport` is in
 * display points (top-left origin, y down) and is clipped to the display
 * page. NULL selects the whole page. A zero-size or wholly clipped viewport
 * is invalid. Rotation is normalized modulo 360; an angle that is not a
 * multiple of 90 is invalid. Device extents must fit in positive int.
 */
QWG_API QwgStatus qwg_display_mapping_init(const QwgPageInfo *page_info,
                                           const QwgRect *viewport,
                                           double scale, int mirror_x,
                                           int mirror_y,
                                           QwgDisplayMapping *out);

/* Point transforms; outputs may alias inputs. All outputs unchanged on error. */
QWG_API QwgStatus qwg_display_mapping_user_to_display(
    const QwgDisplayMapping *m, double ux, double uy, double *dx, double *dy);
QWG_API QwgStatus qwg_display_mapping_display_to_user(
    const QwgDisplayMapping *m, double dx, double dy, double *ux, double *uy);
QWG_API QwgStatus qwg_display_mapping_user_to_device(
    const QwgDisplayMapping *m, double ux, double uy, double *px, double *py);
QWG_API QwgStatus qwg_display_mapping_device_to_user(
    const QwgDisplayMapping *m, double px, double py, double *ux, double *uy);
/* Device pixel centre (px + 0.5, py + 0.5) to user space; in-bounds only. */
QWG_API QwgStatus qwg_display_mapping_device_center_to_user(
    const QwgDisplayMapping *m, int px, int py, double *ux, double *uy);

/* Whole-space affine matrices derived from the mapping. */
QWG_API QwgMatrix qwg_display_mapping_user_to_display_matrix(
    const QwgDisplayMapping *m);
QWG_API QwgMatrix qwg_display_mapping_display_to_user_matrix(
    const QwgDisplayMapping *m);
QWG_API QwgMatrix qwg_display_mapping_user_to_device_matrix(
    const QwgDisplayMapping *m);
QWG_API QwgMatrix qwg_display_mapping_device_to_user_matrix(
    const QwgDisplayMapping *m);

/* Integer device rectangle [x0,x1) x [y0,y1) -> tile-local mapping. */
QWG_API QwgStatus qwg_display_mapping_tile(const QwgDisplayMapping *m,
                                           int x0, int y0, int x1, int y1,
                                           QwgDisplayMapping *out);
/* 1 when the user point is inside the raw CropBox, inclusive. */
QWG_API int qwg_display_mapping_user_in_page(const QwgDisplayMapping *m,
                                             double ux, double uy);
/* 1 when the continuous device point is in [0,width] x [0,height]. */
QWG_API int qwg_display_mapping_device_in_bounds(const QwgDisplayMapping *m,
                                                 double px, double py);

#ifdef __cplusplus
}
#endif

#endif /* QUIREWISE_GEOMETRY_GEOMETRY_H */
