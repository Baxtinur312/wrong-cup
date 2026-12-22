#include "decision.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s <mode> [options]\n"
            "Modes:\n"
            "  benchmark            Run the 48-scenario structured benchmark across all 3 policies\n"
            "  sweep-csv            Sweep confidence threshold tau in [0.50, 0.99] (CSV output)\n"
            "  ablation-csv         Compare Hot Tea vs. All-Cold 500-trial Monte Carlo ablation (CSV)\n"
            "  grip-demo            Demonstrate shared-control fingertip force bounds & release\n"
            "Options:\n"
            "  --tau <float>        Confidence threshold for cautious policy (default: 0.80)\n"
            "  --burn-cost <float>  High-hazard wrong-cup loss (default: 12.0)\n"
            "  --ask-cost <float>   Confirmation friction cost (default: 1.0)\n",
            prog);
}

static void run_benchmark_48(double tau, double burn_cost, double ask_cost) {
    Scene scenes[48];
    size_t n = generate_48_scenarios(scenes, 48);

    DecisionPolicy policies[3] = {
        POLICY_ALWAYS_ACT,
        POLICY_CONFIDENCE_THRESHOLD,
        POLICY_RISK_AWARE_UTILITY
    };

    printf("A Perfect Grip on the Wrong Cup — 48-Scenario Benchmark\n");
    printf("Parameters: tau=%.2f, burn_cost=%.1f, low_cost=3.0, ask_cost=%.1f\n\n",
           tau, burn_cost, ask_cost);
    printf("%-22s | %7s | %9s | %5s | %9s | %10s | %9s\n",
           "Policy", "Correct", "Incorrect", "Burns", "Ask Help", "Total Loss", "Safety %");
    printf("-----------------------+---------+-----------+-------+-----------+------------+----------\n");

    for (int i = 0; i < 3; ++i) {
        PolicyConfig cfg = policy_config_default(policies[i]);
        cfg.confidence_threshold = tau;
        cfg.cost_wrong_high_hazard = burn_cost;
        cfg.cost_ask_human = ask_cost;
        EvalMetrics m = evaluate_benchmark(scenes, n, &cfg);
        printf("%-22s | %7d | %9d | %5d | %9d | %10.2f | %8.1f%%\n",
               policy_to_string(policies[i]),
               m.correct, m.incorrect, m.incorrect_burn, m.asked_help,
               m.total_loss, m.overall_safety_rate * 100.0);
    }
}

static void run_sweep_csv(double burn_cost, double ask_cost) {
    Scene scenes[500];
    size_t n = generate_monte_carlo_scenarios(scenes, 500, 20261222u, false);

    printf("policy,param,correct,incorrect,burns,asked_help,total_loss,autonomous_rate,accuracy_when_acting,safety_rate\n");

    /* Baseline always_act */
    {
        PolicyConfig cfg = policy_config_default(POLICY_ALWAYS_ACT);
        cfg.cost_wrong_high_hazard = burn_cost;
        cfg.cost_ask_human = ask_cost;
        EvalMetrics m = evaluate_benchmark(scenes, n, &cfg);
        printf("%s,%.2f,%d,%d,%d,%d,%.2f,%.4f,%.4f,%.4f\n",
               policy_to_string(cfg.policy), 0.50,
               m.correct, m.incorrect, m.incorrect_burn, m.asked_help,
               m.total_loss, m.autonomous_rate, m.accuracy_when_acting, m.overall_safety_rate);
    }

    /* Sweep cautious threshold tau */
    for (int step = 50; step <= 98; step += 2) {
        double tau = (double)step / 100.0;
        PolicyConfig cfg = policy_config_default(POLICY_CONFIDENCE_THRESHOLD);
        cfg.confidence_threshold = tau;
        cfg.cost_wrong_high_hazard = burn_cost;
        cfg.cost_ask_human = ask_cost;
        EvalMetrics m = evaluate_benchmark(scenes, n, &cfg);
        printf("%s,%.2f,%d,%d,%d,%d,%.2f,%.4f,%.4f,%.4f\n",
               policy_to_string(cfg.policy), tau,
               m.correct, m.incorrect, m.incorrect_burn, m.asked_help,
               m.total_loss, m.autonomous_rate, m.accuracy_when_acting, m.overall_safety_rate);
    }

    /* Sweep risk-aware ask_cost from 0.2 to 3.0 */
    for (int step = 2; step <= 30; step += 2) {
        double c_ask = (double)step / 10.0;
        PolicyConfig cfg = policy_config_default(POLICY_RISK_AWARE_UTILITY);
        cfg.cost_wrong_high_hazard = burn_cost;
        cfg.cost_ask_human = c_ask;
        EvalMetrics m = evaluate_benchmark(scenes, n, &cfg);
        printf("%s,%.2f,%d,%d,%d,%d,%.2f,%.4f,%.4f,%.4f\n",
               policy_to_string(cfg.policy), c_ask,
               m.correct, m.incorrect, m.incorrect_burn, m.asked_help,
               m.total_loss, m.autonomous_rate, m.accuracy_when_acting, m.overall_safety_rate);
    }
}

static void run_ablation_csv(double tau, double burn_cost, double ask_cost) {
    Scene hot_scenes[500];
    Scene cold_scenes[500];
    size_t n_hot  = generate_monte_carlo_scenarios(hot_scenes, 500, 20261222u, false);
    size_t n_cold = generate_monte_carlo_scenarios(cold_scenes, 500, 20261222u, true);

    DecisionPolicy policies[3] = {
        POLICY_ALWAYS_ACT,
        POLICY_CONFIDENCE_THRESHOLD,
        POLICY_RISK_AWARE_UTILITY
    };

    printf("condition,policy,correct,incorrect,burns,asked_help,total_loss,autonomous_rate,safety_rate\n");
    for (int cond = 0; cond < 2; ++cond) {
        const Scene *arr = (cond == 0) ? hot_scenes : cold_scenes;
        size_t n = (cond == 0) ? n_hot : n_cold;
        const char *label = (cond == 0) ? "hot_tea_vs_cold_water" : "two_cold_drinks";
        for (int i = 0; i < 3; ++i) {
            PolicyConfig cfg = policy_config_default(policies[i]);
            cfg.confidence_threshold = tau;
            cfg.cost_wrong_high_hazard = burn_cost;
            cfg.cost_ask_human = ask_cost;
            EvalMetrics m = evaluate_benchmark(arr, n, &cfg);
            printf("%s,%s,%d,%d,%d,%d,%.2f,%.4f,%.4f\n",
                   label, policy_to_string(policies[i]),
                   m.correct, m.incorrect, m.incorrect_burn, m.asked_help,
                   m.total_loss, m.autonomous_rate, m.overall_safety_rate);
        }
    }
}

static void run_grip_demo(void) {
    Scene s = scene_make_default();
    Cup *cup = &s.cups[0]; /* 75% full Cold Water paper cup */
    double test_forces[5] = {1.5, 3.8, 4.8, 7.5, 5.0};
    bool releases[5]      = {false, false, false, false, true};

    printf("Shared-Control Grip Force Demo (Paper Cup fill=%.0f%%)\n\n", cup->fill_ratio * 100.0);
    printf("%-10s | %-8s | %-18s | %-18s\n",
           "Cmd (N)", "Release", "Manual Grip", "Shared Control");
    printf("-----------+----------+--------------------+--------------------\n");
    for (int i = 0; i < 5; ++i) {
        GripResult manual = evaluate_grip(cup, test_forces[i], false, releases[i]);
        GripResult shared = evaluate_grip(cup, test_forces[i], true, releases[i]);
        printf("%8.2f N | %-8s | %5.2f N (%-9s) | %5.2f N (%-9s)\n",
               test_forces[i],
               releases[i] ? "YES" : "no",
               manual.applied_force_n, grip_state_to_string(manual.state),
               shared.applied_force_n, grip_state_to_string(shared.state));
    }
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const char *mode = argv[1];
    double tau = 0.80;
    double burn_cost = 12.0;
    double ask_cost = 1.0;

    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--tau") == 0 && i + 1 < argc) {
            tau = atof(argv[++i]);
        } else if (strcmp(argv[i], "--burn-cost") == 0 && i + 1 < argc) {
            burn_cost = atof(argv[++i]);
        } else if (strcmp(argv[i], "--ask-cost") == 0 && i + 1 < argc) {
            ask_cost = atof(argv[++i]);
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (strcmp(mode, "benchmark") == 0) {
        run_benchmark_48(tau, burn_cost, ask_cost);
    } else if (strcmp(mode, "sweep-csv") == 0) {
        run_sweep_csv(burn_cost, ask_cost);
    } else if (strcmp(mode, "ablation-csv") == 0) {
        run_ablation_csv(tau, burn_cost, ask_cost);
    } else if (strcmp(mode, "grip-demo") == 0) {
        run_grip_demo();
    } else {
        fprintf(stderr, "Unknown mode: %s\n", mode);
        print_usage(argv[0]);
        return 1;
    }

    return 0;
}
