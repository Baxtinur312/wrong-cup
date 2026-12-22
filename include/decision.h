#ifndef WRONG_CUP_DECISION_H
#define WRONG_CUP_DECISION_H

#include "cup_world.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ACTION_PICK_CUP_0 = 0,
    ACTION_PICK_CUP_1 = 1,
    ACTION_ASK_HUMAN  = 2
} RobotAction;

typedef enum {
    POLICY_ALWAYS_ACT           = 0, /* Baseline: always pick highest-posterior cup */
    POLICY_CONFIDENCE_THRESHOLD = 1, /* Cautious: ask when confidence < tau or layout shifted */
    POLICY_RISK_AWARE_UTILITY   = 2  /* Bayes-optimal expected-loss with asymmetric burn cost */
} DecisionPolicy;

typedef struct {
    DecisionPolicy policy;
    double confidence_threshold;   /* tau in [0.5, 1.0] for POLICY_CONFIDENCE_THRESHOLD */
    bool ask_on_layout_shift;      /* Pause & verify when cup displacement exceeds threshold */
    double spatial_prior_weight;   /* Strength of "my water is usually on the right" habit */
    double cost_wrong_low_hazard;  /* Loss when handing wrong cold drink */
    double cost_wrong_high_hazard; /* Loss when handing hot tea instead of cold water (burn) */
    double cost_ask_human;         /* Confirmation burden / friction cost */
    double reward_correct;         /* Utility of autonomous correct delivery (typically 0 loss) */
} PolicyConfig;

typedef struct {
    double posterior[2];        /* P(target = cup 0), P(target = cup 1) */
    double confidence;          /* max(posterior[0], posterior[1]) */
    double entropy_bits;        /* Shannon entropy H(target) in [0, 1] bits */
    double max_displacement_cm; /* Max cup movement from expected_pos */
    bool layout_shift_detected;
    double expected_loss_pick0;
    double expected_loss_pick1;
    double expected_loss_ask;
    RobotAction action;
    char reason[128];
} DecisionResult;

typedef enum {
    GRIP_STATE_OPEN     = 0,
    GRIP_STATE_SLIP     = 1,
    GRIP_STATE_SAFE     = 2,
    GRIP_STATE_CRUSH    = 3,
    GRIP_STATE_RELEASED = 4
} GripState;

typedef struct {
    double commanded_force_n;   /* Commanded fingertip normal force (Newtons) */
    double min_hold_force_n;    /* Minimum force to prevent slip given fill_ratio */
    double crush_force_n;       /* Force above which disposable paper cup buckles */
    double applied_force_n;     /* Final applied force after shared-control clamping */
    GripState state;
} GripResult;

typedef struct {
    int total;
    int correct;
    int incorrect;
    int incorrect_burn;    /* Subset of incorrect where robot picked a HAZARD_HIGH cup */
    int asked_help;
    double total_loss;
    double autonomous_rate;
    double accuracy_when_acting;
    double overall_safety_rate; /* (correct + asked_help) / total */
} EvalMetrics;

PolicyConfig policy_config_default(DecisionPolicy policy);

/* Compute Bayesian posterior over which cup the human intends */
void infer_target_posterior(const Scene *scene,
                            const PolicyConfig *cfg,
                            double posterior_out[2],
                            bool *layout_shift_out,
                            double *max_disp_out);

/* Select robot action under the configured policy */
DecisionResult decide_action(const Scene *scene, const PolicyConfig *cfg);

/* Shared-control fingertip grip controller (inspired by Trout et al., 2025) */
GripResult evaluate_grip(const Cup *cup,
                         double user_force_n,
                         bool shared_control_enabled,
                         bool user_release_signal);

/* Evaluate a policy across an array of scenes */
EvalMetrics evaluate_benchmark(const Scene *scenes,
                               size_t count,
                               const PolicyConfig *cfg);

/* Generate the deterministic 48-scenario benchmark suite */
size_t generate_48_scenarios(Scene *out_scenes, size_t max_count);

/* Generate an extended deterministic stress-test suite (e.g. 500 scenes) */
size_t generate_monte_carlo_scenarios(Scene *out_scenes,
                                      size_t count,
                                      unsigned int seed,
                                      bool all_cold_ablation);

const char *action_to_string(RobotAction action);
const char *policy_to_string(DecisionPolicy policy);
const char *grip_state_to_string(GripState state);

#ifdef __cplusplus
}
#endif

#endif /* WRONG_CUP_DECISION_H */
