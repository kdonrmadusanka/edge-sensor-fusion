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

**Power baseline — to be filled after running it:**

| State | Board 1 (mA) | Board 2 (mA) | Board 3 (mA) |
|---|---|---|---|
| 1 Idle, radio off | | | |
| 2 Busy, radio off | | | |
| 3 WiFi on, idle | | | |
| 4 WiFi scanning | | | |

Supply voltage shown on meter: &nbsp;
CPU frequency printed by firmware: &nbsp;
INA226 shunt marking: &nbsp;
SDA / SCL pins used: &nbsp;

**Problems:** None yet.

**Next:** Run the baseline on all three boards. Then Part B proper once the
sensors and breadboard arrive.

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
