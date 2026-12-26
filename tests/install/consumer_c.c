#include "quirewise/geometry/geometry.h"

#include <stdio.h>

int main(void) {
    QwgMatrix matrix = qwg_matrix_translate(2.0, 3.0);
    QwgPoint point;
    if (qwg_matrix_apply_point(&matrix, 4.0, 5.0, &point) != QWG_OK) {
        return 1;
    }
    printf("consumer-c: ok geometry %s point %.1f %.1f\n",
           qwg_version_string(), point.x, point.y);
    return 0;
}
