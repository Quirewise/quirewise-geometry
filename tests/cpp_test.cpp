#include "quirewise/geometry/geometry.h"

#include <cstdio>

int main() {
    QwgMatrix identity = qwg_matrix_identity();
    QwgPoint point;
    if (qwg_matrix_apply_point(&identity, 2.5, -4.0, &point) != QWG_OK) {
        return 1;
    }
    if (point.x != 2.5 || point.y != -4.0 || qwg_abi_version() != QWG_ABI_VERSION) {
        return 1;
    }
    std::printf("geometry_cpp_test: ok\n");
    return 0;
}
