#include "quirewise/geometry/geometry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { \
        failures++; \
        fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
    } \
} while (0)

#define NEAR(a, b, eps) (fabs((double)(a) - (double)(b)) <= (double)(eps))

static int same_mapping(const QwgDisplayMapping *a, const QwgDisplayMapping *b) {
    return a->crop_box.x0 == b->crop_box.x0 && a->crop_box.y0 == b->crop_box.y0 &&
           a->crop_box.x1 == b->crop_box.x1 && a->crop_box.y1 == b->crop_box.y1 &&
           a->rotation == b->rotation && a->user_unit == b->user_unit &&
           a->page_width == b->page_width && a->page_height == b->page_height &&
           a->viewport.x0 == b->viewport.x0 && a->viewport.y0 == b->viewport.y0 &&
           a->viewport.x1 == b->viewport.x1 && a->viewport.y1 == b->viewport.y1 &&
           a->scale == b->scale && a->mirror_x == b->mirror_x &&
           a->mirror_y == b->mirror_y && a->width == b->width &&
           a->height == b->height;
}

static int same_matrix(const QwgMatrix *a, const QwgMatrix *b) {
    return a->a == b->a && a->b == b->b && a->c == b->c && a->d == b->d &&
           a->e == b->e && a->f == b->f;
}

static void test_version_and_rect(void) {
    const QwgRect inverted = {10.0, 30.0, 2.0, 5.0};
    const QwgRect normalized = {2.0, 5.0, 10.0, 30.0};
    QwgRect out;
    double extent = -1.0;

    CHECK(qwg_version_number() == 0x000100u);
    CHECK(strcmp(qwg_version_string(), "0.1.0") == 0);
    CHECK(qwg_abi_version() == 1u);
    CHECK(strcmp(qwg_status_name(QWG_OK), "ok") == 0);
    CHECK(strcmp(qwg_status_name(QWG_E_INVALID_ARGUMENT), "geometry/invalid_argument") == 0);
    CHECK(strcmp(qwg_status_name(QWG_E_NONFINITE), "geometry/nonfinite") == 0);
    CHECK(strcmp(qwg_status_name(QWG_E_DEGENERATE), "geometry/degenerate") == 0);
    CHECK(strcmp(qwg_status_name(QWG_E_LIMIT), "geometry/limit") == 0);
    CHECK(strcmp(qwg_status_name((QwgStatus)99), "geometry/unknown") == 0);

    CHECK(qwg_rect_normalize(&inverted, &out) == QWG_OK);
    CHECK(memcmp(&out, &normalized, sizeof(out)) == 0);
    CHECK(qwg_rect_width(&normalized, &extent) == QWG_OK && extent == 8.0);
    CHECK(qwg_rect_height(&normalized, &extent) == QWG_OK && extent == 25.0);
    extent = 123.0;
    CHECK(qwg_rect_width(&inverted, &extent) == QWG_E_INVALID_ARGUMENT && extent == 123.0);
    CHECK(qwg_rect_width(NULL, &extent) == QWG_E_INVALID_ARGUMENT);

    {
        const QwgRect a = {0.0, 0.0, 100.0, 80.0};
        const QwgRect b = {-10.0, 20.0, 40.0, 120.0};
        const QwgRect c = {200.0, 0.0, 300.0, 100.0};
        const QwgRect expected = {0.0, 20.0, 40.0, 80.0};
        QwgRect inter = {9.0, 9.0, 9.0, 9.0};
        QwgRect untouched;
        CHECK(qwg_rect_intersection(&a, &b, &inter) == 1);
        CHECK(memcmp(&inter, &expected, sizeof(inter)) == 0);
        untouched = inter;
        CHECK(qwg_rect_intersection(&a, &c, &untouched) == 0);
        CHECK(memcmp(&untouched, &inter, sizeof(inter)) == 0);
    }
    {
        QwgRect bad = {0.0, 0.0, INFINITY, 2.0};
        QwgRect untouched = {1.0, 2.0, 3.0, 4.0};
        QwgRect copy = untouched;
        CHECK(qwg_rect_normalize(&bad, &untouched) == QWG_E_NONFINITE);
        CHECK(memcmp(&untouched, &copy, sizeof(copy)) == 0);
    }
}

static void test_rect_algebra(void) {
    static const QwgRect a = {0.0, 0.0, 100.0, 80.0};
    static const QwgRect b = {-10.0, 20.0, 40.0, 120.0};
    static const QwgRect c = {200.0, 0.0, 300.0, 100.0};
    static const QwgRect sentinel = {1.0, 2.0, 3.0, 4.0};
    QwgRect ut;
    QwgRect r;
    QwgRect bad = {5.0, 0.0, 1.0, 2.0};
    QwgRect inf_rect = {0.0, 0.0, INFINITY, 2.0};
    QwgRect dot = {5.0, 6.0, 5.0, 6.0};
    QwgRect touch = {100.0, 80.0, 110.0, 90.0};
    QwgRect thin = {0.0, 40.0, 100.0, 40.0};
    QwgRect huge = {1e308, 0.0, 1.7e308, 10.0};

    /* union: overlap, aliasing, touching/degenerate operands */
    ut = sentinel;
    CHECK(qwg_rect_union(&a, &b, &ut) == QWG_OK && ut.x0 == -10.0 &&
          ut.y0 == 0.0 && ut.x1 == 100.0 && ut.y1 == 120.0);
    r = a;
    CHECK(qwg_rect_union(&r, &c, &r) == QWG_OK && r.x0 == 0.0 &&
          r.y0 == 0.0 && r.x1 == 300.0 && r.y1 == 100.0);
    CHECK(qwg_rect_union(&touch, &a, &ut) == QWG_OK && ut.x0 == 0.0 &&
          ut.y0 == 0.0 && ut.x1 == 110.0 && ut.y1 == 90.0);
    CHECK(qwg_rect_union(&dot, &dot, &ut) == QWG_OK && ut.x0 == 5.0 &&
          ut.y0 == 6.0 && ut.x1 == 5.0 && ut.y1 == 6.0);
    /* Errors leave out untouched. */
    ut = sentinel;
    CHECK(qwg_rect_union(&a, &bad, &ut) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_union(&a, &inf_rect, &ut) == QWG_E_NONFINITE &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_union(&a, NULL, &ut) == QWG_E_INVALID_ARGUMENT &&
          qwg_rect_union(&a, &b, NULL) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);

    /* expand: positive growth, zero growth, in-place aliasing */
    ut = sentinel;
    CHECK(qwg_rect_expand(&a, 2.0, 3.5, &ut) == QWG_OK && ut.x0 == -2.0 &&
          ut.y0 == -3.5 && ut.x1 == 102.0 && ut.y1 == 83.5);
    r = a;
    CHECK(qwg_rect_expand(&r, 0.0, 0.0, &r) == QWG_OK &&
          memcmp(&r, &a, sizeof(r)) == 0);
    CHECK(qwg_rect_expand(&r, 5.0, 5.0, &r) == QWG_OK && r.x0 == -5.0 &&
          r.y0 == -5.0 && r.x1 == 105.0 && r.y1 == 85.0);
    ut = sentinel;
    CHECK(qwg_rect_expand(&a, -1.0, 0.0, &ut) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_expand(&a, 0.0, -1.0, &ut) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_expand(&bad, 1.0, 1.0, &ut) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_expand(&a, NAN, 1.0, &ut) == QWG_E_NONFINITE &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_expand(&inf_rect, 1.0, 1.0, &ut) == QWG_E_NONFINITE &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_expand(&huge, 1e308, 0.0, &ut) == QWG_E_NONFINITE &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);
    CHECK(qwg_rect_expand(&a, 1.0, 1.0, NULL) == QWG_E_INVALID_ARGUMENT &&
          qwg_rect_expand(NULL, 1.0, 1.0, &ut) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&ut, &sentinel, sizeof(ut)) == 0);

    /* contains_point: inclusive edges/corners, degenerate rectangles */
    CHECK(qwg_rect_contains_point(&a, 0.0, 0.0) == 1 &&
          qwg_rect_contains_point(&a, 100.0, 80.0) == 1 &&
          qwg_rect_contains_point(&a, 50.0, 40.0) == 1);
    CHECK(qwg_rect_contains_point(&a, -0.001, 40.0) == 0 &&
          qwg_rect_contains_point(&a, 50.0, 80.001) == 0 &&
          qwg_rect_contains_point(&a, 100.1, 80.0) == 0);
    CHECK(qwg_rect_contains_point(&dot, 5.0, 6.0) == 1 &&
          qwg_rect_contains_point(&thin, 100.0, 40.0) == 1 &&
          qwg_rect_contains_point(&thin, 100.0, 40.1) == 0);
    CHECK(qwg_rect_contains_point(&bad, 2.0, 1.0) == 0 &&
          qwg_rect_contains_point(&inf_rect, 1.0, 1.0) == 0 &&
          qwg_rect_contains_point(&a, NAN, 1.0) == 0 &&
          qwg_rect_contains_point(&a, 1.0, INFINITY) == 0 &&
          qwg_rect_contains_point(NULL, 1.0, 1.0) == 0);
}

static void test_matrix_transform_rect(void) {
    static const QwgRect src = {1.0, 2.0, 3.0, 4.0};
    static const QwgRect kept = {9.0, 8.0, 7.0, 6.0};
    static const QwgRect unit = {0.0, 0.0, 2.0, 1.0};
    static const QwgRect square = {0.0, 0.0, 1.0, 1.0};
    QwgRect out;
    QwgRect r;
    QwgMatrix m;
    QwgRect bad = {3.0, 2.0, 1.0, 4.0};
    QwgRect inf_rect = {1.0, 2.0, INFINITY, 4.0};
    QwgRect nan_rect = {NAN, 2.0, 3.0, 4.0};
    QwgRect huge = {1e308, 0.0, 1e308, 0.0};
    const double s = sqrt(0.5);

    m = qwg_matrix_identity();
    CHECK(qwg_matrix_transform_rect(&m, &src, &out) == QWG_OK &&
          out.x0 == 1.0 && out.y0 == 2.0 && out.x1 == 3.0 && out.y1 == 4.0);
    m = qwg_matrix_translate(10.0, 20.0);
    CHECK(qwg_matrix_transform_rect(&m, &src, &out) == QWG_OK &&
          out.x0 == 11.0 && out.y0 == 22.0 && out.x1 == 13.0 &&
          out.y1 == 24.0);
    m = qwg_matrix_scale(2.0, 3.0);
    CHECK(qwg_matrix_transform_rect(&m, &src, &out) == QWG_OK &&
          out.x0 == 2.0 && out.y0 == 6.0 && out.x1 == 6.0 &&
          out.y1 == 12.0);
    m = qwg_matrix_rotate(90.0);
    CHECK(qwg_matrix_transform_rect(&m, &unit, &out) == QWG_OK &&
          NEAR(out.x0, -1.0, 1e-12) && NEAR(out.y0, 0.0, 1e-12) &&
          NEAR(out.x1, 0.0, 1e-12) && NEAR(out.y1, 2.0, 1e-12));
    m = qwg_matrix_rotate(45.0);
    CHECK(qwg_matrix_transform_rect(&m, &square, &out) == QWG_OK &&
          NEAR(out.x0, -s, 1e-12) && NEAR(out.y0, 0.0, 1e-12) &&
          NEAR(out.x1, s, 1e-12) && NEAR(out.y1, sqrt(2.0), 1e-12));
    /* out may alias rect. */
    r = src;
    m = qwg_matrix_translate(10.0, 20.0);
    CHECK(qwg_matrix_transform_rect(&m, &r, &r) == QWG_OK &&
          r.x0 == 11.0 && r.y0 == 22.0 && r.x1 == 13.0 && r.y1 == 24.0);

    /* Errors leave out untouched. */
    out = kept;
    CHECK(qwg_matrix_transform_rect(&m, &bad, &out) ==
              QWG_E_INVALID_ARGUMENT &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    m = qwg_matrix_identity();
    m.e = NAN;
    CHECK(qwg_matrix_transform_rect(&m, &src, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    m = qwg_matrix_identity();
    m.f = INFINITY;
    CHECK(qwg_matrix_transform_rect(&m, &src, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    m = qwg_matrix_identity();
    CHECK(qwg_matrix_transform_rect(&m, &inf_rect, &out) == QWG_E_NONFINITE &&
          qwg_matrix_transform_rect(&m, &nan_rect, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    CHECK(qwg_matrix_transform_rect(NULL, &src, &out) ==
                  QWG_E_INVALID_ARGUMENT &&
          qwg_matrix_transform_rect(&m, NULL, &out) ==
                  QWG_E_INVALID_ARGUMENT &&
          qwg_matrix_transform_rect(&m, &src, NULL) ==
                  QWG_E_INVALID_ARGUMENT &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    m = qwg_matrix_translate(1e308, 0.0);
    CHECK(qwg_matrix_transform_rect(&m, &huge, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
}

static void test_arc_bounds(void) {
    const double pi = 3.14159265358979323846;
    QwgEllipseArc arc;
    QwgRect out;
    QwgRect kept = {9.0, 8.0, 7.0, 6.0};
    double sx_min = 0.0, sx_max = 0.0, sy_min = 0.0, sy_max = 0.0;
    double half;
    size_t i;

    /* Upper semicircle of radius 10: (-10,0) .. (10,0) through (0,10). */
    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 10.0; arc.ry = 10.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 180.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK && NEAR(out.x0, -10.0, 1e-12) &&
          NEAR(out.y0, 0.0, 1e-12) && NEAR(out.x1, 10.0, 1e-12) &&
          NEAR(out.y1, 10.0, 1e-12));
    /* Quarter from the top (90°) counter-clockwise to the left (180°). */
    arc.start_degrees = 90.0; arc.sweep_degrees = 90.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK && NEAR(out.x0, -10.0, 1e-12) &&
          NEAR(out.y0, 0.0, 1e-12) && NEAR(out.x1, 0.0, 1e-12) &&
          NEAR(out.y1, 10.0, 1e-12));
    /* Starting mid-turn does not hide any extremum of a full turn. */
    arc.start_degrees = 33.0; arc.sweep_degrees = 360.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK && NEAR(out.x0, -10.0, 1e-12) &&
          NEAR(out.y0, -10.0, 1e-12) && NEAR(out.x1, 10.0, 1e-12) &&
          NEAR(out.y1, 10.0, 1e-12));
    /* Negative sweep: from (10,0) clockwise down to (0,-10). */
    arc.start_degrees = 0.0; arc.sweep_degrees = -90.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK && NEAR(out.x0, 0.0, 1e-12) &&
          NEAR(out.y0, -10.0, 1e-12) && NEAR(out.x1, 10.0, 1e-12) &&
          NEAR(out.y1, 0.0, 1e-12));
    /* Rotated ellipse rx=10, ry=5 at 45°: half extent sqrt(62.5) on both
     * axes for a full ellipse. */
    arc.rx = 10.0; arc.ry = 5.0; arc.rotation_degrees = 45.0;
    arc.start_degrees = 0.0; arc.sweep_degrees = 720.0;
    half = sqrt(62.5);
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK && NEAR(out.x0, -half, 1e-12) &&
          NEAR(out.y0, -half, 1e-12) && NEAR(out.x1, half, 1e-12) &&
          NEAR(out.y1, half, 1e-12));
    /* Zero rx: the arc degenerates to the vertical segment y=0..4 at x=0. */
    arc.rx = 0.0; arc.ry = 4.0; arc.rotation_degrees = 0.0;
    arc.start_degrees = 0.0; arc.sweep_degrees = 180.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK && NEAR(out.x0, 0.0, 1e-12) &&
          NEAR(out.y0, 0.0, 1e-12) && NEAR(out.x1, 0.0, 1e-12) &&
          NEAR(out.y1, 4.0, 1e-12));

    /* Rotated partial arc: dense samples must all be inside the reported
     * rectangle and must touch each side within the sampling gap. */
    arc.cx = 5.0; arc.cy = -3.0; arc.rx = 8.0; arc.ry = 3.0;
    arc.rotation_degrees = 30.0; arc.start_degrees = 20.0;
    arc.sweep_degrees = 150.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_OK);
    {
        int inside = 1;
        const double rot = 30.0 * pi / 180.0;
        for (i = 0u; i <= 4000u; ++i) {
            double t = (20.0 + 150.0 * (double)i / 4000.0) * pi / 180.0;
            double x = 5.0 + 8.0 * cos(t) * cos(rot) - 3.0 * sin(t) * sin(rot);
            double y = -3.0 + 8.0 * cos(t) * sin(rot) + 3.0 * sin(t) * cos(rot);
            if (i == 0u || x < sx_min) sx_min = x;
            if (i == 0u || x > sx_max) sx_max = x;
            if (i == 0u || y < sy_min) sy_min = y;
            if (i == 0u || y > sy_max) sy_max = y;
            if (x < out.x0 - 1e-9 || x > out.x1 + 1e-9 ||
                y < out.y0 - 1e-9 || y > out.y1 + 1e-9) {
                inside = 0;
            }
        }
        CHECK(inside == 1);
        CHECK(NEAR(sx_min, out.x0, 0.02) && NEAR(sx_max, out.x1, 0.02) &&
              NEAR(sy_min, out.y0, 0.02) && NEAR(sy_max, out.y1, 0.02));
    }

    /* Errors leave out untouched. */
    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 10.0; arc.ry = 10.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 90.0;
    out = kept;
    arc.rx = -1.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    arc.rx = 10.0;
    arc.rotation_degrees = NAN;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    arc.rotation_degrees = 0.0;
    arc.sweep_degrees = INFINITY;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    arc.sweep_degrees = 90.0;
    arc.ry = NAN;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_E_NONFINITE &&
          qwg_arc_bounds(NULL, &out) == QWG_E_INVALID_ARGUMENT &&
          qwg_arc_bounds(&arc, NULL) == QWG_E_INVALID_ARGUMENT &&
          memcmp(&out, &kept, sizeof(out)) == 0);
    arc.ry = 10.0;
    arc.cx = 1e308;
    arc.rx = 1e308;
    arc.start_degrees = 0.0;
    arc.sweep_degrees = 90.0;
    CHECK(qwg_arc_bounds(&arc, &out) == QWG_E_NONFINITE &&
          memcmp(&out, &kept, sizeof(out)) == 0);
}

static void test_arc_flatten(void) {
    QwgEllipseArc arc;
    QwgPoint pts[128];
    QwgPoint sentinel;
    size_t count = 0u;
    size_t i;

    /* Quarter circle r=10: n = ceil((pi/2)*sqrt(10/(8*0.01))) = ceil(17.56)
     * = 18 segments → 19 points. */
    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 10.0; arc.ry = 10.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 90.0;
    CHECK(qwg_arc_flatten(&arc, 0.01, NULL, 0u, &count) == QWG_OK &&
          count == 19u);
    sentinel.x = -777.0; sentinel.y = -888.0;
    count = 0u;
    CHECK(qwg_arc_flatten(&arc, 0.01, &sentinel, 18u, &count) == QWG_E_LIMIT &&
          count == 19u && sentinel.x == -777.0 && sentinel.y == -888.0);
    CHECK(qwg_arc_flatten(&arc, 0.01, pts, 19u, &count) == QWG_OK &&
          count == 19u);
    CHECK(NEAR(pts[0].x, 10.0, 1e-12) && NEAR(pts[0].y, 0.0, 1e-12) &&
          NEAR(pts[18].x, 0.0, 1e-12) && NEAR(pts[18].y, 10.0, 1e-12));
    {
        int ordered = 1;
        double previous = -1.0;
        for (i = 0u; i < 19u; ++i) {
            double radius = hypot(pts[i].x, pts[i].y);
            double angle = atan2(pts[i].y, pts[i].x);
            if (fabs(radius - 10.0) > 1e-9 || angle + 1e-12 < previous) {
                ordered = 0;
            }
            previous = angle;
        }
        CHECK(ordered == 1);
    }
    {
        /* Distance from each chord midpoint to the circle = sagitta bound. */
        double worst = 0.0;
        for (i = 0u; i < 18u; ++i) {
            double mx = 0.5 * (pts[i].x + pts[i + 1u].x);
            double my = 0.5 * (pts[i].y + pts[i + 1u].y);
            double sagitta = 10.0 - hypot(mx, my);
            if (sagitta > worst) worst = sagitta;
        }
        CHECK(worst <= 0.01 + 1e-9 && worst > 0.005);
    }

    /* Full rotated ellipse: sweep 720 behaves like a single 360° turn:
     * n = ceil(2*pi*sqrt(10/0.08)) = ceil(70.25) = 71 → 72 points. */
    arc.rx = 10.0; arc.ry = 5.0; arc.rotation_degrees = 45.0;
    arc.start_degrees = 0.0; arc.sweep_degrees = 720.0;
    CHECK(qwg_arc_flatten(&arc, 0.01, pts, 72u, &count) == QWG_OK &&
          count == 72u);
    CHECK(NEAR(pts[0].x, pts[71].x, 1e-9) &&
          NEAR(pts[0].y, pts[71].y, 1e-9));
    {
        /* Every point is on the rotated ellipse (inverse-rotate and check
         * (u/rx)^2 + (v/ry)^2 == 1). */
        int on = 1;
        const double local = -45.0 * 3.14159265358979323846 / 180.0;
        for (i = 0u; i < count; ++i) {
            double u = pts[i].x * cos(local) - pts[i].y * sin(local);
            double v = pts[i].x * sin(local) + pts[i].y * cos(local);
            double q = (u / 10.0) * (u / 10.0) + (v / 5.0) * (v / 5.0);
            if (fabs(q - 1.0) > 1e-9) on = 0;
        }
        CHECK(on == 1);
    }

    /* Zero sweep: exactly the starting point, query and write. */
    arc.cx = 3.0; arc.cy = 4.0; arc.rx = 5.0; arc.ry = 2.0;
    arc.rotation_degrees = 30.0; arc.start_degrees = 60.0;
    arc.sweep_degrees = 0.0;
    count = 0u;
    CHECK(qwg_arc_flatten(&arc, 0.5, NULL, 0u, &count) == QWG_OK &&
          count == 1u);
    CHECK(qwg_arc_flatten(&arc, 0.5, pts, 1u, &count) == QWG_OK &&
          count == 1u && NEAR(pts[0].x, 3.0 + 5.0 * cos(60.0 * 3.14159265358979323846 / 180.0) * cos(30.0 * 3.14159265358979323846 / 180.0) - 2.0 * sin(60.0 * 3.14159265358979323846 / 180.0) * sin(30.0 * 3.14159265358979323846 / 180.0), 1e-12));

    /* Degenerate rx=0, ry=4 upper half: n = ceil(pi*sqrt(4/0.08)) = 23 →
     * 24 points, endpoints at (0,0) and top near (0,4). */
    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 0.0; arc.ry = 4.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 180.0;
    CHECK(qwg_arc_flatten(&arc, 0.01, pts, 24u, &count) == QWG_OK &&
          count == 24u);
    {
        double top = 0.0;
        for (i = 0u; i < count; ++i) {
            if (pts[i].y > top) top = pts[i].y;
        }
        CHECK(NEAR(pts[0].x, 0.0, 1e-12) && NEAR(pts[0].y, 0.0, 1e-12) &&
              NEAR(pts[23].x, 0.0, 1e-12) && NEAR(pts[23].y, 0.0, 1e-12) &&
              top > 3.99 && top <= 4.0 + 1e-12);
    }

    /* Errors: argument/non-finite-field failures leave count untouched. */
    arc.rx = 10.0; arc.ry = 10.0; arc.rotation_degrees = 0.0;
    arc.start_degrees = 0.0; arc.sweep_degrees = 90.0;
    count = 77u;
    CHECK(qwg_arc_flatten(&arc, 0.0, NULL, 0u, &count) ==
              QWG_E_INVALID_ARGUMENT && count == 77u);
    CHECK(qwg_arc_flatten(&arc, NAN, NULL, 0u, &count) ==
              QWG_E_INVALID_ARGUMENT && count == 77u);
    arc.rx = -1.0;
    CHECK(qwg_arc_flatten(&arc, 0.01, NULL, 0u, &count) ==
              QWG_E_INVALID_ARGUMENT && count == 77u);
    arc.rx = 10.0;
    arc.rotation_degrees = NAN;
    CHECK(qwg_arc_flatten(&arc, 0.01, NULL, 0u, &count) ==
              QWG_E_NONFINITE && count == 77u);
    arc.rotation_degrees = 0.0;
    CHECK(qwg_arc_flatten(&arc, 0.01, NULL, 0u, NULL) ==
          QWG_E_INVALID_ARGUMENT);
    count = 0u;
    CHECK(qwg_arc_flatten(&arc, 1e-300, NULL, 0u, &count) == QWG_E_LIMIT &&
          count == SIZE_MAX);
}

static void test_arc_point_and_tangent(void) {
    const double pi = 3.14159265358979323846;
    QwgEllipseArc arc;
    QwgPoint p, t;
    QwgPoint kept = {9.0, 8.0};

    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 10.0; arc.ry = 10.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 90.0;
    CHECK(qwg_arc_point(&arc, 0.0, &p) == QWG_OK && NEAR(p.x, 10.0, 1e-12) &&
          NEAR(p.y, 0.0, 1e-12) && qwg_arc_point(&arc, 90.0, &p) == QWG_OK &&
          NEAR(p.x, 0.0, 1e-12) && NEAR(p.y, 10.0, 1e-12));
    /* The angle is periodic and not restricted to the swept range. */
    CHECK(qwg_arc_point(&arc, -90.0, &p) == QWG_OK &&
          NEAR(p.x, 0.0, 1e-12) && NEAR(p.y, -10.0, 1e-12) &&
          qwg_arc_point(&arc, 450.0, &p) == QWG_OK &&
          NEAR(p.x, 0.0, 1e-12) && NEAR(p.y, 10.0, 1e-12));
    /* Circle tangents: derivative in radians, unnormalized (radius 10). */
    CHECK(qwg_arc_tangent(&arc, 0.0, &t) == QWG_OK && NEAR(t.x, 0.0, 1e-12) &&
          NEAR(t.y, 10.0, 1e-12) && qwg_arc_tangent(&arc, 90.0, &t) == QWG_OK &&
          NEAR(t.x, -10.0, 1e-12) && NEAR(t.y, 0.0, 1e-12) &&
          qwg_arc_tangent(&arc, -90.0, &t) == QWG_OK &&
          NEAR(t.x, 10.0, 1e-12) && NEAR(t.y, 0.0, 1e-12));

    /* Rotated ellipse rx=10, ry=5 at 45 degrees. */
    arc.rx = 10.0; arc.ry = 5.0; arc.rotation_degrees = 45.0;
    CHECK(qwg_arc_point(&arc, 0.0, &p) == QWG_OK &&
          NEAR(p.x, 10.0 * sqrt(0.5), 1e-12) &&
          NEAR(p.y, 10.0 * sqrt(0.5), 1e-12) &&
          qwg_arc_point(&arc, 90.0, &p) == QWG_OK &&
          NEAR(p.x, -5.0 * sqrt(0.5), 1e-12) &&
          NEAR(p.y, 5.0 * sqrt(0.5), 1e-12));
    CHECK(qwg_arc_tangent(&arc, 0.0, &t) == QWG_OK &&
          NEAR(t.x, -5.0 * sqrt(0.5), 1e-12) &&
          NEAR(t.y, 5.0 * sqrt(0.5), 1e-12) &&
          qwg_arc_tangent(&arc, 90.0, &t) == QWG_OK &&
          NEAR(t.x, -10.0 * sqrt(0.5), 1e-12) &&
          NEAR(t.y, -10.0 * sqrt(0.5), 1e-12));
    arc.cx = 3.0; arc.cy = -4.0;
    CHECK(qwg_arc_point(&arc, 0.0, &p) == QWG_OK &&
          NEAR(p.x, 3.0 + 10.0 * sqrt(0.5), 1e-12) &&
          NEAR(p.y, -4.0 + 10.0 * sqrt(0.5), 1e-12));
    /* Fully degenerate arc: one point, zero tangent. */
    arc.cx = 3.0; arc.cy = -4.0; arc.rx = 0.0; arc.ry = 0.0;
    arc.rotation_degrees = 30.0; arc.start_degrees = 12.0;
    arc.sweep_degrees = 100.0;
    CHECK(qwg_arc_point(&arc, 77.0, &p) == QWG_OK && p.x == 3.0 &&
          p.y == -4.0 && qwg_arc_tangent(&arc, 77.0, &t) == QWG_OK &&
          t.x == 0.0 && t.y == 0.0);

    /* Errors leave out untouched. */
    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 10.0; arc.ry = 10.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 90.0;
    p = kept; t = kept;
    arc.rx = -1.0;
    CHECK(qwg_arc_point(&arc, 0.0, &p) == QWG_E_INVALID_ARGUMENT &&
          qwg_arc_tangent(&arc, 0.0, &t) == QWG_E_INVALID_ARGUMENT &&
          p.x == 9.0 && p.y == 8.0 && t.x == 9.0 && t.y == 8.0);
    arc.rx = 10.0;
    CHECK(qwg_arc_point(&arc, NAN, &p) == QWG_E_NONFINITE &&
          qwg_arc_tangent(&arc, INFINITY, &t) == QWG_E_NONFINITE &&
          p.x == 9.0 && t.x == 9.0);
    arc.rotation_degrees = NAN;
    CHECK(qwg_arc_point(&arc, 0.0, &p) == QWG_E_NONFINITE &&
          qwg_arc_tangent(&arc, 0.0, &t) == QWG_E_NONFINITE &&
          p.y == 8.0 && t.y == 8.0);
    CHECK(qwg_arc_point(NULL, 0.0, &p) == QWG_E_INVALID_ARGUMENT &&
          qwg_arc_point(&arc, 0.0, NULL) == QWG_E_INVALID_ARGUMENT &&
          qwg_arc_tangent(NULL, 0.0, &t) == QWG_E_INVALID_ARGUMENT &&
          qwg_arc_tangent(&arc, 0.0, NULL) == QWG_E_INVALID_ARGUMENT &&
          p.x == 9.0 && t.x == 9.0);
    arc.rotation_degrees = 0.0;
    arc.cx = 1e308;
    arc.rx = 1e308;
    CHECK(qwg_arc_point(&arc, 0.0, &p) == QWG_E_NONFINITE &&
          p.x == 9.0 && p.y == 8.0);
    /* The tangent at angle 0 does not involve cx/rx here: (0, ry). */
    CHECK(qwg_arc_tangent(&arc, 0.0, &t) == QWG_OK && NEAR(t.x, 0.0, 1e-12) &&
          NEAR(t.y, 10.0, 1e-12));
    (void)pi;
}

static void test_arc_angle_at_point(void) {
    QwgEllipseArc arc;
    QwgPoint p;
    double a = 0.0;
    double kept = 42.5;

    arc.cx = 0.0; arc.cy = 0.0; arc.rx = 10.0; arc.ry = 10.0;
    arc.rotation_degrees = 0.0; arc.start_degrees = 0.0;
    arc.sweep_degrees = 90.0;
    p.x = 10.0; p.y = 0.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK && NEAR(a, 0.0, 1e-9));
    p.x = 0.0; p.y = 10.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK && NEAR(a, 90.0, 1e-9));
    p.x = 0.0; p.y = -10.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK &&
          NEAR(a, -90.0, 1e-9));
    p.x = -10.0; p.y = 0.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK && NEAR(a, 180.0, 1e-9));
    /* Points not on the ellipse map through normalized coordinates too. */
    p.x = 30.0; p.y = 0.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK && NEAR(a, 0.0, 1e-9));
    p.x = 0.0; p.y = -50.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK &&
          NEAR(a, -90.0, 1e-9));
    /* The center has no direction: atan2(0,0) = 0. */
    p.x = 0.0; p.y = 0.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK && a == 0.0);

    /* Rotated ellipse: inverse of qwg_arc_point at 30, -120 and 200 deg. */
    arc.rx = 10.0; arc.ry = 5.0; arc.rotation_degrees = 45.0;
    arc.start_degrees = 10.0; arc.sweep_degrees = 50.0;
    CHECK(qwg_arc_point(&arc, 30.0, &p) == QWG_OK &&
          qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK &&
          NEAR(a, 30.0, 1e-9));
    CHECK(qwg_arc_point(&arc, -120.0, &p) == QWG_OK &&
          qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK &&
          NEAR(a, -120.0, 1e-9));
    /* 200 degrees normalizes to -160 in (-180, 180]. */
    CHECK(qwg_arc_point(&arc, 200.0, &p) == QWG_OK &&
          qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK &&
          NEAR(a, -160.0, 1e-9));
    /* Center (3,-4) of a shifted rotated ellipse: angle 0. */
    arc.cx = 3.0; arc.cy = -4.0;
    p.x = 3.0; p.y = -4.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_OK && a == 0.0);

    /* Errors leave *out_degrees untouched. */
    a = kept;
    arc.rx = 0.0;
    p.x = 3.0 + 1.0; p.y = -4.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_E_INVALID_ARGUMENT &&
          a == kept);
    arc.rx = 10.0; arc.ry = -5.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_E_INVALID_ARGUMENT &&
          a == kept);
    arc.ry = 5.0;
    p.x = NAN; p.y = 0.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_E_NONFINITE && a == kept);
    p.x = 3.0; p.y = -4.0;
    arc.rotation_degrees = NAN;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_E_NONFINITE && a == kept);
    arc.rotation_degrees = 45.0;
    CHECK(qwg_arc_angle_at_point(NULL, p, &a) == QWG_E_INVALID_ARGUMENT &&
          qwg_arc_angle_at_point(&arc, p, NULL) == QWG_E_INVALID_ARGUMENT &&
          a == kept);
    /* dx overflows to infinity. */
    arc.cx = -1e308; arc.cy = 0.0; arc.rotation_degrees = 0.0;
    p.x = 1e308; p.y = 0.0;
    CHECK(qwg_arc_angle_at_point(&arc, p, &a) == QWG_E_NONFINITE && a == kept);
}

static void test_matrices(void) {
    QwgMatrix identity = qwg_matrix_identity();
    QwgMatrix translate = qwg_matrix_translate(3.0, -2.0);
    QwgMatrix scale = qwg_matrix_scale(2.0, 4.0);
    QwgMatrix composite;
    QwgMatrix inverse;
    QwgMatrix bad = {1.0, 2.0, 2.0, 4.0, 5.0, 6.0};
    QwgMatrix untouched = bad;
    QwgPoint p;
    QwgPoint q;

    CHECK(identity.a == 1.0 && identity.d == 1.0 && identity.b == 0.0 &&
          identity.c == 0.0 && identity.e == 0.0 && identity.f == 0.0);
    CHECK(qwg_matrix_apply_point(&identity, 7.5, -3.25, &p) == QWG_OK);
    CHECK(p.x == 7.5 && p.y == -3.25);
    CHECK(qwg_matrix_multiply(&translate, &scale, &composite) == QWG_OK);
    CHECK(qwg_matrix_apply_point(&composite, 1.0, 1.0, &p) == QWG_OK);
    CHECK(p.x == 8.0 && p.y == -4.0);
    CHECK(qwg_matrix_inverse(&composite, &inverse) == QWG_OK);
    CHECK(qwg_matrix_apply_point(&inverse, p.x, p.y, &q) == QWG_OK);
    CHECK(NEAR(q.x, 1.0, 1e-12) && NEAR(q.y, 1.0, 1e-12));
    {
        QwgMatrix rotate = qwg_matrix_rotate(90.0);
        CHECK(qwg_matrix_apply_point(&rotate, 1.0, 0.0, &p) == QWG_OK);
        CHECK(NEAR(p.x, 0.0, 1e-12) && NEAR(p.y, 1.0, 1e-12));
    }
    CHECK(qwg_matrix_inverse(&bad, &untouched) == QWG_E_DEGENERATE);
    CHECK(same_matrix(&untouched, &bad));
    {
        QwgMatrix singular = qwg_matrix_scale(0.0, 1.0);
        CHECK(qwg_matrix_inverse(&singular, &untouched) == QWG_E_DEGENERATE);
        CHECK(same_matrix(&untouched, &bad));
    }
    {
        QwgMatrix nonfinite = qwg_matrix_identity();
        nonfinite.a = NAN;
        CHECK(qwg_matrix_multiply(&identity, &nonfinite, &untouched) == QWG_E_NONFINITE);
        CHECK(same_matrix(&untouched, &bad));
        CHECK(qwg_matrix_apply_point(&nonfinite, 1.0, 2.0, &q) == QWG_E_NONFINITE);
    }
    CHECK(qwg_matrix_multiply(NULL, &identity, &untouched) == QWG_E_INVALID_ARGUMENT);
    CHECK(qwg_matrix_apply_point(&identity, INFINITY, 0.0, &q) == QWG_E_NONFINITE);
}

static void test_curves(void) {
    const QwgPoint a = {0.0, 0.0};
    const QwgPoint b = {4.0, 2.0};
    const QwgPoint q1 = {2.0, 4.0};
    const QwgPoint p2 = {4.0, 0.0};
    const QwgPoint c1 = {0.0, 3.0};
    const QwgPoint c2 = {3.0, 3.0};
    const QwgPoint p3 = {3.0, 0.0};
    QwgPoint out = {77.0, 77.0};
    QwgPoint kept = {77.0, 77.0};

    CHECK(qwg_point_lerp(&a, &b, 0.25, &out) == QWG_OK);
    CHECK(out.x == 1.0 && out.y == 0.5);
    CHECK(qwg_curve_quadratic_eval(&a, &q1, &p2, 0.0, &out) == QWG_OK);
    CHECK(out.x == 0.0 && out.y == 0.0);
    CHECK(qwg_curve_quadratic_eval(&a, &q1, &p2, 0.5, &out) == QWG_OK);
    CHECK(out.x == 2.0 && out.y == 2.0);
    CHECK(qwg_curve_quadratic_eval(&a, &q1, &p2, 1.0, &out) == QWG_OK);
    CHECK(out.x == 4.0 && out.y == 0.0);
    CHECK(qwg_curve_cubic_eval(&a, &c1, &c2, &p3, 0.5, &out) == QWG_OK);
    CHECK(out.x == 1.5 && out.y == 2.25);
    CHECK(qwg_curve_cubic_eval(&a, &c1, &c2, &p3, 0.0, &out) == QWG_OK);
    CHECK(out.x == 0.0 && out.y == 0.0);
    CHECK(qwg_curve_cubic_eval(&a, &c1, &c2, &p3, 1.0, &out) == QWG_OK);
    CHECK(out.x == 3.0 && out.y == 0.0);
    CHECK(qwg_curve_cubic_eval(&a, &c1, &c2, &p3, NAN, &out) == QWG_E_NONFINITE);
    CHECK(out.x == 3.0 && out.y == 0.0);
    CHECK(qwg_point_lerp(NULL, &b, 0.5, &kept) == QWG_E_INVALID_ARGUMENT);
    CHECK(kept.x == 77.0 && kept.y == 77.0);
}

static void test_point_distance(void) {
    const QwgPoint origin = {0.0, 0.0};
    const QwgPoint p34 = {3.0, 4.0};
    const QwgPoint neg = {-1.5, 2.25};
    const QwgPoint neg2 = {2.5, -0.75};
    const QwgPoint big = {1e308, 1e308};
    const QwgPoint negbig = {-1e308, 0.0};
    const QwgPoint posbig = {1e308, 0.0};
    const QwgPoint large = {1e154, 0.0};
    const QwgPoint nanpt = {NAN, 0.0};
    const QwgPoint infpt = {0.0, INFINITY};
    const QwgPoint ninfpt = {0.0, -INFINITY};
    double d = 77.0;

    CHECK(qwg_point_distance(&origin, &p34, &d) == QWG_OK && d == 5.0);
    CHECK(qwg_point_distance(&p34, &origin, &d) == QWG_OK && d == 5.0);
    CHECK(qwg_point_distance(&origin, &origin, &d) == QWG_OK && d == 0.0);
    CHECK(qwg_point_distance(&neg, &neg2, &d) == QWG_OK &&
          fabs(d - 5.0) < 1e-12);
    d = 77.0;
    CHECK(qwg_point_distance(NULL, &p34, &d) == QWG_E_INVALID_ARGUMENT &&
          d == 77.0);
    CHECK(qwg_point_distance(&origin, NULL, &d) == QWG_E_INVALID_ARGUMENT &&
          d == 77.0);
    CHECK(qwg_point_distance(&origin, &p34, NULL) == QWG_E_INVALID_ARGUMENT);
    CHECK(qwg_point_distance(&nanpt, &origin, &d) == QWG_E_NONFINITE &&
          d == 77.0);
    CHECK(qwg_point_distance(&origin, &infpt, &d) == QWG_E_NONFINITE &&
          d == 77.0);
    CHECK(qwg_point_distance(&ninfpt, &origin, &d) == QWG_E_NONFINITE &&
          d == 77.0);
    CHECK(qwg_point_distance(&origin, &big, &d) == QWG_E_NONFINITE &&
          d == 77.0);
    CHECK(qwg_point_distance(&negbig, &posbig, &d) == QWG_E_NONFINITE &&
          d == 77.0);
    CHECK(qwg_point_distance(&origin, &large, &d) == QWG_OK &&
          fabs(d - 1e154) <= 1e145);
}

static void test_curve_bounds(void) {
    static const QwgPoint qa[3] = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    static const QwgPoint qb[3] = {{0.0, 0.0}, {4.0, 4.0}, {1.0, 0.0}};
    static const QwgPoint qline[3] = {{0.0, 0.0}, {1.0, 1.0}, {2.0, 2.0}};
    static const QwgPoint ca[4] = {
        {0.0, 0.0}, {0.0, 3.0}, {3.0, 3.0}, {3.0, 0.0}};
    static const QwgPoint cb[4] = {
        {0.0, 0.0}, {6.0, 8.0}, {3.0, -4.0}, {9.0, 2.0}};
    static const QwgPoint cc[4] = {
        {0.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}, {10.0, 0.0}};
    static const QwgPoint cd[4] = {
        {0.0, 0.0}, {0.0, 5.0}, {10.0, 5.0}, {10.0, 0.0}};
    static const QwgPoint ce[4] = {
        {2.0, 2.0}, {2.0, 2.0}, {2.0, 2.0}, {2.0, 2.0}};
    static const QwgPoint cf[4] = {
        {0.0, 0.0}, {0.0, 0.0}, {10.0, 10.0}, {10.0, 10.0}};
    QwgRect r;
    QwgRect kept = {11.0, 12.0, 13.0, 14.0};
    QwgPoint bad = {NAN, 0.0};
    QwgPoint inf = {INFINITY, 0.0};
    QwgPoint p;
    size_t i;
    int inside = 1;

    CHECK(qwg_curve_quadratic_bounds(&qa[0], &qa[1], &qa[2], &r) == QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 4.0, 1e-12) && NEAR(r.y1, 2.0, 1e-12));
    CHECK(qwg_curve_quadratic_bounds(&qb[0], &qb[1], &qb[2], &r) == QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 16.0 / 7.0, 1e-9) && NEAR(r.y1, 2.0, 1e-12));
    CHECK(qwg_curve_quadratic_bounds(&qline[0], &qline[1], &qline[2], &r) ==
          QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 2.0, 1e-12) && NEAR(r.y1, 2.0, 1e-12));

    CHECK(qwg_curve_cubic_bounds(&ca[0], &ca[1], &ca[2], &ca[3], &r) ==
          QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 3.0, 1e-12) && NEAR(r.y1, 2.25, 1e-12));
    CHECK(qwg_curve_cubic_bounds(&cb[0], &cb[1], &cb[2], &cb[3], &r) ==
          QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-9) && NEAR(r.y0, 0.0, 1e-9) &&
          NEAR(r.x1, 9.0, 1e-9) && NEAR(r.y1, 2.854022245469, 1e-9));
    CHECK(qwg_curve_cubic_bounds(&cc[0], &cc[1], &cc[2], &cc[3], &r) ==
          QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 10.0, 1e-12) && NEAR(r.y1, 7.5, 1e-12));
    CHECK(qwg_curve_cubic_bounds(&cd[0], &cd[1], &cd[2], &cd[3], &r) ==
          QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 10.0, 1e-12) && NEAR(r.y1, 3.75, 1e-12));
    CHECK(qwg_curve_cubic_bounds(&ce[0], &ce[1], &ce[2], &ce[3], &r) ==
          QWG_OK);
    CHECK(r.x0 == 2.0 && r.y0 == 2.0 && r.x1 == 2.0 && r.y1 == 2.0);
    CHECK(qwg_curve_cubic_bounds(&cf[0], &cf[1], &cf[2], &cf[3], &r) ==
          QWG_OK);
    CHECK(NEAR(r.x0, 0.0, 1e-12) && NEAR(r.y0, 0.0, 1e-12) &&
          NEAR(r.x1, 10.0, 1e-12) && NEAR(r.y1, 10.0, 1e-12));

    /* Dense samples stay inside the computed bounds (both families). */
    CHECK(qwg_curve_quadratic_bounds(&qb[0], &qb[1], &qb[2], &r) == QWG_OK);
    for (i = 0u; i <= 200u && inside; ++i) {
        double t = (double)i / 200.0;
        if (qwg_curve_quadratic_eval(&qb[0], &qb[1], &qb[2], t, &p) !=
                QWG_OK ||
            p.x < r.x0 - 1e-9 || p.x > r.x1 + 1e-9 || p.y < r.y0 - 1e-9 ||
            p.y > r.y1 + 1e-9) {
            inside = 0;
        }
    }
    CHECK(inside == 1);
    inside = 1;
    CHECK(qwg_curve_cubic_bounds(&cb[0], &cb[1], &cb[2], &cb[3], &r) ==
          QWG_OK);
    for (i = 0u; i <= 200u && inside; ++i) {
        double t = (double)i / 200.0;
        if (qwg_curve_cubic_eval(&cb[0], &cb[1], &cb[2], &cb[3], t, &p) !=
                QWG_OK ||
            p.x < r.x0 - 1e-9 || p.x > r.x1 + 1e-9 || p.y < r.y0 - 1e-9 ||
            p.y > r.y1 + 1e-9) {
            inside = 0;
        }
    }
    CHECK(inside == 1);

    /* Invalid arguments and non-finite inputs leave the output untouched. */
    CHECK(qwg_curve_quadratic_bounds(NULL, &qa[1], &qa[2], &kept) ==
              QWG_E_INVALID_ARGUMENT &&
          kept.x0 == 11.0 && kept.y0 == 12.0 && kept.x1 == 13.0 &&
          kept.y1 == 14.0);
    CHECK(qwg_curve_cubic_bounds(&ca[0], &ca[1], &ca[2], NULL, &kept) ==
              QWG_E_INVALID_ARGUMENT &&
          kept.x0 == 11.0 && kept.y1 == 14.0);
    CHECK(qwg_curve_quadratic_bounds(&bad, &qa[1], &qa[2], &kept) ==
              QWG_E_NONFINITE &&
          kept.x0 == 11.0 && kept.x1 == 13.0);
    CHECK(qwg_curve_cubic_bounds(&ca[0], &ca[1], &inf, &ca[3], &kept) ==
              QWG_E_NONFINITE &&
          kept.y0 == 12.0 && kept.y1 == 14.0);
}

static void test_curve_extrema(void) {
    static const QwgPoint qarch[3] = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    static const QwgPoint qtwo[3] = {{0.0, 0.0}, {4.0, 4.0}, {0.0, 2.0}};
    static const QwgPoint qstraight[3] = {{0.0, 0.0}, {1.0, 1.0}, {2.0, 2.0}};
    static const QwgPoint cmix[4] = {
        {0.0, 0.0}, {6.0, 3.0}, {2.0, 0.0}, {4.0, 1.0}};
    static const QwgPoint cdiag[4] = {
        {0.0, 5.0}, {6.0, 11.0}, {2.0, 7.0}, {4.0, 9.0}};
    static const QwgPoint cmono[4] = {
        {0.0, 0.0}, {1.0, 1.0}, {2.0, 2.0}, {3.0, 3.0}};
    static const QwgPoint cpoint[4] = {
        {7.0, 7.0}, {7.0, 7.0}, {7.0, 7.0}, {7.0, 7.0}};
    QwgPoint nan_point = {NAN, 0.0};
    double t[4];
    size_t n = 77u;

    /* Quadratic arch: y has one extremum at t=0.5, x is linear. */
    CHECK(qwg_curve_quadratic_extrema(&qarch[0], &qarch[1], &qarch[2], NULL,
                                      &n) == QWG_OK &&
          n == 1u);
    t[0] = t[1] = -9.0;
    CHECK(qwg_curve_quadratic_extrema(&qarch[0], &qarch[1], &qarch[2], t, &n) ==
              QWG_OK &&
          n == 1u && NEAR(t[0], 0.5, 1e-12));

    /* x extreme at 0.5, y extreme at 2/3: sorted ascending. */
    t[0] = t[1] = t[2] = t[3] = -9.0;
    CHECK(qwg_curve_quadratic_extrema(&qtwo[0], &qtwo[1], &qtwo[2], t, &n) ==
              QWG_OK &&
          n == 2u && NEAR(t[0], 0.5, 1e-12) &&
          NEAR(t[1], 2.0 / 3.0, 1e-12));

    /* Cubic: x'(t)=0 at 0.5 and 0.75; y'(t)=0 at (12 -/+ sqrt(24))/20;
     * the merged list has four values in ascending order. */
    t[0] = t[1] = t[2] = t[3] = -9.0;
    CHECK(qwg_curve_cubic_extrema(&cmix[0], &cmix[1], &cmix[2], &cmix[3], t,
                                  &n) == QWG_OK &&
          n == 4u && NEAR(t[0], (12.0 - sqrt(24.0)) / 20.0, 1e-9) &&
          NEAR(t[1], 0.5, 1e-12) && NEAR(t[2], 0.75, 1e-12) &&
          NEAR(t[3], (12.0 + sqrt(24.0)) / 20.0, 1e-9));

    /* Both axes share the same derivative polynomial: the two parameters
     * are reported once each, not twice. */
    t[0] = t[1] = t[2] = t[3] = -9.0;
    CHECK(qwg_curve_cubic_extrema(&cdiag[0], &cdiag[1], &cdiag[2], &cdiag[3],
                                  t, &n) == QWG_OK &&
          n == 2u && NEAR(t[0], 0.5, 1e-12) && NEAR(t[1], 0.75, 1e-12));

    /* Monotone / point curves have no interior extrema. */
    CHECK(qwg_curve_cubic_extrema(&cmono[0], &cmono[1], &cmono[2], &cmono[3],
                                  t, &n) == QWG_OK &&
          n == 0u);
    CHECK(qwg_curve_cubic_extrema(&cpoint[0], &cpoint[1], &cpoint[2],
                                  &cpoint[3], t, &n) == QWG_OK &&
          n == 0u);
    CHECK(qwg_curve_quadratic_extrema(&qstraight[0], &qstraight[1],
                                      &qstraight[2], t, &n) == QWG_OK &&
          n == 0u);

    /* Argument / non-finite errors leave the count and output untouched. */
    n = 77u;
    t[0] = -9.0;
    CHECK(qwg_curve_quadratic_extrema(NULL, &qarch[1], &qarch[2], t, &n) ==
              QWG_E_INVALID_ARGUMENT &&
          n == 77u && t[0] == -9.0);
    CHECK(qwg_curve_cubic_extrema(&cmix[0], &cmix[1], &cmix[2], &cmix[3], t,
                                  NULL) == QWG_E_INVALID_ARGUMENT);
    CHECK(qwg_curve_quadratic_extrema(&qarch[0], &nan_point, &qarch[2], t,
                                      &n) == QWG_E_NONFINITE &&
          n == 77u && t[0] == -9.0);
    CHECK(qwg_curve_cubic_extrema(&cmix[0], &cmix[1], &nan_point, &cmix[3], t,
                                  &n) == QWG_E_NONFINITE &&
          n == 77u && t[0] == -9.0);
}

static int point_near(const QwgPoint *a, const QwgPoint *b, double eps) {
    return fabs(a->x - b->x) <= eps && fabs(a->y - b->y) <= eps;
}

static void test_curve_split(void) {
    static const QwgPoint q[3] = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    static const QwgPoint ql[3] = {{0.0, 0.0}, {1.0, 2.0}, {2.0, 2.0}};
    static const QwgPoint qr[3] = {{2.0, 2.0}, {3.0, 2.0}, {4.0, 0.0}};
    static const QwgPoint c[4] = {
        {0.0, 0.0}, {0.0, 3.0}, {3.0, 3.0}, {3.0, 0.0}};
    static const QwgPoint cl[4] = {
        {0.0, 0.0}, {0.0, 1.5}, {0.75, 2.25}, {1.5, 2.25}};
    static const QwgPoint cr[4] = {
        {1.5, 2.25}, {2.25, 2.25}, {3.0, 1.5}, {3.0, 0.0}};
    static const QwgPoint cb[4] = {
        {0.0, 0.0}, {6.0, 8.0}, {3.0, -4.0}, {9.0, 2.0}};
    QwgPoint left[4], right[4];
    QwgPoint kept_left[4] = {{9.0, 9.0}, {9.0, 9.0}, {9.0, 9.0}, {9.0, 9.0}};
    QwgPoint kept_right[4] = {{8.0, 8.0}, {8.0, 8.0}, {8.0, 8.0}, {8.0, 8.0}};
    QwgPoint nan_point = {NAN, 1.0};
    size_t i;
    int ok;

    CHECK(qwg_curve_quadratic_split(&q[0], &q[1], &q[2], 0.5, left, right) ==
          QWG_OK);
    ok = 1;
    for (i = 0u; i < 3u; ++i) {
        if (!point_near(&left[i], &ql[i], 1e-12) ||
            !point_near(&right[i], &qr[i], 1e-12)) {
            ok = 0;
        }
    }
    CHECK(ok == 1);
    CHECK(qwg_curve_cubic_split(&c[0], &c[1], &c[2], &c[3], 0.5, left,
                                right) == QWG_OK);
    ok = 1;
    for (i = 0u; i < 4u; ++i) {
        if (!point_near(&left[i], &cl[i], 1e-12) ||
            !point_near(&right[i], &cr[i], 1e-12)) {
            ok = 0;
        }
    }
    CHECK(ok == 1);

    /* Sub-curves reproduce the original: left(u)=C(t*u),
     * right(u)=C(t+(1-t)*u). */
    CHECK(qwg_curve_quadratic_split(&q[0], &q[1], &q[2], 0.25, left, right) ==
          QWG_OK);
    ok = 1;
    for (i = 0u; i <= 20u && ok; ++i) {
        double u = (double)i / 20.0;
        QwgPoint a, b, orig, got;
        if (qwg_curve_quadratic_eval(&left[0], &left[1], &left[2], u, &got) !=
                QWG_OK ||
            qwg_curve_quadratic_eval(&q[0], &q[1], &q[2], 0.25 * u, &orig) !=
                QWG_OK ||
            !point_near(&got, &orig, 1e-12)) {
            ok = 0;
            break;
        }
        if (qwg_curve_quadratic_eval(&right[0], &right[1], &right[2], u,
                                     &a) != QWG_OK ||
            qwg_curve_quadratic_eval(&q[0], &q[1], &q[2],
                                     0.25 + 0.75 * u, &b) != QWG_OK ||
            !point_near(&a, &b, 1e-12)) {
            ok = 0;
        }
    }
    CHECK(ok == 1);
    CHECK(qwg_curve_cubic_split(&c[0], &c[1], &c[2], &c[3], 0.35, left,
                                right) == QWG_OK);
    ok = 1;
    for (i = 0u; i <= 20u && ok; ++i) {
        double u = (double)i / 20.0;
        QwgPoint a, b, got;
        if (qwg_curve_cubic_eval(&left[0], &left[1], &left[2], &left[3], u,
                                 &got) != QWG_OK ||
            qwg_curve_cubic_eval(&c[0], &c[1], &c[2], &c[3], 0.35 * u,
                                 &a) != QWG_OK ||
            !point_near(&got, &a, 1e-12)) {
            ok = 0;
            break;
        }
        if (qwg_curve_cubic_eval(&right[0], &right[1], &right[2], &right[3],
                                 u, &a) != QWG_OK ||
            qwg_curve_cubic_eval(&c[0], &c[1], &c[2], &c[3],
                                 0.35 + 0.65 * u, &b) != QWG_OK ||
            !point_near(&a, &b, 1e-12)) {
            ok = 0;
        }
    }
    CHECK(ok == 1);

    /* Tight bounds of the two halves together equal the original bounds. */
    CHECK(qwg_curve_cubic_split(&cb[0], &cb[1], &cb[2], &cb[3], 0.35, left,
                                right) == QWG_OK);
    {
        QwgRect original, lb, rb, united;
        CHECK(qwg_curve_cubic_bounds(&cb[0], &cb[1], &cb[2], &cb[3],
                                     &original) == QWG_OK &&
                  qwg_curve_cubic_bounds(&left[0], &left[1], &left[2],
                                         &left[3], &lb) == QWG_OK &&
                  qwg_curve_cubic_bounds(&right[0], &right[1], &right[2],
                                         &right[3], &rb) == QWG_OK);
        united.x0 = lb.x0 < rb.x0 ? lb.x0 : rb.x0;
        united.y0 = lb.y0 < rb.y0 ? lb.y0 : rb.y0;
        united.x1 = lb.x1 > rb.x1 ? lb.x1 : rb.x1;
        united.y1 = lb.y1 > rb.y1 ? lb.y1 : rb.y1;
        CHECK(NEAR(united.x0, original.x0, 1e-9) &&
              NEAR(united.y0, original.y0, 1e-9) &&
              NEAR(united.x1, original.x1, 1e-9) &&
              NEAR(united.y1, original.y1, 1e-9));
    }

    /* t=0 keeps the whole curve on the right, t=1 on the left; the other
     * sub-curve collapses to the endpoint. */
    CHECK(qwg_curve_quadratic_split(&q[0], &q[1], &q[2], 0.0, left, right) ==
              QWG_OK &&
          point_near(&left[0], &q[0], 1e-12) &&
          point_near(&left[1], &q[0], 1e-12) &&
          point_near(&left[2], &q[0], 1e-12) &&
          point_near(&right[0], &q[0], 1e-12) &&
          point_near(&right[1], &q[1], 1e-12) &&
          point_near(&right[2], &q[2], 1e-12));
    CHECK(qwg_curve_cubic_split(&c[0], &c[1], &c[2], &c[3], 1.0, left,
                                right) == QWG_OK &&
              point_near(&left[0], &c[0], 1e-12) &&
              point_near(&left[1], &c[1], 1e-12) &&
              point_near(&left[2], &c[2], 1e-12) &&
              point_near(&left[3], &c[3], 1e-12) &&
              point_near(&right[0], &c[3], 1e-12) &&
              point_near(&right[1], &c[3], 1e-12) &&
              point_near(&right[2], &c[3], 1e-12) &&
              point_near(&right[3], &c[3], 1e-12));

    /* Invalid and non-finite inputs leave both outputs untouched. */
    CHECK(qwg_curve_quadratic_split(NULL, &q[1], &q[2], 0.5, kept_left,
                                    kept_right) == QWG_E_INVALID_ARGUMENT &&
              kept_left[0].x == 9.0 && kept_right[0].y == 8.0);
    CHECK(qwg_curve_cubic_split(&c[0], &c[1], &c[2], &c[3], 0.5, NULL,
                                kept_right) == QWG_E_INVALID_ARGUMENT &&
              kept_right[3].y == 8.0);
    CHECK(qwg_curve_quadratic_split(&q[0], &nan_point, &q[2], 0.5,
                                    kept_left, kept_right) ==
              QWG_E_NONFINITE &&
              kept_left[0].x == 9.0 && kept_left[3].x == 9.0 &&
              kept_right[0].x == 8.0);
    CHECK(qwg_curve_cubic_split(&c[0], &c[1], &c[2], &c[3], INFINITY,
                                kept_left, kept_right) == QWG_E_NONFINITE &&
              kept_left[3].x == 9.0 && kept_right[0].x == 8.0 &&
              kept_right[3].y == 8.0);
}

static double segment_distance2(const QwgPoint *a, const QwgPoint *b,
                                const QwgPoint *p) {
    double dx = b->x - a->x;
    double dy = b->y - a->y;
    double len2 = dx * dx + dy * dy;
    double t = 0.0;
    double qx, qy;
    if (len2 > 0.0) {
        t = ((p->x - a->x) * dx + (p->y - a->y) * dy) / len2;
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;
    }
    qx = a->x + t * dx - p->x;
    qy = a->y + t * dy - p->y;
    return qx * qx + qy * qy;
}

static double polyline_distance2(const QwgPoint *pts, size_t count,
                                 const QwgPoint *p) {
    double best = 1e300;
    size_t i;
    for (i = 0u; i + 1u < count; ++i) {
        double d = segment_distance2(&pts[i], &pts[i + 1u], p);
        if (d < best) best = d;
    }
    return best;
}

static void test_curve_flatten(void) {
    static const QwgPoint quad[3] = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    static const QwgPoint line[3] = {{0.0, 0.0}, {1.0, 1.0}, {2.0, 2.0}};
    static const QwgPoint cub[4] = {
        {0.0, 0.0}, {6.0, 8.0}, {3.0, -4.0}, {9.0, 2.0}};
    static const QwgPoint dot[4] = {
        {5.0, 5.0}, {5.0, 5.0}, {5.0, 5.0}, {5.0, 5.0}};
    static const double tol = 0.05;
    QwgPoint pts[4096];
    QwgPoint kept[8];
    QwgPoint nan_point = {NAN, 0.0};
    size_t n = 999u;
    size_t need_q = 0u;
    size_t need_c = 0u;
    size_t i;
    int ok;

    /* A straight quadratic is already flat: exactly two points. */
    CHECK(qwg_curve_quadratic_flatten(&line[0], &line[1], &line[2], 0.01,
                                      pts, 4096u, &n) == QWG_OK &&
          n == 2u && pts[0].x == 0.0 && pts[0].y == 0.0 &&
          pts[1].x == 2.0 && pts[1].y == 2.0);

    /* Quadratic arch: count query, short-capacity refusal, then real write. */
    n = 0u;
    CHECK(qwg_curve_quadratic_flatten(&quad[0], &quad[1], &quad[2], tol, NULL,
                                      0u, &n) == QWG_OK &&
          n >= 3u && n < 200u);
    need_q = n;
    for (i = 0u; i < 8u; ++i) {
        kept[i].x = 77.0;
        kept[i].y = 88.0;
    }
    n = 0u;
    CHECK(qwg_curve_quadratic_flatten(&quad[0], &quad[1], &quad[2], tol, kept,
                                      need_q - 1u, &n) == QWG_E_LIMIT &&
          n == need_q && kept[0].x == 77.0 && kept[0].y == 88.0);
    n = 0u;
    CHECK(qwg_curve_quadratic_flatten(&quad[0], &quad[1], &quad[2], tol, pts,
                                      4096u, &n) == QWG_OK &&
          n == need_q && pts[0].x == 0.0 && pts[0].y == 0.0 &&
          pts[n - 1u].x == 4.0 && pts[n - 1u].y == 0.0);
    ok = 1;
    for (i = 0u; i <= 200u && ok; ++i) {
        QwgPoint p;
        if (qwg_curve_quadratic_eval(&quad[0], &quad[1], &quad[2],
                                     (double)i / 200.0, &p) != QWG_OK ||
            polyline_distance2(pts, n, &p) > tol * tol * (1.0 + 1e-6)) {
            ok = 0;
        }
    }
    CHECK(ok == 1);
    ok = 1;
    for (i = 1u; i < n; ++i) {
        if (pts[i].x < pts[i - 1u].x) ok = 0;
    }
    CHECK(ok == 1);

    /* Cubic with interior y maximum and negative excursion. */
    n = 0u;
    CHECK(qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], tol,
                                  NULL, 0u, &n) == QWG_OK &&
          n >= 3u && n < 1000u);
    need_c = n;
    for (i = 0u; i < 8u; ++i) {
        kept[i].x = 66.0;
        kept[i].y = 55.0;
    }
    n = 0u;
    CHECK(qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], tol,
                                  kept, need_c - 1u, &n) == QWG_E_LIMIT &&
          n == need_c && kept[0].x == 66.0 && kept[7].y == 55.0);
    n = 0u;
    CHECK(qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], tol,
                                  pts, 4096u, &n) == QWG_OK &&
          n == need_c && pts[0].x == 0.0 && pts[0].y == 0.0 &&
          pts[n - 1u].x == 9.0 && pts[n - 1u].y == 2.0);
    ok = 1;
    for (i = 0u; i <= 200u && ok; ++i) {
        QwgPoint p;
        if (qwg_curve_cubic_eval(&cub[0], &cub[1], &cub[2], &cub[3],
                                 (double)i / 200.0, &p) != QWG_OK ||
            polyline_distance2(pts, n, &p) > tol * tol * (1.0 + 1e-6)) {
            ok = 0;
        }
    }
    CHECK(ok == 1);

    /* A degenerate cubic collapses to its two identical endpoints. */
    n = 0u;
    CHECK(qwg_curve_cubic_flatten(&dot[0], &dot[1], &dot[2], &dot[3], 0.1,
                                  pts, 4096u, &n) == QWG_OK &&
          n == 2u && pts[0].x == 5.0 && pts[0].y == 5.0 &&
          pts[1].x == 5.0 && pts[1].y == 5.0);

    /* Tolerance too small to reach flatness within depth 20 -> QWG_E_LIMIT;
     * *out_count is left untouched on that error. */
    n = 4242u;
    CHECK(qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], 1e-300,
                                  NULL, 0u, &n) == QWG_E_LIMIT &&
          n == 4242u);

    /* Argument validation. */
    n = 4242u;
    CHECK(qwg_curve_quadratic_flatten(NULL, &quad[1], &quad[2], tol, pts,
                                      4096u, &n) == QWG_E_INVALID_ARGUMENT &&
          qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], tol, pts,
                                  4096u, NULL) == QWG_E_INVALID_ARGUMENT &&
          qwg_curve_quadratic_flatten(&quad[0], &quad[1], &quad[2], 0.0, pts,
                                      4096u, &n) == QWG_E_INVALID_ARGUMENT &&
          qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], -1.0,
                                  pts, 4096u, &n) == QWG_E_INVALID_ARGUMENT &&
          n == 4242u);
    CHECK(qwg_curve_quadratic_flatten(&quad[0], &nan_point, &quad[2], tol, pts,
                                      4096u, &n) == QWG_E_NONFINITE &&
          qwg_curve_cubic_flatten(&cub[0], &cub[1], &cub[2], &cub[3], NAN, pts,
                                  4096u, &n) == QWG_E_NONFINITE &&
          n == 4242u);
}

static void test_mapping(void) {
    const QwgPageInfo page = {{10.0, 20.0, 210.0, 420.0}, 0, 1.0};
    const QwgPageInfo page_u = {{10.0, 20.0, 210.0, 420.0}, 0, 2.0};
    QwgDisplayMapping map;
    QwgDisplayMapping copy;
    double x;
    double y;
    double ux;
    double uy;

    CHECK(qwg_display_mapping_init(&page, NULL, 2.0, 0, 0, &map) == QWG_OK);
    CHECK(map.rotation == 0 && map.page_width == 200.0 && map.page_height == 400.0);
    CHECK(map.width == 400 && map.height == 800 && map.viewport.x0 == 0.0 &&
          map.viewport.x1 == 200.0);
    CHECK(qwg_display_mapping_user_to_display(&map, 10.0, 420.0, &x, &y) == QWG_OK);
    CHECK(x == 0.0 && y == 0.0);
    CHECK(qwg_display_mapping_user_to_device(&map, 110.0, 320.0, &x, &y) == QWG_OK);
    CHECK(x == 200.0 && y == 200.0);
    CHECK(qwg_display_mapping_device_to_user(&map, 200.0, 200.0, &ux, &uy) == QWG_OK);
    CHECK(NEAR(ux, 110.0, 1e-12) && NEAR(uy, 320.0, 1e-12));
    CHECK(qwg_display_mapping_device_center_to_user(&map, 0, 0, &ux, &uy) == QWG_OK);
    CHECK(NEAR(ux, 10.25, 1e-12) && NEAR(uy, 419.75, 1e-12));
    CHECK(qwg_display_mapping_device_center_to_user(&map, -1, 0, &ux, &uy) ==
          QWG_E_INVALID_ARGUMENT);
    CHECK(qwg_display_mapping_user_in_page(&map, 210.0, 420.0) == 1);
    CHECK(qwg_display_mapping_user_in_page(&map, 9.999, 100.0) == 0);
    CHECK(qwg_display_mapping_device_in_bounds(&map, 400.0, 800.0) == 1);
    CHECK(qwg_display_mapping_device_in_bounds(&map, 400.001, 800.0) == 0);

    CHECK(qwg_display_mapping_init(&page_u, NULL, 1.0, 0, 0, &map) == QWG_OK);
    CHECK(map.page_width == 400.0 && map.page_height == 800.0 && map.user_unit == 2.0);

    /* Authored rotations, including normalization of a negative angle. */
    {
        static const int rotations[] = {90, 180, 270, -90, 450};
        static const int expected[] = {90, 180, 270, 270, 90};
        size_t i;
        for (i = 0; i < sizeof(rotations) / sizeof(rotations[0]); i++) {
            QwgPageInfo rotated = page;
            double w = 200.0;
            double h = 400.0;
            rotated.rotation = rotations[i];
            CHECK(qwg_display_mapping_init(&rotated, NULL, 1.0, 0, 0, &map) == QWG_OK);
            CHECK(map.rotation == expected[i]);
            if (expected[i] == 90 || expected[i] == 270) {
                CHECK(map.page_width == h && map.page_height == w);
            } else {
                CHECK(map.page_width == w && map.page_height == h);
            }
            CHECK(qwg_display_mapping_user_to_device(&map, 110.0, 220.0, &x, &y) == QWG_OK);
            CHECK(qwg_display_mapping_device_to_user(&map, x, y, &ux, &uy) == QWG_OK);
            CHECK(NEAR(ux, 110.0, 1e-10) && NEAR(uy, 220.0, 1e-10));
            {
                QwgMatrix u2d = qwg_display_mapping_user_to_display_matrix(&map);
                QwgMatrix d2u = qwg_display_mapping_display_to_user_matrix(&map);
                QwgPoint a;
                QwgPoint b;
                CHECK(qwg_matrix_apply_point(&u2d, 110.0, 220.0, &a) == QWG_OK);
                CHECK(NEAR(a.x, x, 1e-10) && NEAR(a.y, y, 1e-10));
                {
                    QwgMatrix product;
                    CHECK(qwg_matrix_multiply(&u2d, &d2u, &product) == QWG_OK);
                    CHECK(qwg_matrix_apply_point(&product, 110.0, 220.0, &b) == QWG_OK);
                    CHECK(NEAR(b.x, 110.0, 1e-10) && NEAR(b.y, 220.0, 1e-10));
                }
            }
        }
    }

    /* Viewports, fractional scale, mirroring, and tile/full consistency. */
    {
        int rx;
        int mx;
        int my;
        for (rx = 0; rx < 4; rx++) {
            for (my = 0; my < 2; my++) {
                for (mx = 0; mx < 2; mx++) {
                    QwgPageInfo rotated = page;
                    const QwgRect view = {12.5, 18.25, 173.75, 301.5};
                    const double samples[][2] = {
                        {10.0, 420.0}, {110.0, 220.0}, {37.5, 261.25},
                        {210.0, 20.0}, {123.125, 333.875}
                    };
                    size_t si;
                    rotated.rotation = rx * 90;
                    CHECK(qwg_display_mapping_init(&rotated, &view, 1.37, mx, my, &map) == QWG_OK);
                    CHECK(map.width == (int)ceil((map.viewport.x1 - map.viewport.x0) * 1.37));
                    CHECK(map.height == (int)ceil((map.viewport.y1 - map.viewport.y0) * 1.37));
                    for (si = 0; si < sizeof(samples) / sizeof(samples[0]); si++) {
                        double fx = 0.0;
                        double fy = 0.0;
                        double tx = 0.0;
                        double ty = 0.0;
                        CHECK(qwg_display_mapping_user_to_device(&map, samples[si][0], samples[si][1], &fx, &fy) == QWG_OK);
                        CHECK(qwg_display_mapping_device_to_user(&map, fx, fy, &ux, &uy) == QWG_OK);
                        CHECK(NEAR(ux, samples[si][0], 1e-9) && NEAR(uy, samples[si][1], 1e-9));
                        CHECK(qwg_display_mapping_tile(&map, 3, 5, map.width - 2, map.height - 1, &copy) == QWG_OK);
                        CHECK(copy.width == map.width - 5 && copy.height == map.height - 6);
                        CHECK(qwg_display_mapping_user_to_device(&copy, samples[si][0], samples[si][1], &tx, &ty) == QWG_OK);
                        CHECK(NEAR(tx, fx - 3.0, 1e-9) && NEAR(ty, fy - 5.0, 1e-9));
                    }
                }
            }
        }
    }

    /* Invalid inputs leave the destination untouched. */
    {
        QwgDisplayMapping before = map;
        QwgDisplayMapping kept = map;
        QwgPageInfo bad = page;
        QwgRect view = {-100.0, -100.0, -50.0, -50.0};
        bad.rotation = 45;
        CHECK(qwg_display_mapping_init(&bad, NULL, 1.0, 0, 0, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(same_mapping(&before, &kept));
        bad = page;
        bad.crop_box.x1 = bad.crop_box.x0;
        CHECK(qwg_display_mapping_init(&bad, NULL, 1.0, 0, 0, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(qwg_display_mapping_init(&page, NULL, 0.0, 0, 0, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(qwg_display_mapping_init(&page, NULL, NAN, 0, 0, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(qwg_display_mapping_init(&page, NULL, 1.0, 2, 0, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(qwg_display_mapping_init(&page, &view, 1.0, 0, 0, &before) == QWG_E_INVALID_ARGUMENT);
        view.x0 = -10.0;
        view.y0 = -10.0;
        view.x1 = 10000.0;
        view.y1 = 10000.0;
        CHECK(qwg_display_mapping_init(&page, &view, 20000000.0, 0, 0, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(same_mapping(&before, &kept));
        CHECK(qwg_display_mapping_tile(&map, 0, 0, 0, 1, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(qwg_display_mapping_tile(&map, 0, 0, map.width + 1, 1, &before) == QWG_E_INVALID_ARGUMENT);
        CHECK(same_mapping(&before, &kept));
        CHECK(qwg_display_mapping_user_to_display(&map, NAN, 0.0, &x, &y) == QWG_E_INVALID_ARGUMENT);
    }
}

int main(void) {
    test_version_and_rect();
    test_rect_algebra();
    test_matrix_transform_rect();
    test_arc_bounds();
    test_arc_flatten();
    test_arc_point_and_tangent();
    test_arc_angle_at_point();
    test_matrices();
    test_curves();
    test_point_distance();
    test_curve_bounds();
    test_curve_extrema();
    test_curve_split();
    test_curve_flatten();
    test_mapping();
    if (failures != 0) {
        fprintf(stderr, "geometry_test: %d failures out of %d checks\n", failures, checks);
        return 1;
    }
    printf("geometry_test: %d checks passed\n", checks);
    return 0;
}
