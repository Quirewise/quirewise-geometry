/*
 * Self-contained geometry implementation extracted from the PDF display
 * mapping formulas plus general affine and Bezier primitives.  The display
 * mapping operations deliberately keep the same arithmetic order as the PDF
 * implementation they replace so the old/new differential is bit-identical.
 */
#include "quirewise/geometry/geometry.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static QwgStatus geom_invalid(void) {
    return QWG_E_INVALID_ARGUMENT;
}

static int geom_finite(double value) {
    /* Plain comparisons avoid the MinGW fpclassify() generic macro, whose
     * unchosen float branch triggers -Wfloat-conversion under -Werror. */
    return value == value && value <= DBL_MAX && value >= -DBL_MAX;
}

static int geom_finite_point(const QwgPoint *p) {
    return p != NULL && geom_finite(p->x) && geom_finite(p->y);
}

static int geom_finite_matrix(const QwgMatrix *m) {
    return m != NULL && geom_finite(m->a) && geom_finite(m->b) &&
           geom_finite(m->c) && geom_finite(m->d) && geom_finite(m->e) &&
           geom_finite(m->f);
}

const char *qwg_status_name(QwgStatus status) {
    switch (status) {
    case QWG_OK:
        return "ok";
    case QWG_E_INVALID_ARGUMENT:
        return "geometry/invalid_argument";
    case QWG_E_NONFINITE:
        return "geometry/nonfinite";
    case QWG_E_DEGENERATE:
        return "geometry/degenerate";
    case QWG_E_LIMIT:
        return "geometry/limit";
    default:
        return "geometry/unknown";
    }
}

unsigned int qwg_version_number(void) {
    return (QWG_VERSION_MAJOR << 16) | (QWG_VERSION_MINOR << 8) |
           QWG_VERSION_PATCH;
}

const char *qwg_version_string(void) {
    return QWG_VERSION_STRING;
}

uint32_t qwg_abi_version(void) {
    return QWG_ABI_VERSION;
}

QwgStatus qwg_rect_normalize(const QwgRect *in, QwgRect *out) {
    QwgRect result;
    if (in == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite(in->x0) || !geom_finite(in->y0) ||
        !geom_finite(in->x1) || !geom_finite(in->y1)) {
        return QWG_E_NONFINITE;
    }
    result = *in;
    if (result.x0 > result.x1) {
        double swap = result.x0;
        result.x0 = result.x1;
        result.x1 = swap;
    }
    if (result.y0 > result.y1) {
        double swap = result.y0;
        result.y0 = result.y1;
        result.y1 = swap;
    }
    *out = result;
    return QWG_OK;
}

static QwgStatus geom_rect_extent(const QwgRect *rect, double *out,
                                  int want_height) {
    double extent;
    if (rect == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite(rect->x0) || !geom_finite(rect->y0) ||
        !geom_finite(rect->x1) || !geom_finite(rect->y1)) {
        return QWG_E_NONFINITE;
    }
    extent = want_height ? rect->y1 - rect->y0 : rect->x1 - rect->x0;
    if (extent < 0.0) {
        return geom_invalid();
    }
    *out = extent;
    return QWG_OK;
}

QwgStatus qwg_rect_width(const QwgRect *rect, double *out_width) {
    return geom_rect_extent(rect, out_width, 0);
}

QwgStatus qwg_rect_height(const QwgRect *rect, double *out_height) {
    return geom_rect_extent(rect, out_height, 1);
}

int qwg_rect_intersection(const QwgRect *a, const QwgRect *b, QwgRect *out) {
    QwgRect result;
    if (a == NULL || b == NULL || out == NULL || !geom_finite(a->x0) ||
        !geom_finite(a->y0) || !geom_finite(a->x1) || !geom_finite(a->y1) ||
        !geom_finite(b->x0) || !geom_finite(b->y0) || !geom_finite(b->x1) ||
        !geom_finite(b->y1) || a->x1 < a->x0 || a->y1 < a->y0 ||
        b->x1 < b->x0 || b->y1 < b->y0) {
        return 0;
    }
    result.x0 = a->x0 > b->x0 ? a->x0 : b->x0;
    result.y0 = a->y0 > b->y0 ? a->y0 : b->y0;
    result.x1 = a->x1 < b->x1 ? a->x1 : b->x1;
    result.y1 = a->y1 < b->y1 ? a->y1 : b->y1;
    if (!(result.x1 > result.x0) || !(result.y1 > result.y0)) {
        return 0;
    }
    *out = result;
    return 1;
}

static int geom_rect_normalized(const QwgRect *rect) {
    return geom_finite(rect->x0) && geom_finite(rect->y0) &&
           geom_finite(rect->x1) && geom_finite(rect->y1) &&
           rect->x1 >= rect->x0 && rect->y1 >= rect->y0;
}

QwgStatus qwg_rect_union(const QwgRect *a, const QwgRect *b, QwgRect *out) {
    QwgRect result;
    if (a == NULL || b == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite(a->x0) || !geom_finite(a->y0) || !geom_finite(a->x1) ||
        !geom_finite(a->y1) || !geom_finite(b->x0) || !geom_finite(b->y0) ||
        !geom_finite(b->x1) || !geom_finite(b->y1)) {
        return QWG_E_NONFINITE;
    }
    if (!geom_rect_normalized(a) || !geom_rect_normalized(b)) {
        return geom_invalid();
    }
    result.x0 = a->x0 < b->x0 ? a->x0 : b->x0;
    result.y0 = a->y0 < b->y0 ? a->y0 : b->y0;
    result.x1 = a->x1 > b->x1 ? a->x1 : b->x1;
    result.y1 = a->y1 > b->y1 ? a->y1 : b->y1;
    *out = result;
    return QWG_OK;
}

QwgStatus qwg_rect_expand(const QwgRect *in, double dx, double dy,
                          QwgRect *out) {
    QwgRect result;
    if (in == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite(in->x0) || !geom_finite(in->y0) ||
        !geom_finite(in->x1) || !geom_finite(in->y1) || !geom_finite(dx) ||
        !geom_finite(dy)) {
        return QWG_E_NONFINITE;
    }
    if (dx < 0.0 || dy < 0.0 || !geom_rect_normalized(in)) {
        return geom_invalid();
    }
    result.x0 = in->x0 - dx;
    result.y0 = in->y0 - dy;
    result.x1 = in->x1 + dx;
    result.y1 = in->y1 + dy;
    if (!geom_finite(result.x0) || !geom_finite(result.y0) ||
        !geom_finite(result.x1) || !geom_finite(result.y1)) {
        return QWG_E_NONFINITE;
    }
    *out = result;
    return QWG_OK;
}

int qwg_rect_contains_point(const QwgRect *rect, double x, double y) {
    if (rect == NULL || !geom_rect_normalized(rect) || !geom_finite(x) ||
        !geom_finite(y)) {
        return 0;
    }
    return x >= rect->x0 && x <= rect->x1 && y >= rect->y0 &&
           y <= rect->y1;
}

QwgMatrix qwg_matrix_identity(void) {
    QwgMatrix matrix;
    matrix.a = 1.0;
    matrix.b = 0.0;
    matrix.c = 0.0;
    matrix.d = 1.0;
    matrix.e = 0.0;
    matrix.f = 0.0;
    return matrix;
}

QwgMatrix qwg_matrix_translate(double tx, double ty) {
    QwgMatrix matrix = qwg_matrix_identity();
    matrix.e = tx;
    matrix.f = ty;
    return matrix;
}

QwgMatrix qwg_matrix_scale(double sx, double sy) {
    QwgMatrix matrix = qwg_matrix_identity();
    matrix.a = sx;
    matrix.d = sy;
    return matrix;
}

QwgMatrix qwg_matrix_rotate(double degrees) {
    QwgMatrix matrix = qwg_matrix_identity();
    double radians = degrees * (M_PI / 180.0);
    double cosine = cos(radians);
    double sine = sin(radians);
    matrix.a = cosine;
    matrix.b = sine;
    matrix.c = -sine;
    matrix.d = cosine;
    return matrix;
}

QwgStatus qwg_matrix_multiply(const QwgMatrix *left, const QwgMatrix *right,
                              QwgMatrix *out) {
    QwgMatrix result;
    if (left == NULL || right == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_matrix(left) || !geom_finite_matrix(right)) {
        return QWG_E_NONFINITE;
    }
    result.a = left->a * right->a + left->b * right->c;
    result.b = left->a * right->b + left->b * right->d;
    result.c = left->c * right->a + left->d * right->c;
    result.d = left->c * right->b + left->d * right->d;
    result.e = left->e * right->a + left->f * right->c + right->e;
    result.f = left->e * right->b + left->f * right->d + right->f;
    if (!geom_finite_matrix(&result)) {
        return QWG_E_NONFINITE;
    }
    *out = result;
    return QWG_OK;
}

QwgStatus qwg_matrix_apply_point(const QwgMatrix *matrix, double x, double y,
                                 QwgPoint *out) {
    QwgPoint result;
    if (matrix == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_matrix(matrix) || !geom_finite(x) || !geom_finite(y)) {
        return QWG_E_NONFINITE;
    }
    result.x = matrix->a * x + matrix->c * y + matrix->e;
    result.y = matrix->b * x + matrix->d * y + matrix->f;
    if (!geom_finite_point(&result)) {
        return QWG_E_NONFINITE;
    }
    *out = result;
    return QWG_OK;
}

QwgStatus qwg_matrix_transform_rect(const QwgMatrix *matrix,
                                    const QwgRect *rect, QwgRect *out) {
    QwgRect in;
    double corners_x[4];
    double corners_y[4];
    double x_min, y_min, x_max, y_max;
    size_t i;
    if (matrix == NULL || rect == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_matrix(matrix) || !geom_finite(rect->x0) ||
        !geom_finite(rect->y0) || !geom_finite(rect->x1) ||
        !geom_finite(rect->y1)) {
        return QWG_E_NONFINITE;
    }
    if (!geom_rect_normalized(rect)) {
        return geom_invalid();
    }
    in = *rect;
    corners_x[0] = in.x0;
    corners_y[0] = in.y0;
    corners_x[1] = in.x1;
    corners_y[1] = in.y0;
    corners_x[2] = in.x1;
    corners_y[2] = in.y1;
    corners_x[3] = in.x0;
    corners_y[3] = in.y1;
    x_min = x_max = 0.0;
    y_min = y_max = 0.0;
    for (i = 0u; i < 4u; ++i) {
        double x = matrix->a * corners_x[i] + matrix->c * corners_y[i] +
                   matrix->e;
        double y = matrix->b * corners_x[i] + matrix->d * corners_y[i] +
                   matrix->f;
        if (!geom_finite(x) || !geom_finite(y)) {
            return QWG_E_NONFINITE;
        }
        if (i == 0u) {
            x_min = x_max = x;
            y_min = y_max = y;
        } else {
            if (x < x_min) x_min = x;
            if (x > x_max) x_max = x;
            if (y < y_min) y_min = y;
            if (y > y_max) y_max = y;
        }
    }
    out->x0 = x_min;
    out->y0 = y_min;
    out->x1 = x_max;
    out->y1 = y_max;
    return QWG_OK;
}

QwgStatus qwg_matrix_inverse(const QwgMatrix *matrix, QwgMatrix *out) {
    QwgMatrix result;
    double determinant;
    if (matrix == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_matrix(matrix)) {
        return QWG_E_NONFINITE;
    }
    determinant = matrix->a * matrix->d - matrix->b * matrix->c;
    if (!geom_finite(determinant)) {
        return QWG_E_NONFINITE;
    }
    if (determinant == 0.0) {
        return QWG_E_DEGENERATE;
    }
    result.a = matrix->d / determinant;
    result.b = -matrix->b / determinant;
    result.c = -matrix->c / determinant;
    result.d = matrix->a / determinant;
    result.e = (matrix->c * matrix->f - matrix->d * matrix->e) / determinant;
    result.f = (matrix->b * matrix->e - matrix->a * matrix->f) / determinant;
    if (!geom_finite_matrix(&result)) {
        return QWG_E_NONFINITE;
    }
    *out = result;
    return QWG_OK;
}

QwgStatus qwg_point_lerp(const QwgPoint *a, const QwgPoint *b, double t,
                         QwgPoint *out) {
    QwgPoint result;
    if (a == NULL || b == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(a) || !geom_finite_point(b) || !geom_finite(t)) {
        return QWG_E_NONFINITE;
    }
    result.x = a->x + (b->x - a->x) * t;
    result.y = a->y + (b->y - a->y) * t;
    if (!geom_finite_point(&result)) {
        return QWG_E_NONFINITE;
    }
    *out = result;
    return QWG_OK;
}

QwgStatus qwg_point_distance(const QwgPoint *a, const QwgPoint *b,
                             double *out_distance) {
    double dx, dy, sq, distance;
    if (a == NULL || b == NULL || out_distance == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(a) || !geom_finite_point(b)) {
        return QWG_E_NONFINITE;
    }
    dx = b->x - a->x;
    dy = b->y - a->y;
    if (!geom_finite(dx) || !geom_finite(dy)) {
        return QWG_E_NONFINITE;
    }
    sq = dx * dx + dy * dy;
    if (!geom_finite(sq)) {
        return QWG_E_NONFINITE;
    }
    distance = sqrt(sq);
    if (!geom_finite(distance)) {
        return QWG_E_NONFINITE;
    }
    *out_distance = distance;
    return QWG_OK;
}

QwgStatus qwg_curve_quadratic_eval(const QwgPoint *p0, const QwgPoint *p1,
                                   const QwgPoint *p2, double t,
                                   QwgPoint *out) {
    QwgPoint a;
    QwgPoint b;
    QwgStatus status;
    if (p0 == NULL || p1 == NULL || p2 == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(p0) || !geom_finite_point(p1) ||
        !geom_finite_point(p2) || !geom_finite(t)) {
        return QWG_E_NONFINITE;
    }
    status = qwg_point_lerp(p0, p1, t, &a);
    if (status != QWG_OK) {
        return status;
    }
    status = qwg_point_lerp(p1, p2, t, &b);
    if (status != QWG_OK) {
        return status;
    }
    return qwg_point_lerp(&a, &b, t, out);
}

QwgStatus qwg_curve_cubic_eval(const QwgPoint *p0, const QwgPoint *p1,
                               const QwgPoint *p2, const QwgPoint *p3, double t,
                               QwgPoint *out) {
    QwgPoint a;
    QwgPoint b;
    QwgPoint c;
    QwgPoint d;
    QwgPoint e;
    QwgStatus status;
    if (p0 == NULL || p1 == NULL || p2 == NULL || p3 == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(p0) || !geom_finite_point(p1) ||
        !geom_finite_point(p2) || !geom_finite_point(p3) || !geom_finite(t)) {
        return QWG_E_NONFINITE;
    }
    status = qwg_point_lerp(p0, p1, t, &a);
    if (status != QWG_OK) {
        return status;
    }
    status = qwg_point_lerp(p1, p2, t, &b);
    if (status != QWG_OK) {
        return status;
    }
    status = qwg_point_lerp(p2, p3, t, &c);
    if (status != QWG_OK) {
        return status;
    }
    status = qwg_point_lerp(&a, &b, t, &d);
    if (status != QWG_OK) {
        return status;
    }
    status = qwg_point_lerp(&b, &c, t, &e);
    if (status != QWG_OK) {
        return status;
    }
    return qwg_point_lerp(&d, &e, t, out);
}

/* ---- Exact axis-aligned bounds of quadratic / cubic Bezier curves -------- */

static void geom_bounds_include(QwgRect *bounds, const QwgPoint *p) {
    if (p->x < bounds->x0) bounds->x0 = p->x;
    if (p->x > bounds->x1) bounds->x1 = p->x;
    if (p->y < bounds->y0) bounds->y0 = p->y;
    if (p->y > bounds->y1) bounds->y1 = p->y;
}

/* Interior (0<t<1) roots of the derivative of a quadratic Bezier on one
 * axis: B'(t)/2 = (p1-p0) + t*(p0-2p1+p2). */
static size_t geom_quadratic_axis_roots(double p0, double p1, double p2,
                                        double roots[1]) {
    double a = p0 - 2.0 * p1 + p2;
    double b = p1 - p0;
    double scale = fabs(p1 - p0) + fabs(p2 - p1);
    double t;
    if (scale == 0.0 || fabs(a) <= 1e-12 * scale) {
        return 0u;
    }
    t = -b / a;
    if (t > 0.0 && t < 1.0) {
        roots[0] = t;
        return 1u;
    }
    return 0u;
}

/* Interior roots of the derivative of a cubic Bezier on one axis:
 * B'(t)/3 = d0 + 2*(d1-d0)*t + (d0-2*d1+d2)*t^2 with dk = p[k+1]-p[k]. */
static size_t geom_cubic_axis_roots(double p0, double p1, double p2,
                                    double p3, double roots[2]) {
    double d0 = p1 - p0;
    double d1 = p2 - p1;
    double d2 = p3 - p2;
    double scale = fabs(d0) + fabs(d1) + fabs(d2);
    double a = d0 - 2.0 * d1 + d2;
    double b = 2.0 * (d1 - d0);
    double c = d0;
    size_t count = 0u;
    if (scale == 0.0) {
        return 0u;
    }
    if (fabs(a) <= 1e-12 * scale) {
        if (fabs(b) > 1e-12 * scale) {
            double t = -c / b;
            if (t > 0.0 && t < 1.0) {
                roots[count++] = t;
            }
        }
        return count;
    }
    {
        double disc = b * b - 4.0 * a * c;
        if (disc >= 0.0) {
            double sq = sqrt(disc);
            double den = 2.0 * a;
            double t1 = (-b - sq) / den;
            double t2 = (-b + sq) / den;
            if (t1 > 0.0 && t1 < 1.0) {
                roots[count++] = t1;
            }
            if (t2 > 0.0 && t2 < 1.0 && (count == 0u || t2 != t1)) {
                roots[count++] = t2;
            }
        }
    }
    return count;
}

static int geom_finite_bounds(const QwgRect *bounds) {
    return geom_finite(bounds->x0) && geom_finite(bounds->y0) &&
           geom_finite(bounds->x1) && geom_finite(bounds->y1);
}

QwgStatus qwg_curve_quadratic_bounds(const QwgPoint *p0, const QwgPoint *p1,
                                     const QwgPoint *p2, QwgRect *out) {
    QwgRect bounds;
    double roots[1];
    size_t i;
    size_t count;
    if (p0 == NULL || p1 == NULL || p2 == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(p0) || !geom_finite_point(p1) ||
        !geom_finite_point(p2)) {
        return QWG_E_NONFINITE;
    }
    bounds.x0 = bounds.x1 = p0->x;
    bounds.y0 = bounds.y1 = p0->y;
    geom_bounds_include(&bounds, p2);
    count = geom_quadratic_axis_roots(p0->x, p1->x, p2->x, roots);
    for (i = 0u; i < count; ++i) {
        QwgPoint q;
        QwgStatus status = qwg_curve_quadratic_eval(p0, p1, p2, roots[i], &q);
        if (status != QWG_OK) return status;
        geom_bounds_include(&bounds, &q);
    }
    count = geom_quadratic_axis_roots(p0->y, p1->y, p2->y, roots);
    for (i = 0u; i < count; ++i) {
        QwgPoint q;
        QwgStatus status = qwg_curve_quadratic_eval(p0, p1, p2, roots[i], &q);
        if (status != QWG_OK) return status;
        geom_bounds_include(&bounds, &q);
    }
    if (!geom_finite_bounds(&bounds)) {
        return QWG_E_NONFINITE;
    }
    *out = bounds;
    return QWG_OK;
}

QwgStatus qwg_curve_cubic_bounds(const QwgPoint *p0, const QwgPoint *p1,
                                 const QwgPoint *p2, const QwgPoint *p3,
                                 QwgRect *out) {
    QwgRect bounds;
    double roots[2];
    size_t i;
    size_t count;
    if (p0 == NULL || p1 == NULL || p2 == NULL || p3 == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(p0) || !geom_finite_point(p1) ||
        !geom_finite_point(p2) || !geom_finite_point(p3)) {
        return QWG_E_NONFINITE;
    }
    bounds.x0 = bounds.x1 = p0->x;
    bounds.y0 = bounds.y1 = p0->y;
    geom_bounds_include(&bounds, p3);
    count = geom_cubic_axis_roots(p0->x, p1->x, p2->x, p3->x, roots);
    for (i = 0u; i < count; ++i) {
        QwgPoint q;
        QwgStatus status =
            qwg_curve_cubic_eval(p0, p1, p2, p3, roots[i], &q);
        if (status != QWG_OK) return status;
        geom_bounds_include(&bounds, &q);
    }
    count = geom_cubic_axis_roots(p0->y, p1->y, p2->y, p3->y, roots);
    for (i = 0u; i < count; ++i) {
        QwgPoint q;
        QwgStatus status =
            qwg_curve_cubic_eval(p0, p1, p2, p3, roots[i], &q);
        if (status != QWG_OK) return status;
        geom_bounds_include(&bounds, &q);
    }
    if (!geom_finite_bounds(&bounds)) {
        return QWG_E_NONFINITE;
    }
    *out = bounds;
    return QWG_OK;
}

/* Sorts `count` parameter values ascending and removes exact duplicates
 * (the same extremum reached on both axes); returns the new count. */
static size_t geom_sorted_unique(double *values, size_t count) {
    size_t i, j, unique;
    for (i = 1u; i < count; ++i) {
        double value = values[i];
        j = i;
        while (j > 0u && values[j - 1u] > value) {
            values[j] = values[j - 1u];
            j--;
        }
        values[j] = value;
    }
    unique = 0u;
    for (i = 0u; i < count; ++i) {
        if (unique == 0u || values[i] != values[unique - 1u]) {
            values[unique++] = values[i];
        }
    }
    return unique;
}

QwgStatus qwg_curve_quadratic_extrema(const QwgPoint *p0, const QwgPoint *p1,
                                      const QwgPoint *p2, double t_out[2],
                                      size_t *out_count) {
    double values[2];
    double roots[1];
    size_t count = 0u;
    size_t i, n;
    if (p0 == NULL || p1 == NULL || p2 == NULL || out_count == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(p0) || !geom_finite_point(p1) ||
        !geom_finite_point(p2)) {
        return QWG_E_NONFINITE;
    }
    n = geom_quadratic_axis_roots(p0->x, p1->x, p2->x, roots);
    for (i = 0u; i < n; ++i) values[count++] = roots[i];
    n = geom_quadratic_axis_roots(p0->y, p1->y, p2->y, roots);
    for (i = 0u; i < n; ++i) values[count++] = roots[i];
    count = geom_sorted_unique(values, count);
    if (t_out != NULL) {
        for (i = 0u; i < count; ++i) t_out[i] = values[i];
    }
    *out_count = count;
    return QWG_OK;
}

QwgStatus qwg_curve_cubic_extrema(const QwgPoint *p0, const QwgPoint *p1,
                                  const QwgPoint *p2, const QwgPoint *p3,
                                  double t_out[4], size_t *out_count) {
    double values[4];
    double roots[2];
    size_t count = 0u;
    size_t i, n;
    if (p0 == NULL || p1 == NULL || p2 == NULL || p3 == NULL ||
        out_count == NULL) {
        return geom_invalid();
    }
    if (!geom_finite_point(p0) || !geom_finite_point(p1) ||
        !geom_finite_point(p2) || !geom_finite_point(p3)) {
        return QWG_E_NONFINITE;
    }
    n = geom_cubic_axis_roots(p0->x, p1->x, p2->x, p3->x, roots);
    for (i = 0u; i < n; ++i) values[count++] = roots[i];
    n = geom_cubic_axis_roots(p0->y, p1->y, p2->y, p3->y, roots);
    for (i = 0u; i < n; ++i) values[count++] = roots[i];
    count = geom_sorted_unique(values, count);
    if (t_out != NULL) {
        for (i = 0u; i < count; ++i) t_out[i] = values[i];
    }
    *out_count = count;
    return QWG_OK;
}

/* ---- de Casteljau subdivision ------------------------------------------- */

QwgStatus qwg_curve_quadratic_split(const QwgPoint *p0, const QwgPoint *p1,
                                    const QwgPoint *p2, double t,
                                    QwgPoint left[3], QwgPoint right[3]) {
    QwgPoint a, b, c;
    QwgPoint q0, q1, r;
    QwgStatus status;
    if (p0 == NULL || p1 == NULL || p2 == NULL || left == NULL ||
        right == NULL) {
        return geom_invalid();
    }
    a = *p0;
    b = *p1;
    c = *p2;
    if (!geom_finite_point(&a) || !geom_finite_point(&b) ||
        !geom_finite_point(&c) || !geom_finite(t)) {
        return QWG_E_NONFINITE;
    }
    status = qwg_point_lerp(&a, &b, t, &q0);
    if (status != QWG_OK) return status;
    status = qwg_point_lerp(&b, &c, t, &q1);
    if (status != QWG_OK) return status;
    status = qwg_point_lerp(&q0, &q1, t, &r);
    if (status != QWG_OK) return status;
    left[0] = a;
    left[1] = q0;
    left[2] = r;
    right[0] = r;
    right[1] = q1;
    right[2] = c;
    return QWG_OK;
}

QwgStatus qwg_curve_cubic_split(const QwgPoint *p0, const QwgPoint *p1,
                                const QwgPoint *p2, const QwgPoint *p3,
                                double t, QwgPoint left[4],
                                QwgPoint right[4]) {
    QwgPoint a, b, c, d, e, f;
    QwgPoint s0, s1, s2;
    QwgStatus status;
    if (p0 == NULL || p1 == NULL || p2 == NULL || p3 == NULL ||
        left == NULL || right == NULL) {
        return geom_invalid();
    }
    /* Read the inputs before any output is written, so they may alias the
     * output arrays. */
    s0 = *p0;
    s1 = *p1;
    s2 = *p2;
    a = s0;
    b = s1;
    c = s2;
    {
        QwgPoint s3 = *p3;
        if (!geom_finite_point(&s0) || !geom_finite_point(&s1) ||
            !geom_finite_point(&s2) || !geom_finite_point(&s3) ||
            !geom_finite(t)) {
            return QWG_E_NONFINITE;
        }
        status = qwg_point_lerp(&a, &b, t, &d);
        if (status != QWG_OK) return status;
        status = qwg_point_lerp(&b, &c, t, &e);
        if (status != QWG_OK) return status;
        status = qwg_point_lerp(&c, &s3, t, &f);
        if (status != QWG_OK) return status;
        status = qwg_point_lerp(&d, &e, t, &a);
        if (status != QWG_OK) return status;
        status = qwg_point_lerp(&e, &f, t, &b);
        if (status != QWG_OK) return status;
        status = qwg_point_lerp(&a, &b, t, &c);
        if (status != QWG_OK) return status;
        left[0] = s0;
        left[1] = d;
        left[2] = a;
        left[3] = c;
        right[0] = c;
        right[1] = b;
        right[2] = f;
        right[3] = s3;
    }
    return QWG_OK;
}

/* ---- Adaptive flattening into a polyline --------------------------------- */

#define QWG_FLATTEN_MAX_DEPTH 20

typedef struct QwgFlattenState {
    QwgPoint *out;
    size_t capacity;
    size_t count;
} QwgFlattenState;

/* Squared distance from p to the line through a-b, or |p-a|^2 when a==b. */
static double geom_chord_distance2(const QwgPoint *a, const QwgPoint *b,
                                   const QwgPoint *p) {
    double dx = b->x - a->x;
    double dy = b->y - a->y;
    double ex = p->x - a->x;
    double ey = p->y - a->y;
    double len2 = dx * dx + dy * dy;
    if (len2 > 0.0) {
        double cross = dx * ey - dy * ex;
        return (cross * cross) / len2;
    }
    return ex * ex + ey * ey;
}

static QwgStatus geom_flatten_emit(QwgFlattenState *state,
                                   const QwgPoint *point) {
    if (state->count >= state->capacity) {
        return QWG_E_LIMIT;
    }
    if (state->out != NULL) {
        state->out[state->count] = *point;
    }
    state->count++;
    return QWG_OK;
}

static QwgStatus geom_flatten_quadratic_rec(const QwgPoint *p0,
                                            const QwgPoint *p1,
                                            const QwgPoint *p2,
                                            double tolerance2, int depth,
                                            QwgFlattenState *state) {
    if (geom_chord_distance2(p0, p2, p1) <= tolerance2) {
        return geom_flatten_emit(state, p2);
    }
    if (depth >= QWG_FLATTEN_MAX_DEPTH) {
        return QWG_E_LIMIT;
    }
    {
        QwgPoint left[3], right[3];
        QwgStatus status =
            qwg_curve_quadratic_split(p0, p1, p2, 0.5, left, right);
        if (status != QWG_OK) return status;
        status = geom_flatten_quadratic_rec(&left[0], &left[1], &left[2],
                                            tolerance2, depth + 1, state);
        if (status != QWG_OK) return status;
        return geom_flatten_quadratic_rec(&right[0], &right[1], &right[2],
                                          tolerance2, depth + 1, state);
    }
}

static QwgStatus geom_flatten_cubic_rec(const QwgPoint *p0,
                                        const QwgPoint *p1,
                                        const QwgPoint *p2,
                                        const QwgPoint *p3, double tolerance2,
                                        int depth, QwgFlattenState *state) {
    if (geom_chord_distance2(p0, p3, p1) <= tolerance2 &&
        geom_chord_distance2(p0, p3, p2) <= tolerance2) {
        return geom_flatten_emit(state, p3);
    }
    if (depth >= QWG_FLATTEN_MAX_DEPTH) {
        return QWG_E_LIMIT;
    }
    {
        QwgPoint left[4], right[4];
        QwgStatus status =
            qwg_curve_cubic_split(p0, p1, p2, p3, 0.5, left, right);
        if (status != QWG_OK) return status;
        status = geom_flatten_cubic_rec(&left[0], &left[1], &left[2],
                                        &left[3], tolerance2, depth + 1, state);
        if (status != QWG_OK) return status;
        return geom_flatten_cubic_rec(&right[0], &right[1], &right[2],
                                      &right[3], tolerance2, depth + 1, state);
    }
}

/* Counts (out==NULL) or writes the polyline: start point then every leaf's
 * end point. Returns the number of points in *count on success. */
static QwgStatus geom_flatten_quadratic_run(const QwgPoint *p0,
                                            const QwgPoint *p1,
                                            const QwgPoint *p2, double tolerance,
                                            QwgPoint *out, size_t capacity,
                                            size_t *count) {
    QwgFlattenState state;
    QwgStatus status;
    state.out = out;
    state.capacity = out != NULL ? capacity : ((size_t)-1);
    state.count = 0u;
    status = geom_flatten_emit(&state, p0);
    if (status != QWG_OK) return status;
    status = geom_flatten_quadratic_rec(p0, p1, p2, tolerance * tolerance, 0,
                                        &state);
    if (status != QWG_OK) return status;
    *count = state.count;
    return QWG_OK;
}

static QwgStatus geom_flatten_cubic_run(const QwgPoint *p0,
                                        const QwgPoint *p1,
                                        const QwgPoint *p2,
                                        const QwgPoint *p3, double tolerance,
                                        QwgPoint *out, size_t capacity,
                                        size_t *count) {
    QwgFlattenState state;
    QwgStatus status;
    state.out = out;
    state.capacity = out != NULL ? capacity : ((size_t)-1);
    state.count = 0u;
    status = geom_flatten_emit(&state, p0);
    if (status != QWG_OK) return status;
    status = geom_flatten_cubic_rec(p0, p1, p2, p3, tolerance * tolerance, 0,
                                    &state);
    if (status != QWG_OK) return status;
    *count = state.count;
    return QWG_OK;
}

QwgStatus qwg_curve_quadratic_flatten(const QwgPoint *p0, const QwgPoint *p1,
                                      const QwgPoint *p2, double tolerance,
                                      QwgPoint *out, size_t capacity,
                                      size_t *out_count) {
    QwgPoint a, b, c;
    QwgStatus status;
    size_t needed = 0u;
    if (p0 == NULL || p1 == NULL || p2 == NULL || out_count == NULL) {
        return geom_invalid();
    }
    a = *p0;
    b = *p1;
    c = *p2;
    if (!geom_finite_point(&a) || !geom_finite_point(&b) ||
        !geom_finite_point(&c) || !geom_finite(tolerance)) {
        return QWG_E_NONFINITE;
    }
    if (tolerance <= 0.0) {
        return geom_invalid();
    }
    status = geom_flatten_quadratic_run(&a, &b, &c, tolerance, NULL, 0u,
                                        &needed);
    if (status != QWG_OK) return status;
    if (out == NULL) {
        *out_count = needed;
        return QWG_OK;
    }
    if (capacity < needed) {
        *out_count = needed;
        return QWG_E_LIMIT;
    }
    status = geom_flatten_quadratic_run(&a, &b, &c, tolerance, out, capacity,
                                        out_count);
    return status;
}

QwgStatus qwg_curve_cubic_flatten(const QwgPoint *p0, const QwgPoint *p1,
                                  const QwgPoint *p2, const QwgPoint *p3,
                                  double tolerance, QwgPoint *out,
                                  size_t capacity, size_t *out_count) {
    QwgPoint a, b, c, d;
    QwgStatus status;
    size_t needed = 0u;
    if (p0 == NULL || p1 == NULL || p2 == NULL || p3 == NULL ||
        out_count == NULL) {
        return geom_invalid();
    }
    a = *p0;
    b = *p1;
    c = *p2;
    d = *p3;
    if (!geom_finite_point(&a) || !geom_finite_point(&b) ||
        !geom_finite_point(&c) || !geom_finite_point(&d) ||
        !geom_finite(tolerance)) {
        return QWG_E_NONFINITE;
    }
    if (tolerance <= 0.0) {
        return geom_invalid();
    }
    status = geom_flatten_cubic_run(&a, &b, &c, &d, tolerance, NULL, 0u,
                                    &needed);
    if (status != QWG_OK) return status;
    if (out == NULL) {
        *out_count = needed;
        return QWG_OK;
    }
    if (capacity < needed) {
        *out_count = needed;
        return QWG_E_LIMIT;
    }
    return geom_flatten_cubic_run(&a, &b, &c, &d, tolerance, out, capacity,
                                  out_count);
}

/* --------------------------------------------------------------------- */
/* Display mapping: formulas shared with the replaced PDF implementation */
/* --------------------------------------------------------------------- */

static int geom_valid_mapping(const QwgDisplayMapping *m) {
    return m != NULL && m->rotation >= 0 && m->rotation <= 270 &&
           (m->rotation % 90) == 0 && geom_finite(m->user_unit) &&
           m->user_unit > 0.0 && geom_finite(m->scale) && m->scale > 0.0 &&
           m->width >= 1 && m->height >= 1;
}

static int geom_normalize_rotation(int32_t rotation) {
    int32_t normalized = rotation % 360;
    if (normalized < 0) {
        normalized += 360;
    }
    if (normalized != 0 && normalized != 90 && normalized != 180 &&
        normalized != 270) {
        return -1;
    }
    return (int)normalized;
}

QwgStatus qwg_display_mapping_init(const QwgPageInfo *page_info,
                                   const QwgRect *viewport, double scale,
                                   int mirror_x, int mirror_y,
                                   QwgDisplayMapping *out) {
    QwgDisplayMapping m;
    int rotation;
    double crop_w;
    double crop_h;
    double page_w;
    double page_h;
    double vx0;
    double vy0;
    double vx1;
    double vy1;
    double device_w;
    double device_h;

    if (out == NULL || page_info == NULL || !geom_finite(scale) ||
        !(scale > 0.0)) {
        return geom_invalid();
    }
    memset(&m, 0, sizeof(m));
    if (!geom_finite(page_info->crop_box.x0) ||
        !geom_finite(page_info->crop_box.y0) ||
        !geom_finite(page_info->crop_box.x1) ||
        !geom_finite(page_info->crop_box.y1) ||
        !(page_info->crop_box.x1 > page_info->crop_box.x0) ||
        !(page_info->crop_box.y1 > page_info->crop_box.y0)) {
        return geom_invalid();
    }
    rotation = geom_normalize_rotation(page_info->rotation);
    if (rotation < 0) {
        return geom_invalid();
    }
    if (!geom_finite(page_info->user_unit) || !(page_info->user_unit > 0.0) ||
        page_info->user_unit > 1e6) {
        return geom_invalid();
    }
    if (mirror_x != 0 && mirror_x != 1) {
        return geom_invalid();
    }
    if (mirror_y != 0 && mirror_y != 1) {
        return geom_invalid();
    }
    crop_w = page_info->crop_box.x1 - page_info->crop_box.x0;
    crop_h = page_info->crop_box.y1 - page_info->crop_box.y0;
    page_w = crop_w * page_info->user_unit;
    page_h = crop_h * page_info->user_unit;
    if (rotation == 90 || rotation == 270) {
        double swap = page_w;
        page_w = page_h;
        page_h = swap;
    }
    if (!geom_finite(page_w) || !geom_finite(page_h) || !(page_w > 0.0) ||
        !(page_h > 0.0)) {
        return geom_invalid();
    }
    if (viewport == NULL) {
        vx0 = 0.0;
        vy0 = 0.0;
        vx1 = page_w;
        vy1 = page_h;
    } else {
        if (!geom_finite(viewport->x0) || !geom_finite(viewport->y0) ||
            !geom_finite(viewport->x1) || !geom_finite(viewport->y1)) {
            return geom_invalid();
        }
        vx0 = viewport->x0 < 0.0 ? 0.0 : viewport->x0;
        vy0 = viewport->y0 < 0.0 ? 0.0 : viewport->y0;
        vx1 = viewport->x1 > page_w ? page_w : viewport->x1;
        vy1 = viewport->y1 > page_h ? page_h : viewport->y1;
        if (!(vx1 > vx0) || !(vy1 > vy0)) {
            return geom_invalid();
        }
    }
    device_w = ceil((vx1 - vx0) * scale);
    device_h = ceil((vy1 - vy0) * scale);
    if (!geom_finite(device_w) || !geom_finite(device_h) || !(device_w >= 1.0) ||
        !(device_h >= 1.0) || device_w > (double)INT_MAX ||
        device_h > (double)INT_MAX) {
        return geom_invalid();
    }
    m.crop_box = page_info->crop_box;
    m.rotation = rotation;
    m.user_unit = page_info->user_unit;
    m.page_width = page_w;
    m.page_height = page_h;
    m.viewport.x0 = vx0;
    m.viewport.y0 = vy0;
    m.viewport.x1 = vx1;
    m.viewport.y1 = vy1;
    m.scale = scale;
    m.mirror_x = mirror_x;
    m.mirror_y = mirror_y;
    m.width = (int)device_w;
    m.height = (int)device_h;
    *out = m;
    return QWG_OK;
}

QwgStatus qwg_display_mapping_user_to_display(const QwgDisplayMapping *m,
                                              double ux, double uy,
                                              double *dx, double *dy) {
    double u;
    double v;
    double w0;
    double h0;
    double out_x;
    double out_y;

    if (!geom_valid_mapping(m) || !geom_finite(ux) || !geom_finite(uy)) {
        return geom_invalid();
    }
    u = (ux - m->crop_box.x0) * m->user_unit;
    v = (m->crop_box.y1 - uy) * m->user_unit;
    w0 = (m->crop_box.x1 - m->crop_box.x0) * m->user_unit;
    h0 = (m->crop_box.y1 - m->crop_box.y0) * m->user_unit;
    switch (m->rotation) {
    case 90:
        out_x = h0 - v;
        out_y = u;
        break;
    case 180:
        out_x = w0 - u;
        out_y = h0 - v;
        break;
    case 270:
        out_x = v;
        out_y = w0 - u;
        break;
    case 0:
    default:
        out_x = u;
        out_y = v;
        break;
    }
    if (dx != NULL) {
        *dx = out_x;
    }
    if (dy != NULL) {
        *dy = out_y;
    }
    return QWG_OK;
}

QwgStatus qwg_display_mapping_display_to_user(const QwgDisplayMapping *m,
                                              double dx, double dy,
                                              double *ux, double *uy) {
    double u;
    double v;
    double w0;
    double h0;
    double out_x;
    double out_y;

    if (!geom_valid_mapping(m) || !geom_finite(dx) || !geom_finite(dy)) {
        return geom_invalid();
    }
    w0 = (m->crop_box.x1 - m->crop_box.x0) * m->user_unit;
    h0 = (m->crop_box.y1 - m->crop_box.y0) * m->user_unit;
    switch (m->rotation) {
    case 90:
        u = dy;
        v = h0 - dx;
        break;
    case 180:
        u = w0 - dx;
        v = h0 - dy;
        break;
    case 270:
        u = w0 - dy;
        v = dx;
        break;
    case 0:
    default:
        u = dx;
        v = dy;
        break;
    }
    out_x = m->crop_box.x0 + u / m->user_unit;
    out_y = m->crop_box.y1 - v / m->user_unit;
    if (ux != NULL) {
        *ux = out_x;
    }
    if (uy != NULL) {
        *uy = out_y;
    }
    return QWG_OK;
}

QwgStatus qwg_display_mapping_user_to_device(const QwgDisplayMapping *m,
                                             double ux, double uy,
                                             double *px, double *py) {
    double dx;
    double dy;
    double local_x;
    double local_y;
    QwgStatus status;

    if (!geom_valid_mapping(m)) {
        return geom_invalid();
    }
    status = qwg_display_mapping_user_to_display(m, ux, uy, &dx, &dy);
    if (status != QWG_OK) {
        return status;
    }
    local_x = dx - m->viewport.x0;
    local_y = dy - m->viewport.y0;
    if (m->mirror_x != 0) {
        local_x = (m->viewport.x1 - m->viewport.x0) - local_x;
    }
    if (m->mirror_y != 0) {
        local_y = (m->viewport.y1 - m->viewport.y0) - local_y;
    }
    if (px != NULL) {
        *px = local_x * m->scale;
    }
    if (py != NULL) {
        *py = local_y * m->scale;
    }
    return QWG_OK;
}

QwgStatus qwg_display_mapping_device_to_user(const QwgDisplayMapping *m,
                                             double px, double py,
                                             double *ux, double *uy) {
    double local_x;
    double local_y;
    double dx;
    double dy;

    if (!geom_valid_mapping(m) || !geom_finite(px) || !geom_finite(py) ||
        !(m->scale > 0.0)) {
        return geom_invalid();
    }
    local_x = px / m->scale;
    local_y = py / m->scale;
    if (m->mirror_x != 0) {
        local_x = (m->viewport.x1 - m->viewport.x0) - local_x;
    }
    if (m->mirror_y != 0) {
        local_y = (m->viewport.y1 - m->viewport.y0) - local_y;
    }
    dx = m->viewport.x0 + local_x;
    dy = m->viewport.y0 + local_y;
    return qwg_display_mapping_display_to_user(m, dx, dy, ux, uy);
}

QwgStatus qwg_display_mapping_device_center_to_user(
    const QwgDisplayMapping *m, int px, int py, double *ux, double *uy) {
    if (!geom_valid_mapping(m) || px < 0 || py < 0 || px >= m->width ||
        py >= m->height) {
        return geom_invalid();
    }
    return qwg_display_mapping_device_to_user(m, (double)px + 0.5,
                                              (double)py + 0.5, ux, uy);
}

static QwgMatrix geom_matrix_from_points(
    const QwgDisplayMapping *m,
    QwgStatus (*transform)(const QwgDisplayMapping *, double, double, double *,
                           double *)) {
    QwgMatrix matrix;
    double x0 = 0.0;
    double y0 = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;
    double x2 = 0.0;
    double y2 = 0.0;
    memset(&matrix, 0, sizeof(matrix));
    if (m == NULL || transform == NULL) {
        matrix.a = 1.0;
        matrix.d = 1.0;
        return matrix;
    }
    (void)transform(m, 0.0, 0.0, &x0, &y0);
    (void)transform(m, 1.0, 0.0, &x1, &y1);
    (void)transform(m, 0.0, 1.0, &x2, &y2);
    matrix.a = x1 - x0;
    matrix.b = y1 - y0;
    matrix.c = x2 - x0;
    matrix.d = y2 - y0;
    matrix.e = x0;
    matrix.f = y0;
    return matrix;
}

QwgMatrix qwg_display_mapping_user_to_display_matrix(
    const QwgDisplayMapping *m) {
    return geom_matrix_from_points(m, qwg_display_mapping_user_to_display);
}

QwgMatrix qwg_display_mapping_display_to_user_matrix(
    const QwgDisplayMapping *m) {
    return geom_matrix_from_points(m, qwg_display_mapping_display_to_user);
}

QwgMatrix qwg_display_mapping_user_to_device_matrix(
    const QwgDisplayMapping *m) {
    return geom_matrix_from_points(m, qwg_display_mapping_user_to_device);
}

QwgMatrix qwg_display_mapping_device_to_user_matrix(
    const QwgDisplayMapping *m) {
    return geom_matrix_from_points(m, qwg_display_mapping_device_to_user);
}

QwgStatus qwg_display_mapping_tile(const QwgDisplayMapping *m, int x0, int y0,
                                   int x1, int y1, QwgDisplayMapping *out) {
    QwgDisplayMapping tile;
    double lo_x;
    double hi_x;
    double lo_y;
    double hi_y;

    if (!geom_valid_mapping(m) || out == NULL || x0 < 0 || y0 < 0 ||
        x1 > m->width || y1 > m->height || x1 <= x0 || y1 <= y0) {
        return geom_invalid();
    }
    tile = *m;
    lo_x = (double)x0 / m->scale;
    hi_x = (double)x1 / m->scale;
    lo_y = (double)y0 / m->scale;
    hi_y = (double)y1 / m->scale;
    if (m->mirror_x != 0) {
        tile.viewport.x0 = m->viewport.x1 - hi_x;
        tile.viewport.x1 = m->viewport.x1 - lo_x;
    } else {
        tile.viewport.x0 = m->viewport.x0 + lo_x;
        tile.viewport.x1 = m->viewport.x0 + hi_x;
    }
    if (m->mirror_y != 0) {
        tile.viewport.y0 = m->viewport.y1 - hi_y;
        tile.viewport.y1 = m->viewport.y1 - lo_y;
    } else {
        tile.viewport.y0 = m->viewport.y0 + lo_y;
        tile.viewport.y1 = m->viewport.y0 + hi_y;
    }
    tile.page_width = m->page_width;
    tile.page_height = m->page_height;
    tile.width = x1 - x0;
    tile.height = y1 - y0;
    *out = tile;
    return QWG_OK;
}

int qwg_display_mapping_user_in_page(const QwgDisplayMapping *m, double ux,
                                     double uy) {
    if (!geom_valid_mapping(m) || !geom_finite(ux) || !geom_finite(uy)) {
        return 0;
    }
    return ux >= m->crop_box.x0 && ux <= m->crop_box.x1 &&
           uy >= m->crop_box.y0 && uy <= m->crop_box.y1;
}

int qwg_display_mapping_device_in_bounds(const QwgDisplayMapping *m, double px,
                                         double py) {
    if (!geom_valid_mapping(m) || !geom_finite(px) || !geom_finite(py)) {
        return 0;
    }
    return px >= 0.0 && px <= (double)m->width && py >= 0.0 &&
           py <= (double)m->height;
}

/* ---- Elliptical arc bounds ------------------------------------------- */

static double geom_arc_normalize_deg(double degrees) {
    double value = fmod(degrees, 360.0);
    if (value < 0.0) value += 360.0;
    return value;
}

static int geom_arc_angle_included(const QwgEllipseArc *arc, double degrees) {
    double sweep = arc->sweep_degrees;
    double start = geom_arc_normalize_deg(arc->start_degrees);
    double angle = geom_arc_normalize_deg(degrees);
    double offset;
    if (fabs(sweep) >= 360.0) return 1;
    if (sweep >= 0.0) {
        offset = angle - start;
        if (offset < 0.0) offset += 360.0;
        return offset <= sweep + 1e-10;
    }
    offset = start - angle;
    if (offset < 0.0) offset += 360.0;
    return offset <= -sweep + 1e-10;
}

QwgStatus qwg_arc_bounds(const QwgEllipseArc *arc, QwgRect *out) {
    double rotation;
    double cosine, sine;
    double ax, bx, ay, by;
    double candidates[6];
    double x_min = 0.0, y_min = 0.0, x_max = 0.0, y_max = 0.0;
    size_t i;
    size_t used = 0u;
    if (arc == NULL || out == NULL) {
        return geom_invalid();
    }
    if (!geom_finite(arc->cx) || !geom_finite(arc->cy) ||
        !geom_finite(arc->rx) || !geom_finite(arc->ry) ||
        !geom_finite(arc->rotation_degrees) ||
        !geom_finite(arc->start_degrees) || !geom_finite(arc->sweep_degrees)) {
        return QWG_E_NONFINITE;
    }
    if (arc->rx < 0.0 || arc->ry < 0.0) {
        return geom_invalid();
    }
    rotation = arc->rotation_degrees * (M_PI / 180.0);
    cosine = cos(rotation);
    sine = sin(rotation);
    ax = arc->rx * cosine;
    bx = -arc->ry * sine;
    ay = arc->rx * sine;
    by = arc->ry * cosine;
    candidates[0] = arc->start_degrees;
    candidates[1] = arc->start_degrees + arc->sweep_degrees;
    candidates[2] = atan2(bx, ax) * (180.0 / M_PI);
    candidates[3] = candidates[2] + 180.0;
    candidates[4] = atan2(by, ay) * (180.0 / M_PI);
    candidates[5] = candidates[4] + 180.0;
    for (i = 0u; i < 6u; ++i) {
        double radians;
        double c, s;
        double x, y;
        if (i >= 2u && !geom_arc_angle_included(arc, candidates[i])) continue;
        radians = candidates[i] * (M_PI / 180.0);
        c = cos(radians);
        s = sin(radians);
        x = arc->cx + ax * c + bx * s;
        y = arc->cy + ay * c + by * s;
        if (!geom_finite(x) || !geom_finite(y)) {
            return QWG_E_NONFINITE;
        }
        if (used == 0u) {
            x_min = x_max = x;
            y_min = y_max = y;
            used = 1u;
        } else {
            if (x < x_min) x_min = x;
            if (x > x_max) x_max = x;
            if (y < y_min) y_min = y;
            if (y > y_max) y_max = y;
        }
    }
    out->x0 = x_min;
    out->y0 = y_min;
    out->x1 = x_max;
    out->y1 = y_max;
    return QWG_OK;
}

QwgStatus qwg_arc_flatten(const QwgEllipseArc *arc, double tolerance,
                          QwgPoint *out, size_t capacity, size_t *out_count) {
    double rotation, cosine, sine;
    double ax, bx, ay, by;
    double sweep, radians, r_max;
    double needed;
    size_t segments, required, i;
    if (arc == NULL || out_count == NULL) {
        return geom_invalid();
    }
    if (!geom_finite(arc->cx) || !geom_finite(arc->cy) ||
        !geom_finite(arc->rx) || !geom_finite(arc->ry) ||
        !geom_finite(arc->rotation_degrees) ||
        !geom_finite(arc->start_degrees) || !geom_finite(arc->sweep_degrees)) {
        return QWG_E_NONFINITE;
    }
    if (arc->rx < 0.0 || arc->ry < 0.0 || !geom_finite(tolerance) ||
        tolerance <= 0.0) {
        return geom_invalid();
    }
    rotation = arc->rotation_degrees * (M_PI / 180.0);
    cosine = cos(rotation);
    sine = sin(rotation);
    ax = arc->rx * cosine;
    bx = -arc->ry * sine;
    ay = arc->rx * sine;
    by = arc->ry * cosine;
    sweep = fabs(arc->sweep_degrees);
    if (sweep == 0.0) {
        segments = 0u;
        required = 1u;
    } else {
        if (sweep > 360.0) sweep = 360.0;
        radians = sweep * (M_PI / 180.0);
        r_max = arc->rx > arc->ry ? arc->rx : arc->ry;
        needed = radians * sqrt(r_max / (8.0 * tolerance));
        if (!geom_finite(needed) || needed > (double)(SIZE_MAX - 1u)) {
            *out_count = SIZE_MAX;
            return QWG_E_LIMIT;
        }
        needed = ceil(needed);
        if (needed < 1.0) needed = 1.0;
        segments = (size_t)needed;
        required = segments + 1u;
    }
    *out_count = required;
    if (out == NULL) return QWG_OK;
    if (capacity < required) return QWG_E_LIMIT;
    for (i = 0u; i <= segments; ++i) {
        double angle = arc->start_degrees;
        double t, c, s, x, y;
        if (segments > 0u) {
            angle += arc->sweep_degrees * (double)i / (double)segments;
        }
        t = angle * (M_PI / 180.0);
        c = cos(t);
        s = sin(t);
        x = arc->cx + ax * c + bx * s;
        y = arc->cy + ay * c + by * s;
        if (!geom_finite(x) || !geom_finite(y)) {
            return QWG_E_NONFINITE;
        }
        out[i].x = x;
        out[i].y = y;
    }
    return QWG_OK;
}

QwgStatus qwg_arc_point(const QwgEllipseArc *arc, double degrees,
                        QwgPoint *out) {
    double rotation, cosine, sine;
    double ax, bx, ay, by;
    double t, c, s, x, y;
    if (arc == NULL || out == NULL) return geom_invalid();
    if (!geom_finite(arc->cx) || !geom_finite(arc->cy) ||
        !geom_finite(arc->rx) || !geom_finite(arc->ry) ||
        !geom_finite(arc->rotation_degrees) ||
        !geom_finite(arc->start_degrees) || !geom_finite(arc->sweep_degrees) ||
        !geom_finite(degrees)) {
        return QWG_E_NONFINITE;
    }
    if (arc->rx < 0.0 || arc->ry < 0.0) return geom_invalid();
    rotation = arc->rotation_degrees * (M_PI / 180.0);
    cosine = cos(rotation);
    sine = sin(rotation);
    ax = arc->rx * cosine;
    bx = -arc->ry * sine;
    ay = arc->rx * sine;
    by = arc->ry * cosine;
    t = degrees * (M_PI / 180.0);
    c = cos(t);
    s = sin(t);
    x = arc->cx + ax * c + bx * s;
    y = arc->cy + ay * c + by * s;
    if (!geom_finite(x) || !geom_finite(y)) return QWG_E_NONFINITE;
    out->x = x;
    out->y = y;
    return QWG_OK;
}

QwgStatus qwg_arc_tangent(const QwgEllipseArc *arc, double degrees,
                          QwgPoint *out) {
    double rotation, cosine, sine;
    double ax, bx, ay, by;
    double t, c, s, x, y;
    if (arc == NULL || out == NULL) return geom_invalid();
    if (!geom_finite(arc->cx) || !geom_finite(arc->cy) ||
        !geom_finite(arc->rx) || !geom_finite(arc->ry) ||
        !geom_finite(arc->rotation_degrees) ||
        !geom_finite(arc->start_degrees) || !geom_finite(arc->sweep_degrees) ||
        !geom_finite(degrees)) {
        return QWG_E_NONFINITE;
    }
    if (arc->rx < 0.0 || arc->ry < 0.0) return geom_invalid();
    rotation = arc->rotation_degrees * (M_PI / 180.0);
    cosine = cos(rotation);
    sine = sin(rotation);
    ax = arc->rx * cosine;
    bx = -arc->ry * sine;
    ay = arc->rx * sine;
    by = arc->ry * cosine;
    t = degrees * (M_PI / 180.0);
    c = cos(t);
    s = sin(t);
    x = -ax * s + bx * c;
    y = -ay * s + by * c;
    if (!geom_finite(x) || !geom_finite(y)) return QWG_E_NONFINITE;
    out->x = x;
    out->y = y;
    return QWG_OK;
}

QwgStatus qwg_arc_angle_at_point(const QwgEllipseArc *arc, QwgPoint point,
                                 double *out_degrees) {
    double rotation, cosine, sine;
    double dx, dy, u, v, su, sv, angle;
    if (arc == NULL || out_degrees == NULL) return geom_invalid();
    if (!geom_finite(arc->cx) || !geom_finite(arc->cy) ||
        !geom_finite(arc->rx) || !geom_finite(arc->ry) ||
        !geom_finite(arc->rotation_degrees) ||
        !geom_finite(arc->start_degrees) || !geom_finite(arc->sweep_degrees) ||
        !geom_finite(point.x) || !geom_finite(point.y)) {
        return QWG_E_NONFINITE;
    }
    if (arc->rx <= 0.0 || arc->ry <= 0.0) return geom_invalid();
    rotation = arc->rotation_degrees * (M_PI / 180.0);
    cosine = cos(rotation);
    sine = sin(rotation);
    dx = point.x - arc->cx;
    dy = point.y - arc->cy;
    if (!geom_finite(dx) || !geom_finite(dy)) return QWG_E_NONFINITE;
    /* Inverse rotation: u = rx*cos(t), v = ry*sin(t). */
    u = dx * cosine + dy * sine;
    v = -dx * sine + dy * cosine;
    if (!geom_finite(u) || !geom_finite(v)) return QWG_E_NONFINITE;
    su = u / arc->rx;
    sv = v / arc->ry;
    if (!geom_finite(su) || !geom_finite(sv)) return QWG_E_NONFINITE;
    angle = atan2(sv, su) * (180.0 / M_PI);
    if (!geom_finite(angle)) return QWG_E_NONFINITE;
    *out_degrees = angle;
    return QWG_OK;
}
