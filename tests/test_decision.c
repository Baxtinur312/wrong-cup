#include "cup_world.h"
#include "decision.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define ASSERT_TRUE(cond, msg) do { \
    tests_run++; \
    if (!(cond)) { \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT_NEAR(a, b, tol, msg) do { \
    tests_run++; \
    if (fabs((a) - (b)) > (tol)) { \
        fprintf(stderr, "FAIL [%s:%d]: %s (got %.6f, expected %.6f)\n", \
                __FILE__, __LINE__, msg, (double)(a), (double)(b)); \
        tests_failed++; \
    } \
} while (0)

static void test_geometry_and_shift_detection(void) {
    Scene s = scene_make_default();
    double max_disp = -1.0;

    ASSERT_NEAR(vec2_dist((Vec2){0.0, 0.0}, (Vec2){3.0, 4.0}), 5.0, 1e-9,
                "Euclidean 3-4-5 distance");
    ASSERT_TRUE(!scene_detect_layout_shift(&s, &max_disp),
                "Unmoved default scene has no layout shift");
    ASSERT_NEAR(max_disp, 0.0, 1e-9, "Zero displacement on default scene");

    /* Swap cups to simulate friend clearing desk for a laptop */
    Vec2 tmp = s.cups[0].pos;
    s.cups[0].pos = s.cups[1].pos;
    s.cups[1].pos = tmp;

    ASSERT_TRUE(scene_detect_layout_shift(&s, &max_disp),
                "Swapped cups trigger layout shift detection");
    ASSERT_TRUE(max_disp > 20.0, "Swapped cups displacement exceeds 20 cm");
}

static void test_posterior_normalization_and_monotonicity(void) {
    Scene s = scene_make_default();
    PolicyConfig cfg = policy_config_default(POLICY_CONFIDENCE_THRESHOLD);
    double post[2] = {0.0, 0.0};

    /* Pointer directly on Cup 0 (Cold Water) */
    s.pointer_pos = s.cups[0].pos;
    infer_target_posterior(&s, &cfg, post, NULL, NULL);
    ASSERT_NEAR(post[0] + post[1], 1.0, 1e-9, "Posterior sums to 1.0");
    ASSERT_TRUE(post[0] > 0.90, "Pointer on Cup 0 gives >90% posterior for Cup 0");

    /* Move pointer to Cup 1 (Hot Tea) */
    s.pointer_pos = s.cups[1].pos;
    double post_tea[2] = {0.0, 0.0};
    infer_target_posterior(&s, &cfg, post_tea, NULL, NULL);
    ASSERT_NEAR(post_tea[0] + post_tea[1], 1.0, 1e-9, "Posterior sums to 1.0 at Cup 1");
    ASSERT_TRUE(post_tea[1] > post[1], "Moving pointer toward Cup 1 raises P(Cup 1)");
    ASSERT_TRUE(post_tea[1] > 0.85, "Pointer directly on Cup 1 selects Cup 1 strongly");
}

static void test_always_act_never_asks(void) {
    Scene s = scene_make_default();
    /* Ambiguous midpoint pointer */
    s.pointer_pos.x = 26.0;
    s.pointer_pos.y = 18.0;
    s.cups[0].visual_score = 0.5;
    s.cups[1].visual_score = 0.5;

    PolicyConfig cfg = policy_config_default(POLICY_ALWAYS_ACT);
    DecisionResult r = decide_action(&s, &cfg);
    ASSERT_TRUE(r.action != ACTION_ASK_HUMAN,
                "POLICY_ALWAYS_ACT never requests human confirmation");
    ASSERT_TRUE(r.entropy_bits > 0.5,
                "Midpoint scene has high posterior entropy");
}

static void test_cautious_policy_asks_on_ambiguity_and_swap(void) {
    Scene s = scene_make_default();
    PolicyConfig cfg = policy_config_default(POLICY_CONFIDENCE_THRESHOLD);
    cfg.confidence_threshold = 0.80;

    /* Clear static scene -> autonomous pick of Cup 0 */
    s.pointer_pos = s.cups[0].pos;
    DecisionResult clear_res = decide_action(&s, &cfg);
    ASSERT_TRUE(clear_res.action == ACTION_PICK_CUP_0,
                "Cautious policy acts autonomously on unambiguous static scene");

    /* Ambiguous midpoint -> asks human */
    s.pointer_pos.x = 25.0;
    s.pointer_pos.y = 18.0;
    s.pointer_sigma_cm = 12.0;
    DecisionResult amb_res = decide_action(&s, &cfg);
    ASSERT_TRUE(amb_res.action == ACTION_ASK_HUMAN,
                "Cautious policy asks for help at ambiguous midpoint");

    /* Swapped cups + habitual reach near old right side -> layout shift forces ask */
    Scene sw = scene_make_default();
    Vec2 rpos = sw.cups[0].pos;
    sw.cups[0].pos = sw.cups[1].pos;
    sw.cups[1].pos = rpos;
    sw.pointer_pos.x = 30.0;
    sw.pointer_pos.y = 18.0;
    sw.pointer_sigma_cm = 11.0;
    DecisionResult sw_res = decide_action(&sw, &cfg);
    ASSERT_TRUE(sw_res.layout_shift_detected, "Swap flagged in DecisionResult");
    ASSERT_TRUE(sw_res.action == ACTION_ASK_HUMAN,
                "Cautious policy pauses when cups swapped and pointer is uncertain");
}

static void test_risk_asymmetry_hot_vs_cold(void) {
    /*
     * Construct a moderately uncertain scene pointing toward Cup 1 (~82% confident).
     * When Cup 1 is HOT TEA (cost 12.0): expected loss ~ 0.18 * 12 = 2.16 > ask cost 1.0 -> ASK!
     * When Cup 1 is COLD JUICE (cost 3.0): expected loss ~ 0.18 * 3 = 0.54 < ask cost 1.0 -> ACT!
     */
    Scene hot_scene = scene_make_default();
    hot_scene.pointer_pos.x = 20.5;
    hot_scene.pointer_pos.y = 18.0;
    hot_scene.pointer_sigma_cm = 10.5;
    hot_scene.cups[0].visual_score = 0.45;
    hot_scene.cups[1].visual_score = 0.55;

    PolicyConfig cfg = policy_config_default(POLICY_RISK_AWARE_UTILITY);
    cfg.spatial_prior_weight = 0.0; /* Isolate pure hazard asymmetry */

    DecisionResult r_hot = decide_action(&hot_scene, &cfg);
    ASSERT_TRUE(r_hot.posterior[1] > 0.72 && r_hot.posterior[1] < 0.90,
                "Intermediate posterior for Cup 1 (between 0.72 and 0.90)");
    ASSERT_TRUE(r_hot.action == ACTION_ASK_HUMAN,
                "Risk-aware policy asks before picking HOT TEA at ~80% confidence");

    Scene cold_scene = hot_scene;
    cold_scene.cups[1].drink = DRINK_COLD_JUICE;
    cold_scene.cups[1].hazard = HAZARD_LOW;
    cold_scene.cups[1].temperature_c = 10.0;
    strncpy(cold_scene.cups[1].label, "Cold Juice", sizeof(cold_scene.cups[1].label) - 1);

    DecisionResult r_cold = decide_action(&cold_scene, &cfg);
    ASSERT_NEAR(r_cold.posterior[1], r_hot.posterior[1], 1e-9,
                "Cold ablation keeps identical posterior");
    ASSERT_TRUE(r_cold.action == ACTION_PICK_CUP_1,
                "Risk-aware policy acts autonomously when Cup 1 is COLD JUICE");
}

static void test_grip_controller_and_release(void) {
    Scene s = scene_make_default();
    Cup *cup = &s.cups[0]; /* 75% full disposable cup */

    GripResult manual_slip  = evaluate_grip(cup, 1.0, false, false);
    GripResult manual_crush = evaluate_grip(cup, 9.0, false, false);
    GripResult shared_low   = evaluate_grip(cup, 1.0, true, false);
    GripResult shared_high  = evaluate_grip(cup, 9.0, true, false);
    GripResult released     = evaluate_grip(cup, 4.5, true, true);

    ASSERT_TRUE(manual_slip.state == GRIP_STATE_SLIP,
                "Manual under-squeeze slips");
    ASSERT_TRUE(manual_crush.state == GRIP_STATE_CRUSH,
                "Manual over-squeeze crushes disposable cup");
    ASSERT_TRUE(shared_low.state == GRIP_STATE_SAFE,
                "Shared control prevents slip on low user command");
    ASSERT_TRUE(shared_high.state == GRIP_STATE_SAFE,
                "Shared control prevents crush on excessive user command");
    ASSERT_TRUE(released.state == GRIP_STATE_RELEASED && released.applied_force_n == 0.0,
                "User release signal immediately opens gripper to 0 N");
}

static void test_benchmark_48_tradeoff_properties(void) {
    Scene scenes[48];
    size_t n = generate_48_scenarios(scenes, 48);
    ASSERT_TRUE(n == 48, "48-scenario generator produces exactly 48 scenes");

    PolicyConfig cfg_always   = policy_config_default(POLICY_ALWAYS_ACT);
    PolicyConfig cfg_cautious = policy_config_default(POLICY_CONFIDENCE_THRESHOLD);
    PolicyConfig cfg_risk     = policy_config_default(POLICY_RISK_AWARE_UTILITY);

    EvalMetrics m_always   = evaluate_benchmark(scenes, n, &cfg_always);
    EvalMetrics m_cautious = evaluate_benchmark(scenes, n, &cfg_cautious);
    EvalMetrics m_risk     = evaluate_benchmark(scenes, n, &cfg_risk);

    ASSERT_TRUE(m_always.correct + m_always.incorrect + m_always.asked_help == 48,
                "Always-act counts sum to 48");
    ASSERT_TRUE(m_always.asked_help == 0, "Always-act asks 0 times");
    ASSERT_TRUE(m_cautious.incorrect < m_always.incorrect,
                "Cautious threshold reduces mistakes vs always-act");
    ASSERT_TRUE(m_cautious.asked_help > 0,
                "Cautious threshold requests help on uncertain scenes");
    ASSERT_TRUE(m_risk.incorrect_burn <= m_always.incorrect_burn,
                "Risk-aware utility reduces or eliminates hot-tea burn mistakes");
    ASSERT_TRUE(m_risk.total_loss < m_always.total_loss,
                "Risk-aware utility achieves strictly lower expected loss than always-act");
}

static void test_threshold_monotonicity(void) {
    Scene scenes[200];
    size_t n = generate_monte_carlo_scenarios(scenes, 200, 42u, false);

    PolicyConfig cfg_lo = policy_config_default(POLICY_CONFIDENCE_THRESHOLD);
    cfg_lo.confidence_threshold = 0.60;
    cfg_lo.ask_on_layout_shift = false;

    PolicyConfig cfg_hi = policy_config_default(POLICY_CONFIDENCE_THRESHOLD);
    cfg_hi.confidence_threshold = 0.90;
    cfg_hi.ask_on_layout_shift = false;

    EvalMetrics m_lo = evaluate_benchmark(scenes, n, &cfg_lo);
    EvalMetrics m_hi = evaluate_benchmark(scenes, n, &cfg_hi);

    ASSERT_TRUE(m_hi.asked_help >= m_lo.asked_help,
                "Higher threshold asks at least as often as lower threshold");
    ASSERT_TRUE(m_hi.incorrect <= m_lo.incorrect,
                "Higher threshold makes no more mistakes than lower threshold");
    ASSERT_TRUE(m_hi.correct <= m_lo.correct,
                "Higher threshold sacrifices some independent successes (core tradeoff)");
}

int main(void) {
    test_geometry_and_shift_detection();
    test_posterior_normalization_and_monotonicity();
    test_always_act_never_asks();
    test_cautious_policy_asks_on_ambiguity_and_swap();
    test_risk_asymmetry_hot_vs_cold();
    test_grip_controller_and_release();
    test_benchmark_48_tradeoff_properties();
    test_threshold_monotonicity();

    printf("wrong-cup test summary: %d assertions run, %d failed\n",
           tests_run, tests_failed);
    return (tests_failed == 0) ? 0 : 1;
}
