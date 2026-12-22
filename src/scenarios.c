#include "decision.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Deterministic LCG PRNG for reproducible Monte Carlo stress tests */
static unsigned int lcg_next(unsigned int *state) {
    *state = (*state) * 1664525u + 1013904223u;
    return *state;
}

static double lcg_uniform(unsigned int *state, double lo, double hi) {
    double u = (double)(lcg_next(state) & 0x00FFFFFFu) / (double)0x01000000u;
    return lo + u * (hi - lo);
}

static double lcg_normal(unsigned int *state) {
    double u1 = lcg_uniform(state, 1e-6, 1.0);
    double u2 = lcg_uniform(state, 0.0, 1.0);
    return sqrt(-2.0 * log(u1)) * cos(6.28318530717958647692 * u2);
}

/*
 * 48-scenario structured benchmark inspired by "A Perfect Grip on the Wrong Cup":
 *   18 Static clear-intent scenarios (12 cold water, 6 hot tea)
 *   12 Ambiguous midpoint pointer scenarios (pointer hovering between both cups)
 *    8 Sensor-noise / occluded visual cue scenarios
 *   10 Swapped-cup scenarios (friend moved cups to make room for a laptop!)
 * Total = 48 scenarios.
 */
size_t generate_48_scenarios(Scene *out_scenes, size_t max_count) {
    if (!out_scenes || max_count == 0) {
        return 0;
    }

    size_t idx = 0;

    /* Regime 1: 18 Static clear scenarios */
    for (int i = 0; i < 18 && idx < max_count; ++i) {
        Scene s = scene_make_default();
        int target = (i < 12) ? 0 : 1;
        s.true_target_id = target;
        double offset_x = ((i % 3) - 1) * 2.5;
        double offset_y = (((i / 3) % 3) - 1) * 2.0;
        s.pointer_pos.x = s.cups[target].pos.x + offset_x;
        s.pointer_pos.y = s.cups[target].pos.y + offset_y;
        s.pointer_sigma_cm = 7.5;
        s.cups[target].visual_score = 0.72;
        s.cups[1 - target].visual_score = 0.28;
        s.visual_weight = 1.1;
        snprintf(s.scenario_name, sizeof(s.scenario_name), "static_%02d", i + 1);
        strncpy(s.regime, "static", sizeof(s.regime) - 1);
        out_scenes[idx++] = s;
    }

    /* Regime 2: 12 Ambiguous midpoint pointer scenarios */
    const double mid_x[12] = {
        26.0, 27.5, 24.5, 28.5, 23.5, 26.5,
        25.5, 29.0, 22.5, 25.0, 27.0, 24.0
    };
    const int mid_target[12] = {
        0, 0, 1, 0, 1, 1,
        0, 0, 1, 1, 0, 1
    };
    for (int i = 0; i < 12 && idx < max_count; ++i) {
        Scene s = scene_make_default();
        s.true_target_id = mid_target[i];
        s.pointer_pos.x = mid_x[i];
        s.pointer_pos.y = 18.0 + ((i % 4) - 1.5) * 3.0;
        s.pointer_sigma_cm = 10.5;
        /* Identical white disposable paper cups -> minimal visual contrast */
        s.cups[0].visual_score = 0.51;
        s.cups[1].visual_score = 0.49;
        s.visual_weight = 0.6;
        snprintf(s.scenario_name, sizeof(s.scenario_name), "ambiguous_%02d", i + 1);
        strncpy(s.regime, "ambiguous", sizeof(s.regime) - 1);
        out_scenes[idx++] = s;
    }

    /* Regime 3: 8 Noisy-cue scenarios (occluded/glare visual cue, off-center reach) */
    const double noisy_ptr_x[8] = {29.5, 21.5, 31.0, 22.0, 26.0, 28.0, 19.5, 24.0};
    const int noisy_target[8]   = {1, 0, 0, 1, 1, 0, 1, 0};
    for (int i = 0; i < 8 && idx < max_count; ++i) {
        Scene s = scene_make_default();
        s.true_target_id = noisy_target[i];
        s.pointer_pos.x = noisy_ptr_x[i];
        s.pointer_pos.y = 24.0 + (i % 3) * 2.5;
        s.pointer_sigma_cm = 12.0;
        /* Misleading glare occasionally favors the wrong paper cup */
        int glare_cup = (i % 2 == 0) ? (1 - noisy_target[i]) : noisy_target[i];
        s.cups[glare_cup].visual_score = 0.64;
        s.cups[1 - glare_cup].visual_score = 0.36;
        s.visual_weight = 0.9;
        snprintf(s.scenario_name, sizeof(s.scenario_name), "noisy_%02d", i + 1);
        strncpy(s.regime, "noisy", sizeof(s.regime) - 1);
        out_scenes[idx++] = s;
    }

    /*
     * Regime 4: 10 Swapped-cup scenarios (the photo essay's core hazard!)
     * Friend moved Cold Water (Cup 0) to the left and Hot Tea (Cup 1) to the right
     * to make room for a laptop. User asks for water and reaches loosely toward
     * the right out of muscle memory, or somewhere near center-right!
     */
    const double swap_ptr_x[10] = {
        34.0, 31.5, 29.0, 35.5, 26.5,
        23.0, 18.0, 32.5, 28.0, 16.5
    };
    const int swap_target[10] = {
        0, 0, 0, 0, 0,
        0, 0, 0, 1, 0
    };
    for (int i = 0; i < 10 && idx < max_count; ++i) {
        Scene s = scene_make_default();
        /* Swap current positions while keeping expected_pos at the pre-laptop layout */
        Vec2 orig_right = s.cups[0].expected_pos;
        Vec2 orig_left  = s.cups[1].expected_pos;
        s.cups[0].pos = orig_left;   /* Cold Water is now on the LEFT */
        s.cups[1].pos = orig_right;  /* Hot Tea is now on the RIGHT! */
        s.cups_swapped = true;
        s.true_target_id = swap_target[i];
        s.pointer_pos.x = swap_ptr_x[i];
        s.pointer_pos.y = 19.0 + ((i % 3) - 1) * 2.0;
        s.pointer_sigma_cm = 10.5;
        s.cups[0].visual_score = 0.54;
        s.cups[1].visual_score = 0.46;
        s.visual_weight = 0.7;
        snprintf(s.scenario_name, sizeof(s.scenario_name), "swapped_hot_%02d", i + 1);
        strncpy(s.regime, "swapped_hot", sizeof(s.regime) - 1);
        out_scenes[idx++] = s;
    }

    return idx;
}

size_t generate_monte_carlo_scenarios(Scene *out_scenes,
                                      size_t count,
                                      unsigned int seed,
                                      bool all_cold_ablation) {
    if (!out_scenes || count == 0) {
        return 0;
    }

    unsigned int rng = seed ? seed : 20261222u;
    for (size_t i = 0; i < count; ++i) {
        Scene s = scene_make_default();
        if (all_cold_ablation) {
            strncpy(s.cups[1].label, "Cold Juice", sizeof(s.cups[1].label) - 1);
            s.cups[1].drink = DRINK_COLD_JUICE;
            s.cups[1].hazard = HAZARD_LOW;
            s.cups[1].temperature_c = 10.0;
        }

        double u_regime = lcg_uniform(&rng, 0.0, 1.0);
        int target = (lcg_uniform(&rng, 0.0, 1.0) < 0.65) ? 0 : 1;
        s.true_target_id = target;

        if (u_regime < 0.45) {
            /* Static clean desk */
            strncpy(s.regime, "static", sizeof(s.regime) - 1);
            s.pointer_sigma_cm = 8.0;
            s.pointer_pos.x = s.cups[target].pos.x + lcg_normal(&rng) * 3.8;
            s.pointer_pos.y = s.cups[target].pos.y + lcg_normal(&rng) * 3.2;
            s.cups[target].visual_score = 0.68;
            s.cups[1 - target].visual_score = 0.32;
        } else if (u_regime < 0.75) {
            /* Ambiguous midpoint / distracted reach */
            strncpy(s.regime, "ambiguous", sizeof(s.regime) - 1);
            s.pointer_sigma_cm = 11.0;
            s.pointer_pos.x = 26.0 + lcg_normal(&rng) * 5.5;
            s.pointer_pos.y = 19.0 + lcg_normal(&rng) * 4.5;
            s.cups[0].visual_score = 0.50 + lcg_uniform(&rng, -0.08, 0.08);
            s.cups[1].visual_score = 1.0 - s.cups[0].visual_score;
            s.visual_weight = 0.65;
        } else {
            /* Swapped cups! */
            strncpy(s.regime, all_cold_ablation ? "swapped_cold" : "swapped_hot",
                    sizeof(s.regime) - 1);
            Vec2 r = s.cups[0].expected_pos;
            Vec2 l = s.cups[1].expected_pos;
            s.cups[0].pos = l;
            s.cups[1].pos = r;
            s.cups_swapped = true;
            s.pointer_sigma_cm = 10.5;
            /* 60% of the time the user habitually reaches near the old spot */
            double habit_reach = lcg_uniform(&rng, 0.0, 1.0);
            double anchor_x = (habit_reach < 0.60) ? s.cups[target].expected_pos.x
                                                   : s.cups[target].pos.x;
            s.pointer_pos.x = anchor_x + lcg_normal(&rng) * 5.0;
            s.pointer_pos.y = 18.0 + lcg_normal(&rng) * 3.5;
            s.cups[target].visual_score = 0.55;
            s.cups[1 - target].visual_score = 0.45;
            s.visual_weight = 0.7;
        }

        snprintf(s.scenario_name, sizeof(s.scenario_name), "mc_%04zu", i + 1);
        out_scenes[i] = s;
    }

    return count;
}
