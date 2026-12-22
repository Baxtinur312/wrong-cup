# A Perfect Grip on the Wrong Cup (`wrong-cup`)

> **Research Question:** *When should an assistive robot act autonomously, and when should it pause to ask for human confirmation?*

An engineering simulation and decision-theory study in **C11**, **Python**, and **interactive HTML5 Canvas**, developed from my Korea University UNIV 202 photo essay *A Perfect Grip on the Wrong Cup*.

---

## Motivation & Story

Suppose a disposable paper cup of **cold water** sits on the right side of a desk and a cup of **hot tea** sits on the left. Once you teach an assistive robot *"my water is on the right,"* it can serve you reliably—until a friend moves both cups to make room for a laptop. Later, when you ask for water, a robot that relies blindly on spatial habit executes a **perfect, spill-free grip on the wrong cup**, bringing scalding tea to your lips.

Physical manipulation ("how to hold a disposable cup without slipping or crushing it") and intent selection ("which cup the user actually wants") are two separate problems. Drawing on shared-control robotics (Trout et al., 2025) and human agency in HRI (Glawe et al., 2026), this repository models both:

1. **Bayesian Intent Inference & Layout-Shift Detection** (`src/decision.c`): Combines noisy human pointer proximity, visual similarity cues, and a spatial habit prior that is dropped and tempered when cup displacement reveals a desk rearrangement.
2. **Three Decision Policies Compared Head-to-Head**:
   - `always_act`: Naive autonomy baseline—always picks the MAP cup, never asks.
   - `cautious_threshold`: Asks for confirmation whenever $\max_i P(T = c_i) < \tau$ (and tightens $\tau$ upon layout shift).
   - `risk_aware_utility`: Bayes-optimal expected-loss rule weighing **asymmetric physical hazard** ($L_{\text{burn}} = 12.0$ for hot tea vs. $L_{\text{cold}} = 3.0$ for a cold drink) against **confirmation friction** ($C_{\text{ask}} = 1.0$).
3. **Shared-Control Fingertip Grip Model** (`evaluate_grip`): Clamps user-commanded normal force into the paper cup's safe non-slip / non-crush band as a function of liquid fill ratio, with an immediate user **STOP / RELEASE** override.

---

## Interactive Browser Prototype

Open [`web/index.html`](web/index.html) directly in any modern browser (no build step or server required):

- Drag the **human pointer** or either **cup** across the 52 cm × 36 cm desk.
- Click **Swap Cups (Friend's Laptop)** to trigger a desk rearrangement and watch posterior tempering + confirmation behavior respond live.
- Click **Drink 2: Hot Tea ↔ Cold Juice** to compare asymmetric burn risk vs. two cold drinks.
- Experiment with $\tau$, sensor noise $\sigma$, burn cost $L_{\text{burn}}$, shared-control grip clamping, and the **STOP / RELEASE GRIP** button while watching the 48-scenario benchmark update in real time.

---

## Experimental Results

All tables and figures below are generated directly from the compiled C11 engine (`./wrong-cup-sim` + `experiments/run_experiments.py`).

### 1. 48-Scenario Structured Benchmark

The benchmark spans 4 regimes: **18 static clear-intent**, **12 ambiguous midpoint**, **8 noisy/glare visual cue**, and **10 swapped-cup hot-tea traps** ($\tau = 0.80$, $L_{\text{burn}} = 12.0$, $L_{\text{cold}} = 3.0$, $C_{\text{ask}} = 1.0$).

| Decision Policy | Autonomous Correct | Incorrect (Total) | Hot-Tea Burns | Asked Human | Total Loss | Safety Rate |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `always_act` | 33 | 15 | **6** | 0 | 99.00 | 68.8% |
| `cautious_threshold` ($\tau = 0.80$) | 22 | 1 | **0** | 25 | 28.00 | 97.9% |
| `risk_aware_utility` | **29** | 3 | **0** | **16** | **25.00** | 93.8% |

![48-Scenario Structured Benchmark](docs/figures/benchmark_48.png)

**Why reducing mistakes also reduces independent successes:** Asking whenever uncertainty rises cuts wrong picks from 15 → 1 (`cautious_threshold`), but also forces the robot to pause on borderline cases where it would have guessed right (33 → 22 autonomous successes). By accounting for *asymmetric burn risk*, `risk_aware_utility` eliminates all 6 hot-tea burns while preserving **+32% more autonomous successes** (29 vs. 22) and **36% fewer interruptions** (16 vs. 25) than a fixed confidence threshold.

### 2. Autonomy vs. Safety Pareto Frontier (500 Monte Carlo Trials)

![Autonomy vs Safety Pareto Tradeoff](docs/figures/pareto_tradeoff.png)

Across 500 deterministic Monte Carlo trials (45% static, 30% ambiguous, 25% swapped cups with habitual wrong-side reaches), sweeping $\tau \in [0.50, 0.98]$ exposes the smooth autonomy–mistake tradeoff, while sweeping $C_{\text{ask}} \in [0.2, 3.0]$ under `risk_aware_utility` dominates the burn-risk frontier—keeping hot-tea burns near **0%** even at high autonomy.

### 3. Hazard Ablation: Hot Tea vs. Two Cold Drinks (500 Trials)

| Condition | Policy | Correct | Incorrect | Hot-Tea Burns | Asked Human | Autonomous Rate | Total Loss |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| Hot Tea vs. Cold Water | `always_act` | 363 | 137 | **71** | 0 | 100.0% | 1050.0 |
| Hot Tea vs. Cold Water | `cautious_threshold` | 263 | 18 | 2 | 219 | 56.2% | 291.0 |
| Hot Tea vs. Cold Water | `risk_aware_utility` | **304** | 51 | **0** | **145** | **71.0%** | 298.0 |
| Two Cold Drinks | `always_act` | 363 | 137 | 0 | 0 | 100.0% | 411.0 |
| Two Cold Drinks | `cautious_threshold` | 263 | 18 | 0 | 219 | 56.2% | 273.0 |
| Two Cold Drinks | `risk_aware_utility` | **329** | 100 | 0 | **71** | **85.8%** | 371.0 |

![Hazard Ablation](docs/figures/risk_ablation.png)

**Key insight:** A fixed confidence threshold asks **43.8%** of the time regardless of whether a burn hazard exists. `risk_aware_utility` cuts confirmation fatigue in half (**29.0% → 14.2%**) when both cups are cold—while simultaneously revealing an important calibration lesson: in the `two_cold_drinks` regime, uncalibrated habitual wrong-side reaches push `risk_aware_utility`'s total loss above `cautious_threshold` (371 vs. 273), demonstrating that **decision-theoretic policies depend on posterior calibration under distribution shift**.

### 4. Shared-Control Fingertip Force Demo (75% Full Paper Cup)

```text
Cmd (N)    | Release  | Manual Grip        | Shared Control
-----------+----------+--------------------+--------------------
    1.50 N | no       |  1.50 N (SLIP     ) |  3.83 N (SAFE_HOLD)
    3.80 N | no       |  3.80 N (SAFE_HOLD) |  3.83 N (SAFE_HOLD)
    4.80 N | no       |  4.80 N (SAFE_HOLD) |  4.80 N (SAFE_HOLD)
    7.50 N | no       |  7.50 N (CRUSH    ) |  5.48 N (SAFE_HOLD)
    5.00 N | YES      |  0.00 N (RELEASED ) |  0.00 N (RELEASED )
```

---

## Quick Start

### Prerequisites
- C11 compiler (`gcc` or `clang`) and `make`
- Optional for regenerating charts: Python 3 with `matplotlib` and `numpy`

### Build, Test, and Run

```bash
# Compile strict C11 binary (-Wall -Wextra -Werror -pedantic)
make all

# Run all 35 unit & integration assertions
make test

# Run AddressSanitizer + UndefinedBehaviorSanitizer checks
make sanitize

# Run benchmarks & grip demo
./wrong-cup-sim benchmark
./wrong-cup-sim grip-demo
./wrong-cup-sim ablation-csv

# Regenerate CSVs and matplotlib figures
python3 experiments/run_experiments.py
```

---

## Project Structure

```text
wrong-cup/
├── include/
│   ├── cup_world.h          # 2D workspace geometry, cup state, layout-shift detection
│   └── decision.h           # Bayesian inference, 3 policies, grip model, evaluation metrics
├── src/
│   ├── cup_world.c
│   ├── decision.c
│   ├── scenarios.c          # Deterministic 48-scenario benchmark & 500-trial Monte Carlo generator
│   └── main.c               # CLI entry point (benchmark, sweep-csv, ablation-csv, grip-demo)
├── tests/
│   └── test_decision.c      # 35 deterministic assertions (normalization, risk asymmetry, grip, monotonicity)
├── experiments/
│   └── run_experiments.py   # Runs compiled C engine and plots figures
├── web/
│   └── index.html           # Zero-build interactive HTML5 Canvas desk simulator
├── results/                 # Reproducible CSV outputs from the C simulator
├── docs/figures/            # Generated PNG plots embedded above
├── .github/workflows/ci.yml # Automated GCC build, unit tests, ASan/UBSan, JS syntax check
└── Makefile
```

---

## Known Limitations & Future Work

- **2D Synthetic Observations:** Cup coordinates, pointer noise, and visual similarity scores are simulated in 2D rather than extracted from live RGB-D / thermal camera streams. Integrating OpenCV hand-pose and cup tracking is the next milestone.
- **Static Calibration Under Shift:** Our layout-shift tempering constant ($\alpha_{\text{habit}} = 0.45$) is fixed rather than learned online from user feedback; adaptive online calibration would improve `risk_aware_utility` performance in low-hazard swapped regimes.
- **Two-Cup Scope:** The current model assumes binary cup selection ($N = 2$); extending the expected-loss matrix to $N$ objects with partial occlusion is straightforward via softmax over $N$ candidates.
- **Simplified Grip Mechanics:** Paper-cup buckling and slip are modeled as 1D quasi-static normal force bounds rather than full dynamic grasp stability with tilt/slosh physics.

---

## References

- Glawe, F., Schmeckel, T. U., Brauner, P., & Ziefle, M. (2026). Human autonomy and sense of agency in human-robot interaction: A systematic literature review. *International Journal of Social Robotics*, 18, Article 64. https://doi.org/10.1007/s12369-026-01402-1
- Trout, M. A., Mino, F. R., Olsen, C. D., Hansen, T. C., Teramoto, M., Warren, D. J., Segil, J. L., & George, J. A. (2025). Shared human-machine control of an intelligent bionic hand improves grasping and decreases cognitive burden for transradial amputees. *Nature Communications*, 16, Article 10418. https://doi.org/10.1038/s41467-025-65965-9
