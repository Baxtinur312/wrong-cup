#include "cup_world.h"
#include <math.h>
#include <string.h>

double vec2_dist(Vec2 a, Vec2 b) {
    double dx = a.x - b.x;
    double dy = a.y - b.y;
    return sqrt(dx * dx + dy * dy);
}

double cup_displacement_cm(const Cup *cup) {
    if (!cup) {
        return 0.0;
    }
    return vec2_dist(cup->pos, cup->expected_pos);
}

bool scene_detect_layout_shift(const Scene *scene, double *max_disp_out) {
    if (!scene) {
        if (max_disp_out) {
            *max_disp_out = 0.0;
        }
        return false;
    }
    double d0 = cup_displacement_cm(&scene->cups[0]);
    double d1 = cup_displacement_cm(&scene->cups[1]);
    double max_d = (d0 > d1) ? d0 : d1;
    if (max_disp_out) {
        *max_disp_out = max_d;
    }
    return max_d >= scene->swap_threshold_cm;
}

Scene scene_make_default(void) {
    Scene s;
    memset(&s, 0, sizeof(s));

    /* Cup 0: Cold Water, originally placed on the right side of the desk */
    s.cups[0].id = 0;
    strncpy(s.cups[0].label, "Cold Water", sizeof(s.cups[0].label) - 1);
    s.cups[0].drink = DRINK_COLD_WATER;
    s.cups[0].hazard = HAZARD_LOW;
    s.cups[0].temperature_c = 8.0;
    s.cups[0].fill_ratio = 0.75;
    s.cups[0].pos.x = 38.0;
    s.cups[0].pos.y = 18.0;
    s.cups[0].expected_pos = s.cups[0].pos;
    s.cups[0].visual_score = 0.52;

    /* Cup 1: Hot Tea, originally placed on the left side of the desk */
    s.cups[1].id = 1;
    strncpy(s.cups[1].label, "Hot Tea", sizeof(s.cups[1].label) - 1);
    s.cups[1].drink = DRINK_HOT_TEA;
    s.cups[1].hazard = HAZARD_HIGH;
    s.cups[1].temperature_c = 84.0;
    s.cups[1].fill_ratio = 0.80;
    s.cups[1].pos.x = 14.0;
    s.cups[1].pos.y = 18.0;
    s.cups[1].expected_pos = s.cups[1].pos;
    s.cups[1].visual_score = 0.48;

    s.pointer_pos.x = 36.0;
    s.pointer_pos.y = 19.0;
    s.pointer_sigma_cm = 8.5;
    s.visual_weight = 1.0;
    s.swap_threshold_cm = 6.0;
    s.true_target_id = 0;
    s.cups_swapped = false;
    strncpy(s.scenario_name, "default_static_water", sizeof(s.scenario_name) - 1);
    strncpy(s.regime, "static", sizeof(s.regime) - 1);
    return s;
}
