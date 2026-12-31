# Question 1 — does the accelerometer help the pulse sensor?

Reads the pulse sensor and the motion sensor together, and estimates heart rate
four different ways at the same time from the same data.

| | Method | Uses motion? |
|---|---|---|
| **M0** | Pulse sensor only | No — this is the control |
| **M1** | Throw away windows with too much motion, fixed limit | Yes |
| **M2** | Same, but the limit is learned from your own stillness | Yes |
| **M3** | Keep everything, but trust quiet windows more | Yes |

All four see identical data, so any difference between them comes from the
method and nothing else.

## Before the first real capture

Run the bring-up firmware first. All five stages must pass.

Then **calibrate the limit**: run this firmware, sit still with your finger on
the sensor for two minutes, and watch the `accel_var` column. Note the largest
value you see while still. Set `ACCEL_VAR_LIMIT` in `src/main.cpp` a little
above it, and write the number and your reason in the lab notebook.

The values in the file now are placeholders. They are almost certainly wrong for
your board and your hand.

## The capture protocol

Stay **seated and at rest the whole time**. Move only your sensing hand. Your
real heart rate then barely changes, so any jump in the reading is artefact, not
physiology — which is why no medical reference monitor is needed.

| Condition | What you do |
|---|---|
| **R** | Hand still and supported |
| **L** | Slow finger movement, hand resting |
| **H** | Deliberate shaking, about 2–3 times a second |

**The firmware runs the schedule for you.** It prints a banner telling you what
to do next, and writes the condition into every row:

```
# ========================================================
# >>> BLOCK 4 of 9   HEAVY  - shake, about 2-3 times a second
# >>> next 64 seconds
# ========================================================
```

The order is `R L H  R L H  R L H` — three rounds, 64 seconds each, about ten
minutes in total. Alternating rounds spread any slow drift across all three
conditions instead of letting it pile up in one.

Blocks are 64 seconds because that is exactly 8 windows. Condition changes land
on window boundaries, so no row is ever half one condition and half another.

**Just watch the screen and do what the banner says.** You do not need a timer,
and you cannot lose track of which data is which.

## Saving the data

Output is CSV on serial at 115200 baud. Capture it to a file:

```
pio device monitor > ../../data/raw/q1_2027-01-15_run1.csv
```

Name files by date and run number. **Commit every capture, including the ones
that look wrong.**

## What each column means

| Column | Meaning |
|---|---|
| `window` | Window number, counting from zero |
| `condition` | `R` rest, `L` light, `H` heavy, `X` finished |
| `t_ms` | Milliseconds since the board started |
| `accel_var` | How much the hand moved, in g² — the gate's input |
| `hr_window` | Heart rate from this window alone, before any method |
| `accept_m1`, `accept_m2` | 1 = window kept, 0 = window thrown away |
| `hr_m0` … `hr_m3` | What each method currently reports |
| `us_m0` … `us_m3` | Microseconds each method took — the latency result |
| `rej_m1`, `rej_m2` | Running count of windows thrown away — the coverage cost |

`rej_m1` and `rej_m2` are the point of the whole study. Papers report the
improved accuracy; they rarely report how many measurements they binned to get
it.

## Settings to record in the notebook

Every capture, every time:

- The four gating constants at the top of `src/main.cpp`
- The flash and RAM figures PlatformIO prints after the build
- The INA226 averaging setting used for the power trace
- Which git commit the firmware was at
