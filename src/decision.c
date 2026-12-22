#include "decision.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static double clamp_double(double v, double lo, double hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static double binary_entropy_bits(double p) {
    double eps = 1e-12;
    p = clamp_double(p, eps, 1.0 - eps);
    return -(p * log2(p) + (1.0 - p) * log2(1.0 - p));
}

PolicyConfig policy_config_default(DecisionPolicy policy) {
    PolicyConfig cfg;
    cfg.policy = policy;
    cfg.confidence_threshold = 0.80;
    cfg.ask_on_layout_shift = true;
    cfg.spatial_prior_weight = 0.90;
    cfg.cost_wrong_low_hazard = 3.0;
    cfg.cost_wrong_high_hazard = 12.0;
    cfg.cost_ask_human = 1.0;
    cfg.reward_correct = 0.0;
    return cfg;
}

void infer_target_posterior(const Scene *scene,
                            const PolicyConfig *cfg,
                            double posterior_out[2],
                            bool *layout_shift_out,
                            double *max_disp_out) {
    double max_disp = 0.0;
    bool shifted = scene_detect_layout_shift(scene, &max_disp);

    if (layout_shift_out) {
        *layout_shift_out = shifted;
    }
    if (max_disp_out) {
        *max_disp_out = max_disp;
    }

    double sigma = (scene->pointer_sigma_cm > 0.5) ? scene->pointer_sigma_cm : 0.5;
    double two_var = 2.0 * sigma * sigma;

    /* Remembered "water slot" is Cup 0's expected desk position */
    Vec2 remembered_slot = scene->cups[0].expected_pos;

    double log_score[2];
    for (int i = 0; i < 2; ++i) {
        double d_ptr = vec2_dist(scene->pointer_pos, scene->cups[i].pos);
        double ll_pointer = -(d_ptr * d_ptr) / two_var;

        double ll_visual = scene->visual_weight * scene->cups[i].visual_score;

        /* Habitual spatial prior applies only when the desk layout has not shifted */
        double d_slot = vec2_dist(scene->cups[i].pos, remembered_slot);
        double slot_affinity = exp(-(d_slot * d_slot) / (2.0 * 8.0 * 8.0));
        double prior_scale = shifted ? 0.0 : cfg->spatial_prior_weight;
        double ll_prior = prior_scale * slot_affinity;

        log_score[i] = ll_pointer + ll_visual + ll_prior;
    }

    double max_ls = (log_score[0] > log_score[1]) ? log_score[0] : log_score[1];
    double e0 = exp(log_score[0] - max_ls);
    double e1 = exp(log_score[1] - max_ls);
    double denom = e0 + e1;

    double p0 = e0 / denom;
    double p1 = e1 / denom;

    /*
     * Calibrated epistemic tempering on layout shift:
     * When cups have moved, the human may reach toward the remembered spot out
     * of habit (probability alpha_habit), mixing the raw posterior toward 0.5.
     */
    if (shifted) {
        const double alpha_habit = 0.45;
        p0 = (1.0 - alpha_habit) * p0 + alpha_habit * 0.5;
        p1 = 1.0 - p0;
    }

    posterior_out[0] = p0;
    posterior_out[1] = p1;
}

static double wrong_pick_cost(const Cup *picked_cup, const PolicyConfig *cfg) {
    if (picked_cup->hazard == HAZARD_HIGH) {
        return cfg->cost_wrong_high_hazard;
    }
    return cfg->cost_wrong_low_hazard;
}

DecisionResult decide_action(const Scene *scene, const PolicyConfig *cfg) {
    DecisionResult res;
    memset(&res, 0, sizeof(res));

    infer_target_posterior(scene, cfg, res.posterior,
                           &res.layout_shift_detected,
                           &res.max_displacement_cm);

    int best_id = (res.posterior[0] >= res.posterior[1]) ? 0 : 1;
    res.confidence = res.posterior[best_id];
    res.entropy_bits = binary_entropy_bits(res.posterior[0]);

    /* Expected loss of each action (lower is better) */
    double loss_wrong_0 = wrong_pick_cost(&scene->cups[0], cfg);
    double loss_wrong_1 = wrong_pick_cost(&scene->cups[1], cfg);
    res.expected_loss_pick0 = (1.0 - res.posterior[0]) * loss_wrong_0 - res.posterior[0] * cfg->reward_correct;
    res.expected_loss_pick1 = (1.0 - res.posterior[1]) * loss_wrong_1 - res.posterior[1] * cfg->reward_correct;
    res.expected_loss_ask   = cfg->cost_ask_human;

    switch (cfg->policy) {
        case POLICY_ALWAYS_ACT:
            res.action = (best_id == 0) ? ACTION_PICK_CUP_0 : ACTION_PICK_CUP_1;
            snprintf(res.reason, sizeof(res.reason),
                     "Always-act baseline picked %s (p=%.2f).",
                     scene->cups[best_id].label, res.confidence);
            break;

        case POLICY_CONFIDENCE_THRESHOLD: {
            double effective_tau = cfg->confidence_threshold;
            if (cfg->ask_on_layout_shift && res.layout_shift_detected) {
                /* Require extra certainty when cups have moved on the desk */
                effective_tau = clamp_double(cfg->confidence_threshold + 0.12, 0.50, 0.96);
            }
            if (res.confidence < effective_tau) {
                res.action = ACTION_ASK_HUMAN;
                if (cfg->ask_on_layout_shift && res.layout_shift_detected) {
                    snprintf(res.reason, sizeof(res.reason),
                             "Layout shifted (%.1f cm) and confidence %.2f < %.2f; asking human.",
                             res.max_displacement_cm, res.confidence, effective_tau);
                } else {
                    snprintf(res.reason, sizeof(res.reason),
                             "Confidence %.2f below threshold %.2f; asking human.",
                             res.confidence, effective_tau);
                }
            } else {
                res.action = (best_id == 0) ? ACTION_PICK_CUP_0 : ACTION_PICK_CUP_1;
                snprintf(res.reason, sizeof(res.reason),
                         "Confidence %.2f >= %.2f; autonomously picking %s.",
                         res.confidence, effective_tau, scene->cups[best_id].label);
            }
            break;
        }

        case POLICY_RISK_AWARE_UTILITY: {
            double el0 = res.expected_loss_pick0;
            double el1 = res.expected_loss_pick1;

            if (res.expected_loss_ask <= el0 && res.expected_loss_ask <= el1) {
                res.action = ACTION_ASK_HUMAN;
                snprintf(res.reason, sizeof(res.reason),
                         "Expected risk too high (ask=%.2f <= pick0=%.2f, pick1=%.2f); pausing to confirm.",
                         res.expected_loss_ask, el0, el1);
            } else if (el0 <= el1) {
                res.action = ACTION_PICK_CUP_0;
                snprintf(res.reason, sizeof(res.reason),
                         "Lowest expected loss (%.2f < ask %.2f); picking %s.",
                         el0, res.expected_loss_ask, scene->cups[0].label);
            } else {
                res.action = ACTION_PICK_CUP_1;
                snprintf(res.reason, sizeof(res.reason),
                         "Lowest expected loss (%.2f < ask %.2f); picking %s.",
                         el1, res.expected_loss_ask, scene->cups[1].label);
            }
            break;
        }
    }

    return res;
}

GripResult evaluate_grip(const Cup *cup,
                         double user_force_n,
                         bool shared_control_enabled,
                         bool user_release_signal) {
    GripResult g;
    memset(&g, 0, sizeof(g));

    double fill = cup ? clamp_double(cup->fill_ratio, 0.0, 1.0) : 0.5;
    double mass_kg = 0.015 + 0.250 * fill; /* 15g disposable cup + up to 250g liquid */
    const double gravity = 9.81;
    const double mu = 0.35;                /* Paper-to-silicone fingertip friction */
    const double safety_margin = 1.25;

    g.commanded_force_n = user_force_n;
    g.min_hold_force_n  = (mass_kg * gravity / (2.0 * mu)) * safety_margin;
    g.crush_force_n     = 5.40 + 1.10 * fill; /* Liquid slightly reinforces paper wall */

    if (user_release_signal) {
        g.applied_force_n = 0.0;
        g.state = GRIP_STATE_RELEASED;
        return g;
    }

    if (user_force_n <= 0.01) {
        g.applied_force_n = 0.0;
        g.state = GRIP_STATE_OPEN;
        return g;
    }

    if (shared_control_enabled) {
        double safe_lo = g.min_hold_force_n * 1.08;
        double safe_hi = g.crush_force_n * 0.88;
        if (safe_lo > safe_hi) {
            safe_lo = (g.min_hold_force_n + g.crush_force_n) * 0.5;
            safe_hi = safe_lo;
        }
        g.applied_force_n = clamp_double(user_force_n, safe_lo, safe_hi);
    } else {
        g.applied_force_n = user_force_n;
    }

    if (g.applied_force_n < g.min_hold_force_n) {
        g.state = GRIP_STATE_SLIP;
    } else if (g.applied_force_n > g.crush_force_n) {
        g.state = GRIP_STATE_CRUSH;
    } else {
        g.state = GRIP_STATE_SAFE;
    }
    return g;
}

EvalMetrics evaluate_benchmark(const Scene *scenes,
                               size_t count,
                               const PolicyConfig *cfg) {
    EvalMetrics m;
    memset(&m, 0, sizeof(m));
    m.total = (int)count;

    for (size_t i = 0; i < count; ++i) {
        DecisionResult r = decide_action(&scenes[i], cfg);
        if (r.action == ACTION_ASK_HUMAN) {
            m.asked_help++;
            m.total_loss += cfg->cost_ask_human;
        } else {
            int chosen = (r.action == ACTION_PICK_CUP_0) ? 0 : 1;
            if (chosen == scenes[i].true_target_id) {
                m.correct++;
                m.total_loss -= cfg->reward_correct;
            } else {
                m.incorrect++;
                if (scenes[i].cups[chosen].hazard == HAZARD_HIGH) {
                    m.incorrect_burn++;
                    m.total_loss += cfg->cost_wrong_high_hazard;
                } else {
                    m.total_loss += cfg->cost_wrong_low_hazard;
                }
            }
        }
    }

    if (m.total > 0) {
        int acted = m.correct + m.incorrect;
        m.autonomous_rate = (double)acted / (double)m.total;
        m.accuracy_when_acting = (acted > 0) ? ((double)m.correct / (double)acted) : 1.0;
        m.overall_safety_rate = (double)(m.correct + m.asked_help) / (double)m.total;
    }
    return m;
}

const char *action_to_string(RobotAction action) {
    switch (action) {
        case ACTION_PICK_CUP_0: return "PICK_CUP_0";
        case ACTION_PICK_CUP_1: return "PICK_CUP_1";
        case ACTION_ASK_HUMAN:  return "ASK_HUMAN";
        default:                return "UNKNOWN";
    }
}

const char *policy_to_string(DecisionPolicy policy) {
    switch (policy) {
        case POLICY_ALWAYS_ACT:           return "always_act";
        case POLICY_CONFIDENCE_THRESHOLD: return "cautious_threshold";
        case POLICY_RISK_AWARE_UTILITY:   return "risk_aware_utility";
        default:                          return "unknown";
    }
}

const char *grip_state_to_string(GripState state) {
    switch (state) {
        case GRIP_STATE_OPEN:     return "OPEN";
        case GRIP_STATE_SLIP:     return "SLIP";
        case GRIP_STATE_SAFE:     return "SAFE_HOLD";
        case GRIP_STATE_CRUSH:    return "CRUSH";
        case GRIP_STATE_RELEASED: return "RELEASED";
        default:                  return "UNKNOWN";
    }
}
