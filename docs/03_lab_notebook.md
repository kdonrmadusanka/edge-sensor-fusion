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
| `esp32_s3` bring-up | 292,580 | 22,750 |
| `esp32_s3_q1` Question 1 | 290,956 | 25,102 |
| **Difference** | −1,624 | **+2,352** |

Flash = `.flash.text` + `.flash.rodata` + `.flash.appdesc` + `.iram0.*`.
RAM = `.dram0.data` + `.dram0.bss`. Against the default partition table that is
roughly 22 % of the application partition and under 8 % of DRAM.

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
