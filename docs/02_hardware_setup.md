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

**First, check which shunt your board has.** Look at the small black resistor
next to the screw terminals:

| Marking | Value | Verdict |
|---|---|---|
| **R100** | 0.1 Ω | **What you want.** ~819 mA range, ~25 µA resolution |
| R002 | 0.002 Ω | For 40 A loads. ~1.25 mA resolution — far too coarse here |

With the 0.1 Ω shunt the shunt-voltage LSB is 2.5 µV, giving a **current
resolution of about 25 µA and a ceiling of about 819 mA**. ESP32-S3 draw sits in
roughly the 10–250 mA band, so that covers the whole range of interest with
resolution to spare.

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

- **Deep-sleep currents sit near the resolution floor.** At roughly 25 µA per
  bit, a 20 µA sleep current is about one bit. Any deep-sleep figure will be
  reported as an upper bound, or taken from the datasheet and labelled as such,
  not presented as a measurement.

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
