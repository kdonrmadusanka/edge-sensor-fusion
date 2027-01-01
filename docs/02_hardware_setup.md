# Hardware Setup

## Parts

| Part | Notes |
|---|---|
| ESP32-S3 dev board | Primary device under test |
| STM32F103C8T6 "Blue Pill" | Second device under test, and the measurement controller |
| MPU6050 | Accelerometer + gyroscope, I2C |
| MAX30102 | PPG / pulse oximetry, I2C |
| INA226 | Current/voltage monitor, I2C |
| USB power meter | Independent cross-check |
| Breadboard, jumper wires | |
| ST-Link V2 | Needed to flash the Blue Pill (it has no USB bootloader by default) |

## I2C addresses — no conflicts

| Device | Address |
|---|---|
| INA226 | 0x40 (default, jumper-selectable) |
| MAX30102 | 0x57 |
| MPU6050 | 0x68 (0x69 if AD0 is pulled high) |

All three can share one bus. Scan the bus first and record what is found before
assuming any of them is present.

## Wiring — sensors

Both sensor modules are 3.3 V logic. The MAX30102 breakout usually includes a
regulator and level shifting, but check the board before applying 5 V.

### Pins that must not be used on this module

The boards in use are **ESP32-S3-WROOM-1-N16R8**. Several GPIOs are spoken for:

| Pins | Why to avoid |
|---|---|
| **35, 36, 37** | Wired to the octal PSRAM on R8 modules |
| **0, 45, 46** | Strapping pins, read at boot |
| **19, 20** | USB D- / D+ |
| **43, 44** | UART0, the serial console |

**GPIO 8 (SDA) and GPIO 9 (SCL)** are free on these boards and are what the
firmware uses. Both are brought out on the left-hand header.

**ESP32-S3** — I2C pins differ between S3 boards. Set them explicitly in code
rather than relying on a default:

```c
Wire.begin(SDA_PIN, SCL_PIN);   // e.g. 8 and 9 on many S3 devkits
```

**Blue Pill** — I2C1 is fixed:

| Signal | Pin |
|---|---|
| SCL | PB6 |
| SDA | PB7 |

Pull-ups: most breakout boards already have them. Two or three boards in
parallel on the same bus can over-pull it; if the bus misbehaves, remove the
pull-ups from all but one module.

## Wiring — INA226 current measurement

The INA226 goes **in series on the supply rail of the device being measured**,
not in parallel.

```
supply + ----> IN+   [INA226]   IN- ----> device under test  V+
supply - ---------------------------------> device under test GND
```

Its own logic side connects to the **measurement controller**, not to the device
under test:

| INA226 | Measurement controller |
|---|---|
| VCC | 3.3 V |
| GND | GND (common with the supply ground) |
| SDA | SDA |
| SCL | SCL |

### Why the separation matters

If the ESP32 measures its own supply current, the act of reading the INA226 and
formatting the result changes the current being read. The measurement is then
entangled with the thing measured. Using the Blue Pill as the instrument gives a
clean separation, and gives the board already owned a real job.

For Question 2, where the Blue Pill is itself a device under test, the roles
swap and the ESP32-S3 becomes the instrument.

### Calibration and its limits

The INA226 is a **16-bit converter with programmable hardware averaging** of up
to 1024 samples. This is a genuinely better instrument than the INA219 and it
changes what can be claimed.

**The board in use is marked `R050` — a 0.05 Ω shunt.** The marking is on the
small black resistor next to the screw terminals.

| Marking | Value | Resolution | Ceiling |
|---|---|---|---|
| **R050** | **0.05 Ω** | **~50 µA** | **~1.64 A** |
| R100 | 0.1 Ω | ~25 µA | ~819 mA |
| R002 | 0.002 Ω | ~1.25 mA | ~41 A |

The INA226's shunt-voltage LSB is 2.5 µV and its range is ±81.92 mV, so halving
the shunt halves the resolution and doubles the ceiling. With 0.05 Ω that gives
**about 50 µA per bit and a ceiling near 1.64 A**.

That is comfortably sufficient. ESP32-S3 draw sits in roughly the 10–250 mA
band, so 50 µA is about 0.02 % of a typical reading, and the headroom means
even a transmit burst cannot clip.

A smaller shunt also drops less voltage across itself — 12.5 mV at 250 mA
rather than 25 mV — so it disturbs the device under test slightly less. The one
thing it costs is resolution at the very bottom of the range, which matters
only for sleep currents, noted below.

**Second, use two averaging settings, not one.** The averaging register is the
feature the INA219 lacks, and it is the reason this study can report energy
figures at all:

| Purpose | Averaging | Why |
|---|---|---|
| Steady-state current | 64 or 128 samples | Smooths the ESP32's constant jitter into a stable mean |
| Transmit peaks and per-step energy | 1 sample, 140 µs conversion | Fast enough to catch short WiFi bursts |

Record which setting produced every number you report. A mean taken at 128
averages and a peak taken at 1 average are not comparable and must not be mixed
in the same table.

One consequence still to record honestly:

- **Deep-sleep currents are below the resolution floor.** At 50 µA per bit, a
  20 µA sleep current does not register at all. Deep-sleep figures will be taken
  from the datasheet and labelled as such, or omitted. They will not be
  presented as measurements.

### Measured resolution of the USB power meter

Established 2 January 2027 across all three boards. The ANENG P01 only ever
displays these values:

```
0.000   0.057   0.086   0.115
```

The gaps are 0.029 and 0.029. The readings are **multiples of roughly 29 mA**,
and the display dithers between adjacent codes when the true current falls
between them.

So the three decimal places are false precision. **The instrument's real
resolution is about 29 mA**, not 1 mA.

Reading the dithering as a midpoint gives:

| State | Displayed | Best estimate |
|---|---|---|
| 1 Idle, radio off | 0 to 0.057 | ~30 mA, uncertain by ±30 |
| 2 Busy, radio off | 0.057 to 0.086 | ~70 mA, uncertain by ±15 |
| 3 WiFi on, idle | 0 to 0.057 | ~30 mA, uncertain by ±30 |
| 4 WiFi scanning | 0.086 to 0.115 | ~100 mA, uncertain by ±15 |

Every one of those is physically plausible for this devkit, which is the reason
to trust the interpretation.

**The consequence for the study.** Board 1 read a steady 0.057 in the busy
state while boards 2 and 3 dithered between 0.057 and 0.086. That hints board 1
draws slightly less, but the hint is far smaller than the ±15 mA uncertainty.

**The three boards cannot be told apart with this instrument.** Part-to-part
variation, which the experiment plan promises to measure, requires the INA226.

| Instrument | Resolution |
|---|---|
| ANENG P01 USB meter | ~29 mA |
| INA226, 0.05 ohm shunt | ~0.05 mA |

A factor of about 580, measured rather than quoted.

*An earlier version of this section concluded the meter had a 50 mA floor. That
was wrong: 0.057 is simply the second quantisation code, not a threshold. The
pattern only became visible once all three boards had been run.*

The USB power meter remains the independent cross-check. Put both on the same
load before trusting either, and report any disagreement rather than resolving
it silently.

## First bring-up order

Do these one at a time. Do not wire everything at once.

1. Blink an LED on the ESP32-S3. Confirms toolchain and upload path.
2. I2C bus scan. Confirms wiring and addresses.
3. MPU6050 raw reads, printed. Confirms one sensor.
4. MAX30102 raw reads, printed. Confirms the second sensor.
5. INA226 reading a known load — a plain resistor of known value. Confirms the
   instrument against Ohm's law before trusting it on anything interesting.
6. INA226 and USB power meter on the same load, compared.

Step 5 is the one people skip and then regret.

## Flashing the Blue Pill

The ST-Link V2 connects to the four-pin SWD header on the short edge:

| ST-Link | Blue Pill |
|---|---|
| SWCLK | SWCLK (DCLK) |
| SWDIO | SWDIO (DIO) |
| GND | GND |
| 3.3V | 3.3V |

Both yellow BOOT jumpers stay in the 0 position for normal SWD flashing.
