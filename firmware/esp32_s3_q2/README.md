# Question 2 — where does each fusion method stop fitting?

Estimates pitch and roll from the MPU6050 three ways at once, on identical data.

| | Method | What it uses |
|---|---|---|
| **A** | Accelerometer only | Gravity direction. No fusion — the control |
| **B** | Complementary filter | Fixed blend of accelerometer and gyroscope |
| **C** | Kalman filter | Same two sensors, plus it estimates the gyroscope's drifting zero |
| **D** | Small neural network | **Not in phase 1 — see below** |

## Why method D is missing, and why that is correct

D needs a trained model, and a model needs data. There is none yet.

So phase 1 does the honest thing: it runs A, B and C **and logs every raw
six-axis sample**. Once you have captures, D is trained offline on your own
data, then deployed and measured in phase 2.

Writing D first would mean training it on somebody else's data and reporting
its cost on yours. That is the kind of shortcut that makes a result worthless.

**Phase 2 is where the headline result of Question 2 comes from** — the point at
which D no longer fits on the Blue Pill's 20 KB. Phase 1 builds the data that
makes phase 2 possible.

## Before running

1. Bring-up stages 1–5 must all pass.
2. Copy your `SDA_PIN` and `SCL_PIN` into `src/main.cpp`.
3. **Print the template** — [`docs/printable/angle_template_A4.svg`](../../docs/printable/angle_template_A4.svg)
4. Tape it to a wall, **vertical**. Check with a phone spirit level.

> A sheet that leans by 3° puts a 3° error into every reference angle and
> nothing in the data will reveal it. This is the largest avoidable error in
> Question 2.

## What it does

| Phase | Duration | You do |
|---|---|---|
| Settle | 5 s | Lay the board flat, let the filters prime |
| Static × 5 | 10 s each | Hold at 0°, 30°, 45°, 60°, 90° |
| Drift | 5 min | **Lay it flat and do not touch it** |

About six minutes. The firmware announces each step and writes the target angle
into every row.

## Capturing

Serial runs at **921600**, not 115200 — it is logging raw data at 100 Hz as
well as three methods' outputs.

```
pio device monitor > ../../data/raw/q2_2027-01-20_run1.csv
```

## Columns

| Column | Meaning |
|---|---|
| `t_ms` | Milliseconds since start |
| `phase` | `settle`, `static` or `drift` |
| `target_deg` | The angle you were asked to hold, or `-1` |
| `ax`…`gz` | **Raw six-axis data — this is what trains method D** |
| `pitch_a`…`roll_c` | Each method's estimate, degrees |
| `us_a`, `us_b`, `us_c` | Microseconds each method took — the latency result |

## The two results this produces

**Accuracy:** error against the held angle, per method, at five angles.

**Drift:** how far each method wanders over five minutes while perfectly still.
Expect A to be steady but noisy, B to drift, and C to drift least — because C
is the only one that estimates the gyroscope's bias. If that ordering does not
appear, something is wrong and it is worth more than a shrug.

## Tuning

`COMP_ALPHA` and the three Kalman constants are starting guesses. Record
whatever values produced each capture. Changing them between runs and not
writing it down destroys the comparison.
