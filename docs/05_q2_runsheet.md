# Question 2 — Run Sheet

Do Question 1 first. This sheet assumes bring-up passed and you have captured at
least one Q1 run.

**Needs:** MPU6050, ESP32-S3, breadboard and wires, the printed template.
The Blue Pill half additionally needs an **ST-Link V2**.

---

## Part P — preparation

- [ ] **P1.** Print [`printable/angle_template_A4.svg`](printable/angle_template_A4.svg).
      "Fit to page" is fine — scaling changes lengths, never angles.
- [ ] **P2.** Tape it to a wall or stand it against books. It must be **vertical**.
- [ ] **P3.** Check it is upright with a phone spirit level. Write down what the
      level said.

      > ⚠️ A sheet leaning 3° puts 3° of error into every reference angle, and
      > nothing in the data will show it. This is the biggest avoidable error in
      > Question 2.

- [ ] **P4.** Copy `SDA_PIN` and `SCL_PIN` into `firmware/esp32_s3_q2/src/main.cpp`.
- [ ] **P5.** Build it. Record flash and RAM from PlatformIO's report.

---

## Part Q — ESP32-S3 captures, methods A, B, C

- [ ] **Q1.** Upload. Open the monitor at **921600** baud, not 115200.
- [ ] **Q2.** Start logging:

      ```
      pio device monitor > ../../data/raw/q2_2027-01-XX_board1_run1.csv
      ```

- [ ] **Q3.** Follow the banners: settle flat, then hold 0°, 30°, 45°, 60°, 90°
      for ten seconds each.
- [ ] **Q4.** Drift test — lay it flat and **do not touch it for five minutes**.
      Walk away. Bumping the table invalidates the run.
- [ ] **Q5.** Check the file: `phase` shows settle/static/drift, `target_deg`
      cycles through the five angles.
- [ ] **Q6.** Repeat on **boards 2 and 3**.
- [ ] **Q7.** Commit every capture.
- [ ] **Q8.** Notebook entry: template level reading, the tuning constants, which
      board, and anything that felt unsteady.

---

## Part R — the Blue Pill

- [ ] **R1.** Confirm you actually have an **ST-Link V2**. Without it the Blue
      Pill cannot be flashed at all.

      > If you do not have one, say so — there are workarounds, and it changes
      > what Question 2 can claim.

- [ ] **R2.** Wire SWD: SWCLK, SWDIO, GND, 3.3V. Both BOOT jumpers at 0.
- [ ] **R3.** Blink test, to prove the flashing path.
- [ ] **R4.** MPU6050 on I2C1 — **SCL = PB6, SDA = PB7**.
- [ ] **R5.** Port methods A, B and C. *(Firmware not written yet.)*
- [ ] **R6.** Record flash and RAM **against the Blue Pill's own limits**:
      64 KB flash, **20 KB RAM**.

      > Do not compare Blue Pill flash with ESP32 flash directly. The ESP32
      > figure is mostly Arduino framework; the Blue Pill has no such baseline.
      > Each device is compared against itself.

- [ ] **R7.** Same capture protocol, same printed template.

---

## Part S — method D, the neural network

This is where Question 2's headline result comes from. It cannot start until
Parts Q and R have produced data.

- [ ] **S1.** Train a small network offline on your own captures, using the raw
      `ax`…`gz` columns with the held angle as the target.
- [ ] **S2.** Convert it for TensorFlow Lite Micro.
- [ ] **S3.** Deploy on the ESP32-S3. Measure accuracy, latency, flash, RAM.
- [ ] **S4.** **Attempt to deploy it on the Blue Pill.**
- [ ] **S5.** If it does not fit, record **exactly how much it needed against
      the 20 KB available**. That number is the result — not a failure to
      report, but the finding itself.

      > Already indicative, from the 1 January entry: simply starting the
      > ESP32's WiFi stack costs 21,148 bytes of RAM — more than the Blue Pill
      > has in total, before any model exists.

---

## What finished looks like

Three boards × three methods × five angles, drift over five minutes, latency,
flash and RAM for every method on both devices, and a clear statement of where
method D stops fitting.

Tell me when Parts Q and R are done and I will write the training pipeline and
the figures.
