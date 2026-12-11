/* Selected Q15 C. Pure samples of the existing watch clock, not equipment
 * objects, particles or a new activity scheduler. */
typedef struct {
    int eye_x, eye_y, axis_x, axis_y, radius;
    building_clock_point_t near_hand, far_hand;
} binocular_gesture_t;

static inline int binocular_root(int squared) {
    int low = 0, high = 1024;
    while (high - low > 1) {
        const int middle = (low + high) / 2;
        if (middle * middle <= squared)
            low = middle;
        else
            high = middle;
    }
    return low;
}

static inline binocular_gesture_t binocular_gesture(int x, int y, int direction, building_clock_point_t target, uint32_t elapsed) {
    const unsigned ms = elapsed % 5600U;
    const unsigned raised = ms < 600U ? ms * 1000U / 600U : ms < 4100U ? 1000U : ms < 4700U ? (4700U - ms) * 1000U / 600U : 0U;
    const int eye_x = x + direction, eye_y = y - 7 - (int)raised * 6 / 1000;
    const int dx = abs(target.x - eye_x), dy = target.y - eye_y;
    const int slope = dy * 10 / (dx > 0 ? dx : 1);
    int horizontal = 10, vertical = slope;
    if (dx == 0 || abs(slope) > 8) {
        int distance = binocular_root(dx * dx + dy * dy);
        if (distance == 0)
            distance = 1;
        horizontal = (dx * 11 + distance / 2) / distance;
        vertical = dy * 11 / distance;
    }
    const int squared = horizontal * horizontal + vertical * vertical;
    const unsigned phase = ms >= 600U ? (ms - 600U) % 3200U * 2000U / 3200U : 0U;
    const int sine = (phase < 1000U ? 1 : -1) * crane_half_swing(phase % 1000U);
    const int sweep = (((sine + 1000) * 6 + 1000) / 2000 - 3) * (int)raised / 1000;
    if (horizontal >= abs(vertical)) {
        vertical += sweep;
        horizontal = 0;
        while ((horizontal + 1) * (horizontal + 1) + vertical * vertical <= squared)
            horizontal++;
    } else {
        /* Looking steeply up/down rotates sideways around the same eyes;
         * adding vertical travel here would stretch the barrels instead. */
        horizontal += sweep;
        if (horizontal < 0)
            horizontal = 0;
        const int sign = vertical < 0 ? -1 : 1;
        vertical = 0;
        while (horizontal * horizontal + (vertical + 1) * (vertical + 1) <= squared)
            vertical++;
        vertical *= sign;
    }
    return (binocular_gesture_t){eye_x + direction * 2,
                                 eye_y,
                                 direction * horizontal,
                                 vertical,
                                 binocular_root(squared),
                                 {(int16_t)(eye_x + direction * 3), (int16_t)eye_y},
                                 {(int16_t)(eye_x + direction), (int16_t)(eye_y + 1)}};
}

static inline void draw_binocular_disk(building_clock_surface_t* renderer, int x, int y, int radius, building_clock_draw_color_t color) {
    /* One span per row instead of a drawing command for every lens pixel. */
    for (int dy = -radius; dy <= radius; dy++) {
        int width = radius;
        while (width * width + dy * dy > radius * radius + radius / 2)
            width--;
        fill_rect(renderer, x - width, y + dy, width * 2 + 1, 1, color);
    }
}

static inline void draw_binoculars(building_clock_surface_t* renderer, binocular_gesture_t pose, int direction, building_clock_draw_color_t skin) {
    const int ux = pose.axis_x, uy = pose.axis_y, radius = pose.radius;
    if (radius == 0)
        return;
    set_color(renderer, COLOR_STEEL);
    (void)building_clock_draw_line(renderer, pose.eye_x - direction * 2, pose.eye_y - 1, pose.eye_x + direction * 3, pose.eye_y - 1);
    fill_rect(renderer, pose.eye_x + direction, pose.eye_y - 2, 2, 2, COLOR_STEEL_DARK);
    for (unsigned pass = 0U; pass < 2U; pass++) {
        for (unsigned barrel = 0U; barrel < 2U; barrel++) {
            const bool far = barrel == 0U;
            const int ra = far ? -3 : 0, rc = far ? -1 : 0;
            const int fa = far ? -7 : 0, fc = far ? -3 : 0;
            const int rear_x = pose.eye_x + direction * (abs(ux) * ra - uy * rc) / radius;
            const int rear_y = pose.eye_y + (uy * ra + abs(ux) * rc) / radius;
            const int front_x = pose.eye_x + ux + direction * (abs(ux) * fa - uy * fc) / radius;
            const int front_y = pose.eye_y + uy + (uy * fa + abs(ux) * fc) / radius;
            if (pass == 0U) {
                for (int step = 0; step <= 10; step++)
                    draw_binocular_disk(renderer, rear_x + (front_x - rear_x) * step / 10, rear_y + (front_y - rear_y) * step / 10, step < 5 ? 1 : 2, COLOR_STEEL_DARK);
                continue;
            }
            draw_binocular_disk(renderer, rear_x, rear_y, 1, COLOR_STEEL);
            fill_rect(renderer, rear_x, rear_y, 1, 1, COLOR_BOOTS);
            draw_binocular_disk(renderer, front_x, front_y, 3, COLOR_STEEL);
            draw_binocular_disk(renderer, front_x, front_y, 2, COLOR_CRANE_DARK);
            fill_rect(renderer, front_x, front_y - 1, 1, 1, COLOR_CRANE);
            fill_rect(renderer, front_x - direction, front_y - 1, 1, 1, COLOR_WORKER);
        }
    }
    fill_rect(renderer, pose.far_hand.x, pose.far_hand.y, 2, 2, skin);
    fill_rect(renderer, pose.near_hand.x, pose.near_hand.y, 2, 2, skin);
}
