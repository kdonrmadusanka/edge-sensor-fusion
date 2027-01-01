# Edge Sensor Fusion Benchmark

Measuring what multi-sensor data fusion actually costs on microcontroller-class
hardware, and how much accuracy it buys.

**Author:** Ravindu Madusanka — Tiangong University, School of Computer Science and Technology
**Status:** In progress. Hardware ordered December 2026; first measurements expected January 2027.

---

## Why this exists

The literature on multi-sensor fusion in IoT reports accuracy almost universally
and cost almost never. Surveys describe feature-level and decision-level fusion
as the modern default, yet the devices that actually carry sensors in the field
are 8-to-240 MHz microcontrollers with tens to hundreds of kilobytes of RAM.
Whether the recommended methods fit on those devices, and what they draw from
the battery when they do, is largely unmeasured.

This repository measures it directly.

## The two questions

**Q1 — Does accelerometer-gated artefact rejection improve wearable heart-rate
estimation, and what does the second sensor cost?**

Photoplethysmography (PPG) degrades badly under motion. The standard remedy is
to fuse an inertial signal so that corrupted intervals can be identified and
discarded. This is a decision-level fusion: the accelerometer never contributes
to the heart-rate estimate, it only vetoes it.

**Q2 — Where does each fusion method stop fitting?**

The same orientation-estimation task is implemented at four levels of
sophistication and run on two devices an order of magnitude apart in capability.
The point at which a method no longer fits is itself a result.

## Hardware

| Part | Role |
|---|---|
| ESP32-S3 | Device under test — ~512 KB SRAM, FPU, WiFi |
| STM32F103C8T6 "Blue Pill" | Device under test — 20 KB SRAM, no FPU, no radio |
| MPU6050 | Accelerometer + gyroscope |
| MAX30102 | PPG / pulse oximetry |
| INA226 | Current and voltage logging on the supply rail |
| USB power meter | Independent cross-check of the INA226 |

Full wiring, shunt selection and averaging settings: [`docs/02_hardware_setup.md`](docs/02_hardware_setup.md)

## What gets measured

For every method, on every device:

- **Accuracy** — error against the agreed reference for that task
- **Latency** — microseconds per fusion step, measured on-device
- **Flash** — bytes of program memory
- **RAM** — peak static and stack use
- **Energy** — millijoules per fusion step, from the INA226 trace

Failures to fit are recorded as results, not omitted.

## Layout

```
docs/       experiment plan, hardware setup, lab notebook
firmware/   ESP32-S3 and STM32 source
analysis/   Python for parsing logs and producing figures
data/       raw captures (raw/) and cleaned series (processed/)
results/    generated figures and tables
```

## Reproducing

Bring-up firmware for the ESP32-S3 is committed and documented in
[`firmware/esp32_s3/README.md`](firmware/esp32_s3/README.md) — five staged
checks that verify the toolchain, the I2C wiring, the current monitor against a
known resistor, and each sensor in turn.

The step-by-step procedure is [`docs/04_q1_runsheet.md`](docs/04_q1_runsheet.md).

Question 1 measurement firmware is committed and documented in
[`firmware/esp32_s3_q1/README.md`](firmware/esp32_s3_q1/README.md) — it runs all
four fusion methods on identical data and logs CSV over serial.

Question 2 firmware (methods A, B and C) is committed and documented in
[`firmware/esp32_s3_q2/README.md`](firmware/esp32_s3_q2/README.md), with its
procedure in [`docs/05_q2_runsheet.md`](docs/05_q2_runsheet.md) and a printable
angle reference in [`docs/printable/`](docs/printable/).

Still to come: the Blue Pill port, method D (which needs a model trained on
captures that do not exist yet), and the analysis scripts. No sensor
measurements have been taken.

## Licence

MIT. See [LICENSE](LICENSE).
