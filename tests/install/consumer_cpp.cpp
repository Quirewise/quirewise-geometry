#include "quirewise/geometry/geometry.h"

#include <cstdio>

int main() {
    QwgMatrix scale = qwg_matrix_scale(2.0, 3.0);
    QwgPoint point;
    if (qwg_matrix_apply_point(&scale, 1.5, -2.0, &point) != QWG_OK) {
        return 1;
    }
    std::printf("consumer-cpp: ok geometry %s point %.1f %.1f\n",
                qwg_version_string(), point.x, point.y);
    return 0;
}
