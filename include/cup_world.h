#ifndef WRONG_CUP_WORLD_H
#define WRONG_CUP_WORLD_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DRINK_COLD_WATER = 0,
    DRINK_HOT_TEA    = 1,
    DRINK_COLD_JUICE = 2
} DrinkType;

typedef enum {
    HAZARD_LOW  = 0,  /* Cold drink: nuisance if wrong, no physical harm */
    HAZARD_HIGH = 1   /* Hot drink: scald/burn risk if handed unexpectedly */
} HazardLevel;

typedef struct {
    double x;
    double y;
} Vec2;

typedef struct {
    int id;                  /* 0 = Cup A, 1 = Cup B */
    char label[32];          /* e.g. "Cold Water", "Hot Tea" */
    DrinkType drink;
    HazardLevel hazard;
    double temperature_c;    /* e.g. 8.0 C vs 82.0 C */
    double fill_ratio;       /* 0.0 (empty) .. 1.0 (full) */
    Vec2 pos;                /* Current desk position in cm */
    Vec2 expected_pos;       /* Remembered position prior to possible desk rearrangement */
    double visual_score;     /* Visual appearance similarity to requested target (0..1) */
} Cup;

typedef struct {
    Cup cups[2];
    Vec2 pointer_pos;        /* Human hand/gaze pointer estimate on desk (cm) */
    double pointer_sigma_cm; /* Sensor uncertainty std-dev (cm) */
    double visual_weight;    /* Reliability of visual cue (0 = identical paper cups) */
    double swap_threshold_cm;/* Displacement above which scene rearrangement is flagged */
    int true_target_id;      /* Ground truth cup the human wants (0 or 1), for evaluation */
    bool cups_swapped;       /* Ground truth flag: were cups rearranged since training? */
    char scenario_name[64];
    char regime[32];         /* "static", "ambiguous", "noisy", "swapped_hot", "swapped_cold" */
} Scene;

/* Utility geometry helpers */
double vec2_dist(Vec2 a, Vec2 b);

/* Scene helpers */
double cup_displacement_cm(const Cup *cup);
bool scene_detect_layout_shift(const Scene *scene, double *max_disp_out);

/* Create a canonical cold-water (right) vs hot-tea (left) desk scene */
Scene scene_make_default(void);

#ifdef __cplusplus
}
#endif

#endif /* WRONG_CUP_WORLD_H */
