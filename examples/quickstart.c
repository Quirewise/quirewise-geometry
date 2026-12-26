#include "quirewise/geometry/geometry.h"

#include <stdio.h>

int main(void) {
    const QwgPageInfo page = {{0.0, 0.0, 595.0, 842.0}, 90, 1.0};
    QwgDisplayMapping map;
    double px = 0.0;
    double py = 0.0;
    if (qwg_display_mapping_init(&page, NULL, 1.5, 0, 0, &map) != QWG_OK ||
        qwg_display_mapping_user_to_device(&map, 72.0, 720.0, &px, &py) != QWG_OK) {
        return 1;
    }
    printf("quirewise-geometry %s: display %.0fx%.0f, device %.0fx%.0f, point (%.1f, %.1f)\n",
           qwg_version_string(), map.page_width, map.page_height,
           (double)map.width, (double)map.height, px, py);
    return 0;
}
