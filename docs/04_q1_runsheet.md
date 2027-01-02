# Question 1 — Run Sheet

Step by step, in order. Tick each box as you finish it. Do not skip ahead — each
part depends on the one before it working.

---

## Part A — today, before the parts arrive

- [✔] **A1.** Install **VS Code**, then the **PlatformIO** extension inside it.
- [✔] **A2.** Open the folder `firmware/esp32_s3` in VS Code.
- [✔] **A3.** Press **Build** (the tick icon at the bottom). No board needed.
      If it compiles, your toolchain is ready.
- [✔] **A4.** Open `firmware/esp32_s3_q1` and press **Build** there too.
- [✔] **A5.** Write down the **flash** and **RAM** figures PlatformIO prints at
      the end of the Q1 build. These are your first real results.
- [✔] **A6.** Find a **resistor of known value** — anything from 100 Ω to 1 kΩ.
      You need it for step B6.
- [✔] **A7.** Commit and push whatever is not yet pushed.

Nothing else can be done until the hardware is in your hand.

---

## Part B0 — first parts arrived, sensors still to come

Boards, INA226 and USB meter in hand; MPU6050, MAX30102 and the breadboard not
yet. Everything here works without them.

- [x] **B0.1.** Commit the Part A ticks.
- [ ] **B0.2.** **Label the three ESP32-S3 boards 1, 2 and 3** with tape or a
      marker. From now on every measurement records which board produced it.
- [x] **B0.3.** INA226 shunt marking read: **`R050` = 0.05 Ω**. Firmware and
      docs updated to match. Resolution ~50 µA, ceiling ~1.64 A — ample.
- [ ] **B0.4.** Note the position of the INA226's **A0 / A1** address jumpers,
      so you know its address before you ever put it on the bus.
- [x] **B0.5.** Open `firmware/esp32_s3`, set `STAGE 1`, upload to **board 1**.
      LED blinks, `alive` on serial → upload path confirmed.
- [x] **B0.6.** Find your board's **SDA and SCL** pins from its pinout diagram.
      Set `SDA_PIN` and `SCL_PIN` in all three firmware projects.
- [x] **B0.7.** Set `STAGE 2`, upload. It will report **nothing found** — and
      that is the correct result with no sensors attached. It proves the scan
      runs and the bus does not hang.
- [x] **B0.8.** Open `firmware/esp32_s3_power_baseline`. Put the USB meter
      between the computer and board 1. Upload, run it, and write down the
      current for all four states.
- [x] **B0.9.** Repeat B0.8 on **board 2** and **board 3**.

      > This is the part-to-part variation measurement. Three boards, identical
      > firmware, identical states. Whatever spread you see is the floor on how
      > precisely any later claim can be stated.

- [x] **B0.10.** Notebook entry: the shunt marking, the pin numbers, and a
      table of four states × three boards.
- [x] **B0.11.** Commit.

### Power baseline table to fill

Filled 2 January 2027. These are the meter's *displayed* values. It quantises
in ~29 mA steps, so the figures in brackets are the midpoint estimates.

| State | Board 1 | Board 2 | Board 3 | Estimate |
|---|---|---|---|---|
| 1 Idle, radio off | 0 | 0-0.057 | 0-0.057 | ~30 mA |
| 2 Busy, radio off | 0.057 | 0.057-0.086 | 0.057-0.086 | ~70 mA |
| 3 WiFi on, idle | 0 | 0-0.057 | 0-0.057 | ~30 mA |
| 4 WiFi scanning | 0.086-0.115 | 0.086-0.115 | 0.086-0.115 | ~100 mA |

Supply voltage on meter: ~5.0 V. CPU: 240 MHz. Firmware commit: `1e8e073`.

**B0.9 did not succeed as a part-to-part measurement.** All three boards read
the same codes; the meter cannot resolve the difference between them. Carried
forward to the INA226. See the 2 January notebook entry.

- [x] **B0.12.** MPU6050 on the bus: answers at **0x68**, nine consecutive
      scans, no dropouts, I2C at 100 kHz. STAGE 4 returns live accelerometer
      and gyro values that respond correctly to tilt.
- [x] **B0.13.** STAGE 3 (INA226 against Ohm's law). **Found the INA226 reading
      24% high.** Calibrated against three resistors to an effective shunt of
      0.0621 ohm, against a module marked R050. Verified: implied resistances
      120.9 / 216.0 / 332.8 against marked 120 / 220 / 330, each inside its own
      tolerance. Current figures good to about 2%, limited by the standards.
- [x] **B0.14.** STAGE 5 (MAX30102 identity): part ID **0x15** as expected.

**Bring-up is complete. All five stages pass on real hardware.** Every sensor
answers, and the one instrument whose readings the whole study depends on was
checked against known standards before use - and needed correcting.

---

## Part B — the day the parts arrive

Do these one at a time. **Do not wire everything at once.**

- [x] **B1.** Shunt confirmed as **`R050` = 0.05 Ω**. `R_SHUNT_OHMS` in the
      firmware is set to match. Nothing further to check here.
- [ ] **B2.** Find your ESP32-S3 board's **SDA and SCL** pins from its pinout
      diagram. Open `firmware/esp32_s3/src/main.cpp` and set `SDA_PIN` and
      `SCL_PIN` to match.
- [ ] **B3.** Set `STAGE 1`, upload, open the serial monitor at **115200**.
      LED blinks and `alive` appears → toolchain and upload path confirmed.
- [ ] **B4.** Wire the **MPU6050 only**. Set `STAGE 2`, upload.
      You should see `0x68`.
- [ ] **B5.** Set `STAGE 4`, upload. Tilt the board. The three numbers should
      move between about −1 and +1, and `mag` should stay near 1.000.
- [ ] **B6.** Wire the **INA226** with your known resistor as the load.
      Set `STAGE 3`, upload. **The measured current must match the expected
      current within a few percent.**

      > ⚠️ If it does not match, stop here. Every energy number in the whole
      > study depends on this one check. Do not continue until it agrees.

- [ ] **B7.** Add the **MAX30102**. Set `STAGE 2` again — now expect `0x40`,
      `0x57` and `0x68`.
- [ ] **B8.** Set `STAGE 5`, upload. Part ID should read `0x15`.
- [ ] **B9.** Write a lab notebook entry: what you wired, what each stage said,
      anything that went wrong.

---

## Part C — calibration session

The gating limits in the firmware are placeholders. They are almost certainly
wrong for your hand and your board. This part replaces them with real numbers.

- [ ] **C1.** Open `firmware/esp32_s3_q1/src/main.cpp`. Set
      `#define GUIDED_PROTOCOL 0` — you want free running for calibration, not
      the schedule.
- [ ] **C2.** Copy your `SDA_PIN` and `SCL_PIN` values into this file too.
- [ ] **C3.** Upload and open the serial monitor.
- [ ] **C4.** Rest your finger on the MAX30102. **Light pressure.** Pressing
      hard squeezes the blood out and the signal disappears.
- [ ] **C5.** Sit completely still for **two minutes**. Watch the `accel_var`
      column.
- [ ] **C6.** Write down the **largest** `accel_var` value you saw while still.
      Call it *Q* (for quiet).
- [ ] **C7.** Check `hr_window` looks sensible — somewhere around 60–90 while
      resting. Count your own pulse at the wrist for 30 seconds and double it.
      They should be within a few beats of each other.

      > If `hr_window` reads `nan` or jumps wildly, the finger placement is
      > wrong or the LED current needs raising. Tell me what you see.

- [ ] **C8.** Set `ACCEL_VAR_LIMIT` to about **2 × Q**.
- [ ] **C9.** Set `ADAPTIVE_FLOOR` to about **Q ÷ 2**.
- [ ] **C10.** Set `WEIGHT_VAR0` to about **Q**.
- [ ] **C11.** Set `GUIDED_PROTOCOL` back to **1**.
- [ ] **C12.** Notebook entry: the value of *Q*, the four constants you chose,
      and why. Then commit the change.

---

## Part D — the first real capture

About ten minutes of sitting still. Read all the steps before you start.

- [ ] **D1.** Sit down somewhere you will not be interrupted. Arm supported on
      a table.
- [ ] **D2.** Start logging straight to a file:

      ```
      pio device monitor > ../../data/raw/q1_2027-01-15_run1.csv
      ```

      Change the date. Keep the run number.

- [ ] **D3.** Place your finger on the sensor. Wait for the first rows to
      appear before you settle.
- [ ] **D4.** **Follow the banners.** The firmware tells you what to do:

      | Banner | What you do |
      |---|---|
      | `REST` | Hold the hand still |
      | `LIGHT` | Slow finger movement, hand resting |
      | `HEAVY` | Shake, about 2–3 times a second |

      Nine blocks, 64 seconds each. Stay seated throughout — **move only your
      hand, never your whole body.** Your real heart rate must stay roughly
      constant, or the measurement means nothing.

- [ ] **D5.** When `CAPTURE COMPLETE` appears, stop the monitor.
- [ ] **D6.** Open the CSV. Check it has roughly 72 data rows and that the
      `condition` column shows R, L and H.
- [ ] **D7.** Commit the file. **Commit it even if it looks wrong.**
- [ ] **D8.** Notebook entry: how it felt, anything unusual, how hard you shook.

---

## Part E — repeats, then power

- [ ] **E1.** Do Part D again on **two more days**. Three runs total.
      Different days, not three in a row — that is what makes the spread
      meaningful.
- [ ] **E2.** Wire the INA226 in series with the ESP32-S3's supply, with the
      **Blue Pill** reading the INA226.
- [ ] **E3.** Capture one run with the power trace recording alongside.
- [ ] **E4.** Note which INA226 averaging setting you used. Every energy number
      must carry its setting.
- [ ] **E5.** Cross-check the average against the USB power meter. Write down
      both, even if they disagree.

---

## When Part E is done

You will have: three runs across three conditions, four methods measured on
identical data, latency per method, flash and RAM, and an energy trace.

That is a complete result for Question 1. Tell me when you reach it and I will
write the analysis scripts and the figures.

---

## If something goes wrong

Write it in the notebook first, then tell me. Include:

- which step you were on
- what you expected
- what actually appeared on screen

A problem described that way is usually solved in one reply. A problem described
as "it doesn't work" takes five.
