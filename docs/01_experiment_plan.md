# Experiment Plan

Version 0.1 — 30 December 2026. Written before any hardware arrived, so that the
design is fixed in advance and cannot be quietly reshaped around whatever the
results happen to be.

---

## 1. The gap being addressed

Surveys of multi-sensor fusion in IoT report accuracy in detail and resource cost
almost not at all. Where cost appears it is usually as floating-point operation
counts or model size, both of which are proxies. Neither tells a designer how
many millijoules a fusion step draws on the device that will actually run it,
and neither captures what is given up to obtain the accuracy.

Two specific omissions motivate this work.

**The coverage cost of decision-level gating is rarely stated.** When a fusion
rule discards corrupted measurements, it buys accuracy by producing fewer
estimates. Papers report the improved error on the measurements that survive and
seldom report how many were thrown away. For a wearable that is supposed to
report a heart rate every few seconds, a method that halves the error but also
halves the output rate is not obviously better.

**The point at which a method stops fitting is rarely located.** The literature
recommends learned fusion; the devices in the field often cannot hold it. The
boundary is a practical design fact and it is not published.

## 2. Question 1 — accelerometer-gated artefact rejection in wearable PPG

### Task

Estimate heart rate from a MAX30102 photoplethysmography sensor worn on the
finger, under induced motion, with an MPU6050 on the same limb.

### The reference problem, and how it is handled

There is no medical-grade reference heart-rate monitor available for this study.
Rather than pretend otherwise, the protocol is designed so that no absolute
reference is needed.

The subject remains seated and at rest throughout. Only the sensing hand is
moved. Because there is no exertion, the true heart rate stays approximately
constant across the whole capture. The rest-state estimate is therefore taken as
the per-capture baseline, and the metric is **deviation from that baseline during
motion**. Any large deviation is artefact, not physiology.

*Limitation, stated up front:* true heart rate does drift slowly even at rest,
and arm movement produces a small genuine cardiovascular response. This bounds
the resolution of the measurement at roughly a few beats per minute. Deviations
of that order will not be claimed as results.

### Motion conditions

| Condition | Description |
|---|---|
| R | Seated, hand still and supported |
| L | Light — slow finger flexion, hand resting |
| H | Heavy — deliberate hand shaking, roughly 2–3 Hz |

Each condition is captured for 60 seconds, three repeats, in the order
R-L-H-R-L-H-R-L-H so that any slow baseline drift is spread across conditions
rather than confounded with them.

### Methods compared

| ID | Method | Fusion level |
|---|---|---|
| M0 | PPG peak detection only | None (control) |
| M1 | Fixed-threshold accelerometer gating — reject windows whose acceleration variance exceeds a constant | Decision |
| M2 | Adaptive gating — threshold tracked from a running estimate of the acceleration noise floor | Decision |
| M3 | Confidence-weighted averaging over accepted windows, weights derived from acceleration variance | Data / feature |

M0 is the control and is expected to perform badly under H. That is the point —
without it there is nothing to improve on.

### Metrics

| Metric | Unit | Why |
|---|---|---|
| Mean absolute deviation from baseline HR | bpm | Accuracy |
| **Windows rejected** | % | The coverage cost, the thing surveys omit |
| **Effective output rate** | estimates/min | What a product actually delivers |
| Latency per window | µs | On-device, from a hardware timer |
| Flash, peak RAM | bytes | Fit |
| Energy per window | mJ | From the INA226 trace |

### The headline figure

Accuracy against coverage, one point per method. If gating moves a method up and
to the left, it is buying accuracy with output rate, and the exchange rate is the
result.

## 3. Question 2 — where each fusion method stops fitting

### Task

Estimate pitch and roll from the MPU6050's accelerometer and gyroscope.

### Reference

Static known angles. The board is held against the edges of a printed angle
template at 0, 30, 45, 60 and 90 degrees, ten seconds at each. Static angles are
a far cleaner reference than any attempt at controlled rotation, and need no
instrumentation.

Drift is measured separately: five minutes stationary, reporting the accumulated
angle error at the end.

### Methods compared

| ID | Method |
|---|---|
| A | Accelerometer only, no fusion (control) |
| B | Complementary filter — fixed-weight blend of accelerometer angle and integrated gyroscope rate |
| C | One-dimensional Kalman filter per axis |
| D | Small multilayer perceptron over a window of six-axis samples, via TensorFlow Lite for Microcontrollers |

### Devices

| Device | SRAM | FPU | Expectation |
|---|---|---|---|
| ESP32-S3 | ~512 KB | yes | All four methods fit |
| STM32F103C8T6 | 20 KB | no | D is expected not to fit |

**A method that does not fit is a result and will be reported as one**, with the
flash and RAM it required set against what the device has. The paper this work
follows from asserts that weighted averaging still runs on sensor nodes decades
after its supposed supersession. Question 2 is a direct test of that assertion,
and no source in that paper's reference list measures it.

### Metrics

RMS angle error at the static reference angles; accumulated drift over five
minutes; latency per fusion step; flash; peak RAM; energy per step.

## 4. Protocol rules

These are fixed now so they cannot be adjusted later to suit the data.

1. Three repeats of every capture. Report mean and spread, never a single run.
2. Identical supply for every device under test, logged by the INA226 throughout.
3. **The device under test never measures its own power.** The other board acts
   as the measurement instrument.
4. Compiler optimisation level recorded and held constant across methods.
5. Every raw capture is committed, including the ones that look wrong.
6. Timing is taken from an on-device hardware timer, not from host-side
   timestamps over the serial link.
7. **PSRAM is left disabled.** The ESP32-S3 modules used here are N16R8 parts
   and carry 8 MB of external PSRAM. It is not enabled, and that is a decision
   rather than an omission: a question about where fusion methods stop fitting
   is meaningless on a device given eight megabytes of working memory. The
   study measures against the 512 KB of internal SRAM, which is what a sensor
   node of this class realistically has. Any figure obtained with PSRAM enabled
   would not be comparable with the STM32F103 results and must not be mixed
   with them.

## 5. Threats to validity

- **Single subject, single sensor placement.** Nothing here generalises to a
  population. The claims are about method cost and the accuracy–coverage
  exchange, not about clinical accuracy.
- **Induced motion is not real-world motion.** Deliberate shaking is more
  regular than walking. This probably flatters the gating methods.
- **Energy figures depend on the averaging setting used to obtain them.** The
  INA226 averages in hardware, so a steady-state mean and a transient peak come
  from different configurations of the same instrument. Each reported number
  carries its setting. The USB power meter provides an independent cross-check
  of the mean, and any disagreement will be reported rather than resolved
  silently.
- **Deep-sleep current is near the instrument's resolution floor** at roughly
  25 µA per bit, so sleep figures are upper bounds rather than measurements.
- **Part-to-part variation.** Three ESP32-S3 boards were obtained rather than
  one, so variation between nominally identical devices can be measured instead
  of assumed away. Every headline figure is to be repeated on all three boards
  and reported with its spread. Only one STM32F103 is available, so for that
  device the limitation stands.

## 6. Schedule

| Window | Work |
|---|---|
| Jan 2027 | Toolchain, sensors reading, INA226 verified against the USB meter |
| Feb 2027 | Question 1 firmware and captures |
| Mar 2027 | Question 2 firmware and captures |
| Apr 2027 | Analysis and figures |
| May–Jun 2027 | Write-up; consider arXiv and a fee-free journal route |
