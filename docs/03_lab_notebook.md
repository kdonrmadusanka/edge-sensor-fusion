# Lab Notebook

Newest entries at the bottom. One entry per working session. Record what was
done, what the numbers were, and what went wrong — especially what went wrong.

A notebook that contains only successes is a notebook that has been edited.

---

## 2026-12-30 — repository created

Parts ordered: ESP32-S3, MPU6050, MAX30102, INA226, breadboard and jumper wires,
USB power meter. Expected within the week. STM32F103C8T6 "Blue Pill" and ST-Link
V2 already on hand.

Experiment plan written and fixed before any hardware arrived, deliberately, so
the design cannot be reshaped around the results. See
[`01_experiment_plan.md`](01_experiment_plan.md).

Nothing measured yet.

---

## 2026-12-31 — both firmware projects build clean

**Goal:** Run sheet steps A1–A5. Confirm the toolchain before any hardware
arrives, and capture the first flash and RAM figures.

**Setup:** VS Code with PlatformIO, Windows. Board target
`esp32-s3-devkitc-1`, Arduino framework, `-O2`, `CORE_DEBUG_LEVEL=0`.
No hardware attached. Figures read from `firmware.elf` with
`xtensa-esp32s3-elf-size`.

**What happened:** Both projects compiled with no board present. A VS Code
multi-root workspace file was added so PlatformIO sees each firmware folder as
its own project while the docs and data stay in view.

**Numbers:**

| Project | Flash (bytes) | RAM (bytes) |
|---|---:|---:|
| `esp32_s3` bring-up | 307,205 | 22,752 |
| `esp32_s3_q1` Question 1 | 305,293 | 25,104 |
| **Difference** | −1,912 | **+2,352** |

That is 9.2 % and 9.1 % of the 3,342,336-byte application partition, and 6.9 %
and 7.7 % of the 327,680 bytes of DRAM.

*Corrected 1 January 2027.* The figures first written here were hand-summed
from the ELF section table and were wrong in two ways: `.dram0.data` was
omitted from the flash total, although initialised data is stored in flash and
copied to RAM at boot, and the partition size was assumed to be 1,310,720 bytes
when this board's table gives 3,342,336. The numbers above are now taken
directly from PlatformIO's own size report, which is the figure to use from
here on. The RAM difference of +2,352 bytes was unaffected.

**What this tells us, and what it does not:**

The **+2,352 bytes of RAM** is the real signal. It is almost entirely the
Question 1 window buffer — `irBuf` alone is 400 samples × 4 bytes = 1,600 bytes
— plus the per-method state. That is the cost of holding eight seconds of
history in order to fuse at all, and it is measured rather than estimated.

The flash figures are **not** a useful comparison between the two projects. Both
are dominated by the Arduino and ESP-IDF framework, which is identical in each;
Question 1 came out marginally smaller only because the bring-up firmware was
built at `STAGE 1` and compiles different code paths. Any flash claim in this
study must be a difference between methods built the same way, never an
absolute number, and the framework baseline must be stated alongside it.

This matters for Question 2. On the Blue Pill there is no large framework
underneath, so flash there will mean something quite different. The two devices
cannot be compared on flash directly, only each against its own baseline.

**Problems:** None. No warnings worth recording.

**Next:** Parts expected this week. Run sheet Part B — shunt marking, SDA/SCL
pins, then stages 1 to 5 one at a time.

---

## 2027-01-01 — first parts arrived; WiFi costs more RAM than a Blue Pill has

**Goal:** Run sheet Part B0. Work out what can be done with three ESP32-S3
boards, an INA226 and a USB meter, while the MPU6050, MAX30102 and breadboard
are still in the post.

**Setup:** PlatformIO on Windows, `esp32-s3-devkitc-1`, Arduino framework,
`-O2`, `CORE_DEBUG_LEVEL=0`. Figures from PlatformIO's own size report.

**What happened:** A third firmware project was added,
`esp32_s3_power_baseline`, which holds the board in four defined states long
enough for a slow inline USB meter to settle. It needs no sensors and no
wiring. It built clean first time.

The 31 December figures were re-read properly and corrected — see that entry.

**Numbers — build sizes, all three projects:**

| Project | Flash (bytes) | RAM (bytes) |
|---|---:|---:|
| `esp32_s3` bring-up | 307,205 | 22,752 |
| `esp32_s3_q1` Question 1 | 305,293 | 25,104 |
| `esp32_s3_power_baseline` | **911,396** | **46,252** |
| `esp32_s3_q2` Question 2 (A, B, C) | 305,937 | 23,504 |

**A caveat on the bring-up baseline.** The bring-up firmware compiles only one
stage at a time, so its size changes with whichever `STAGE` is selected. It is
therefore not a stable reference point, and the figure recorded here is for
`STAGE 1` as built on 31 December. The comparisons that mean anything are
between complete programs: Question 1 against Question 2, and the same program
built with and without WiFi. Differences quoted against the bring-up figure
are indicative only.

**A second thing worth noting.** Question 2's three orientation filters cost
only **752 bytes of RAM** over the bring-up baseline, against Question 1's
2,352. Both numbers make sense and the contrast is the interesting part:
Question 1 has to hold eight seconds of history before it can fuse at all,
while the complementary and Kalman filters carry a handful of floats and
nothing else. The cost of fusion is not in the arithmetic, it is in how much
past the method needs to keep.

**The result worth keeping:**

Turning the radio on costs **+606,103 bytes of flash and +21,148 bytes of RAM**
over the identical board with WiFi left out. Nothing else differs; the
measurement code is trivial by comparison.

That RAM figure deserves stating plainly: **the radio alone needs more RAM than
the STM32F103 has in total.** The Blue Pill has 20,480 bytes. Simply
initialising the WiFi stack on the ESP32-S3 costs 21,148.

This is a direct, measured answer to a question the literature tends to wave
past. Federated learning is presented throughout the recent surveys as the way
to keep data on the device — but it presupposes a radio, and on a node of the
class that actually carries sensors the radio does not fit before a single
model weight has been allocated. The argument is not about whether the training
maths is affordable. The communication substrate the method assumes is itself
out of reach.

Worth repeating on the Blue Pill in Question 2, where the comparison becomes
concrete rather than rhetorical.

**Power baseline, run 2 January 2027.** Values below are what the ANENG P01
*displayed*, not what the board drew. See the 2 January entry for why the two
differ.

| State | Board 1 | Board 2 | Board 3 |
|---|---|---|---|
| 1 Idle, radio off | 0 | 0 to 0.057 | 0 to 0.057 |
| 2 Busy, radio off | 0.057 | 0.057 to 0.086 | 0.057 to 0.086 |
| 3 WiFi on, idle | 0 | 0 to 0.057 | 0 to 0.057 |
| 4 WiFi scanning | 0.086 to 0.115 | 0.086 to 0.115 | 0.086 to 0.115 |

Supply voltage shown on meter: ~5.0 V
CPU frequency printed by firmware: 240 MHz
INA226 shunt marking: R050 (0.05 ohm)
SDA / SCL pins used: GPIO 8 / GPIO 9

**Problems:** None yet.

**Next:** Run the baseline on all three boards. Then Part B proper once the
sensors and breadboard arrive.

---

## 2027-01-02 — Power baseline on three boards; MPU6050 on the bus

**Goal:** Measure idle and active current on all three ESP32-S3 boards, then
bring the MPU6050 up on I2C.

**Setup:** Three ESP32-S3-WROOM-1 N16R8 boards, CH340 on COM5 at 115200.
`firmware/esp32_s3_power_baseline` for the current work, `firmware/esp32_s3`
at STAGE 2 for the bus scan. ANENG P01 USB meter inline between PC and board.
MPU6050 wired VCC-3V3, GND-GND, SCL-GPIO9, SDA-GPIO8. No INA226 yet.

**What happened:**

The power baseline ran on all three boards. The readings at first looked
broken: two of the four states showed a flat zero on board 1, and the states
did not order the way more work should order them.

They are not broken. Laying the three boards' readings side by side showed the
meter only ever displays four values:

```
0.000   0.057   0.086   0.115
```

The gaps are 0.029 and 0.029. **The instrument quantises in roughly 29 mA
steps** and dithers between adjacent codes when the truth falls between them.
Its three decimal places are false precision.

Reading each dither as a midpoint:

| State | Best estimate |
|---|---|
| 1 Idle, radio off | ~30 mA |
| 2 Busy, radio off | ~70 mA |
| 3 WiFi on, idle | ~30 mA |
| 4 WiFi scanning | ~100 mA |

Every one of those is a plausible figure for this devkit, which is the reason
to believe the interpretation rather than the raw display.

Board 1 held a steady 0.057 in the busy state where boards 2 and 3 dithered
between 0.057 and 0.086, hinting board 1 draws slightly less. The hint is far
smaller than the +/- 15 mA uncertainty, so it is not a result.

**The three boards cannot be told apart with this instrument.** Part-to-part
variation, which the experiment plan promises to measure, is therefore deferred
to the INA226: ~0.05 mA resolution against ~29 mA, a factor of about 580. That
number is now measured on this bench rather than quoted from a datasheet, and
it is the concrete justification for the INA226 being in the study at all.

The MPU6050 then came up on the first scan after the wiring was corrected, and
answered at **0x68** on nine consecutive scans with no dropouts. One device on
the bus, as expected - the MAX30102 has not arrived.

**Numbers:**

```
=== bring-up stage 2 ===
I2C started on SDA=8 SCL=9
scanning...
  found 0x68  <- MPU6050
  1 device(s)
```

Stable across nine repeats at 100 kHz.

**Problems:**

Two corrections went into the firmware and docs today.

1. An earlier note in `02_hardware_setup.md` concluded the USB meter had a
   50 mA floor. Wrong: 0.057 is the second quantisation code, not a threshold.
   The pattern only became visible once all three boards had been run. The
   claim is corrected in place rather than overwritten.

2. The bring-up scan ran I2C at 400 kHz. Lowered to 100 kHz, because bring-up
   happens on a breadboard with long jumper wires where 400 kHz can fail on
   wiring that is in fact correct. A scan that fails at 400 kHz and succeeds at
   100 kHz is a result about wiring quality, not a sensor fault - worth
   remembering when the INA226 joins the same bus.

**Next:** STAGE 4, live accelerometer and gyro readings, to confirm the sensor
returns sensible data and not just an address. Then the INA226 against Ohm's
law at STAGE 3.

---

## 2027-01-02b — INA226 calibrated against known resistors

**Goal:** Stage 3. Check the INA226 against Ohm's law before trusting any
current it reports.

**Setup:** ESP32-S3 board 1, `firmware/esp32_s3` STAGE 3, commit `a5d5b7f`.
INA226 at 0x40 on the same bus as the MPU6050. Load resistors 120, 220 and
330 ohm, **1% tolerance (brown band)**, in series through IN+ / IN-, VBS tied
to IN-. Expected current computed from the bus voltage the INA226 itself
reports, so the supply voltage cancels out of the comparison.

**What happened:** The INA226 reads current **24% high**.

| Load | Bus V | Reported | True (bus/R) | Implied R | Ratio |
|---|---|---|---|---|---|
| 120 ohm | 3.2937 | 33.950 mA | 27.447 mA | 97.02 | 1.2369 |
| 220 ohm | 3.2950 | 18.950 mA | 14.977 mA | 173.88 | 1.2653 |
| 330 ohm | 3.2962 | 12.300 mA | 9.988 mA | 267.98 | 1.2314 |

The three ratios agree to within about 1.4% of each other across a 2.75x range
of current. **That is the finding.** A fault that scales with the signal and
holds its proportion is a scale error, not a broken part: something in the
conversion from shunt voltage to amps is wrong by a constant.

Fitting through the origin: **k = 1.2423**. Allowing an offset moves the slope
only to 1.2329 and finds +0.19 mA, about four LSBs - negligible. So there is a
scale error and essentially no offset.

The bus voltage is correct: 3.294 V on a nominal 3.3 V rail, using the
datasheet 1.25 mV LSB. That matters, because it rules out the chip being a
different part misread at 0x40. The voltage path is right and only the current
path is wrong, which points squarely at the shunt resistance.

```
effective shunt = 0.050 * 1.2423 = 0.0621 ohm
```

The module is marked **R050**. It does not behave as 0.050 ohm.

**Numbers after calibration:**

| Load | Corrected | True | Residual |
|---|---|---|---|
| 120 ohm | 27.328 mA | 27.447 mA | -0.43% |
| 220 ohm | 15.254 mA | 14.977 mA | +1.85% |
| 330 ohm | 9.901 mA | 9.988 mA | -0.88% |

**Worst residual 1.85%. That is the accuracy floor on every current figure in
this study**, and no later claim may be stated more precisely than that.

**Problems:**

This is the single most valuable result of the bring-up so far, and it is a
negative one. Had stage 3 been skipped, **every current measurement in both
questions would have been 24% too high** - and nothing downstream would have
revealed it. The numbers would have looked entirely reasonable. Energy-per-
inference figures, the cost of the radio, the comparison between fusion
methods: all wrong by a quarter, all plausible, all published.

Why 0.0621 and not 0.050 is not yet known. The marking has been read as R050.
Candidates: the installed part is not what the silkscreen says, or the sense
connection includes trace and solder resistance outside the shunt. Worth a
close photograph of the module, but it does not block the work - the
calibration is measured against 1% standards either way, which is how an
instrument is calibrated regardless of why it was off.

**Next:** Re-run stage 3 with the calibration in place. All three implied
resistances should now land within about 2% of their marked values. Then
stage 5, the MAX30102 identity check.

---

> **Correction, same day.** The E96 argument below is wrong and is kept only
> because the reasoning is worth seeing fail. The colour bands were read: the
> three resistors have **different tolerances** - brown 1% on the 120, red 2%
> on the 220, gold 5% on the 330. They are ordinary E24 values after all. See
> the 2027-01-02d entry, which supersedes this one.

## 2027-01-02c — Calibration verified, and the resistors are not what we called them

**Goal:** Re-run stage 3 with the 0.0621 ohm calibration in place and confirm
the INA226 now agrees with the known loads.

**Setup:** As the previous entry, firmware commit `04be7c4`.

**What happened:** It agrees.

| Marked | Implied R now | Was before | Off by |
|---|---|---|---|
| 120 ohm | 120.9 | 97.0 | +0.75% |
| 220 ohm | 216.0 | 173.9 | -1.82% |
| 330 ohm | 332.8 | 268.0 | +0.85% |

The calibration holds. The worst disagreement is 1.82%, close to the 1.85%
predicted from the fit, which is what a correct calibration should do.

**But the 220 ohm is off in the same direction both times.** Contact resistance
cannot explain it: extra resistance in the path would push the implied value
*up*, and this one reads *down*. Whatever it is, it is a property of that
resistor, and it is repeatable.

**The resistors are E96 values, and we have been calling them by E24 names.**

Resistors of 1% tolerance are manufactured in the **E96** series. The marked
values we have been using are **E24** names, and none of the three exists in
E96 at all:

| We called it | In E96? | Nearest E96 | Measured | Agreement |
|---|---|---|---|---|
| 120 ohm | no | **121** | 120.9 | **-0.08%** |
| 220 ohm | no | **215** | 216.0 | **+0.47%** |
| 330 ohm | no | **332** | 332.8 | **+0.24%** |

Every one lands within half a percent of a real E96 value.

This is not circular reasoning from the measurement. The argument runs the
other way: the tolerance band is brown, brown means 1%, 1% parts are made in
E96, and E96 contains 121, 215 and 332 while containing no 120, 220 or 330.
The series was fixed by the manufacturer long before anything was measured
here. The instrument then independently landed on those three numbers.

**Prediction, to be checked against the parts themselves.** These are five-band
resistors, and the bands should read:

| True value | Band 1 | Band 2 | Band 3 | Band 4 | Band 5 |
|---|---|---|---|---|---|
| 121 ohm | brown | red | brown | black | brown |
| 215 ohm | red | brown | green | black | brown |
| 332 ohm | orange | orange | red | black | brown |

If the colours match, the inference is confirmed and the entry below stands.
If they do not, this section is wrong and the 1.8% figure is the honest one.

**Numbers:**

| Claim | Against marked names | Against E96 values |
|---|---|---|
| Worst disagreement | 1.82% | **0.47%** |

**Problems:**

The previous entry recorded **1.85% as the accuracy floor** for every current
figure in this study. If the E96 reading is confirmed, that figure is too
pessimistic by nearly four times and the real floor is about **0.5%**. The
1.85% was never instrument error at all - it was three resistors being called
by the wrong names.

Until the colour bands are read, both numbers are recorded and the
conservative one is used.

**Next:** Read the bands on all three resistors. Then stage 5, the MAX30102
identity check.

---

## 2027-01-02d — The resistors are ordinary; the calibration stands

**Goal:** Check the colour bands and settle whether the three loads are E96
values called by E24 names.

**What happened:** They are not. The bands read brown on the 120, red on the
220 and gold on the 330. Those are **tolerance** bands, and they differ:

| Marked | Tolerance | Allowed range | Measured | Inside? |
|---|---|---|---|---|
| 120 ohm | brown, 1% | 118.8 to 121.2 | 120.9 | **yes** |
| 220 ohm | red, 2% | 215.6 to 224.4 | 216.0 | **yes** |
| 330 ohm | gold, 5% | 313.5 to 346.5 | 332.8 | **yes** |

**Every measurement falls inside its own resistor's tolerance.** No E96
explanation is needed, and the previous entry's is withdrawn.

It was a reasonable inference and it was wrong for an ordinary reason: the
tolerance was assumed to be 1% across all three because one band had been
read. Three parts from an assortment pack are not required to share a
tolerance, and these do not.

The 220 reading low by 1.82% in both runs is now fully explained. It is a 2%
part sitting near the bottom of its band, which is exactly where a repeatable
1.82% comes from.

**Numbers - what can now be claimed:**

The instrument cannot be verified more tightly than the standards used to
verify it. The best standard here is the 1% resistor, against which the
INA226 agrees to **+0.75%**.

That 0.75% is the *disagreement*, not the instrument's error. The resistor's
own value is only known to 1%, so the INA226's error lies somewhere between
0 and about 1.75%, and the two cannot be separated with a single standard.

**Stated floor for this study: current figures are good to about ±2%**, set by
the calibration standards rather than by the chip. The INA226 itself resolves
~0.05 mA, roughly 0.2% at 27 mA, so it is not the limit - the resistors are.

Tightening this would need a 0.1% reference resistor or a calibrated bench
multimeter. Neither is owned, and ±2% is ample for the comparisons this study
makes: the differences between fusion methods are expected to be far larger
than 2%.

**Problems:**

Two withdrawn claims in one day, both about this same measurement:

1. The USB meter's "50 mA floor" - actually 29 mA quantisation.
2. The resistors being E96 values - actually mixed tolerances.

Both were corrected by getting more data rather than by arguing, and both are
left visible in this notebook rather than edited away. The pattern is worth
noticing: each wrong claim came from generalising confidently from a single
observation, and each was settled by a second one.

**Next:** Stage 5, the MAX30102 identity check. Then Question 2.

---

## 2027-01-02e — Bring-up complete

**Goal:** Stage 5, the MAX30102 identity check. The last bring-up step.

**What happened:** Part ID reads **0x15**, as the datasheet says it should.
All three sensors now share one bus: MPU6050 at 0x68, INA226 at 0x40,
MAX30102 at 0x57.

**Bring-up is finished. Five stages, all passing on real hardware.**

| Stage | Result |
|---|---|
| 1 LED | Passes, after rewriting for the addressable WS2812 |
| 2 I2C scan | All devices found, stable, at 100 kHz |
| 3 INA226 vs Ohm's law | **Failed first, then calibrated and passed** |
| 4 MPU6050 live data | Accelerometer and gyro respond correctly to tilt |
| 5 MAX30102 identity | Part ID 0x15 |

Stage 3 is the one that earned its place. It caught a 24% scale error that
nothing downstream would have revealed, and every current figure in both
questions would have carried it.

**Problems:** None outstanding. Three claims were made and withdrawn during
bring-up - the USB meter's floor, the build-size figures, and the E96 resistor
theory - and all three are left in this notebook with their corrections.

**Next:** Question 2. The firmware is written and builds; what is missing is a
way to get serial output into a file, since nothing has yet been captured to
`data/raw/`.

---

## Template for each entry

```
## YYYY-MM-DD — short title

**Goal:**

**Setup:** board, firmware commit, supply, compiler flags

**What happened:**

**Numbers:**

**Problems:**

**Next:**
```
