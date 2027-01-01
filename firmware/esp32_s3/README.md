# ESP32-S3 bring-up firmware

Five stages that prove each piece of hardware works before any measurement is
attempted. Run them in order.

## How to use it

1. Open this folder (`firmware/esp32_s3`) in VS Code with PlatformIO installed.
2. Open `src/main.cpp` and set `#define STAGE` to the stage you want.
3. Upload, then open the serial monitor at **115200** baud.
4. Record the result in [`../../docs/03_lab_notebook.md`](../../docs/03_lab_notebook.md).
5. Move to the next stage.

## The stages

| Stage | Proves | Pass condition |
|---|---|---|
| 1 | Toolchain and upload path | LED blinks, `alive` appears on serial |
| 2 | I2C wiring and addresses | `0x40`, `0x57`, `0x68` all found |
| 3 | **The current monitor itself** | Measured mA within a few percent of V/R |
| 4 | MPU6050 alive | `WHO_AM_I` reads `0x68`; magnitude near 1 g when still |
| 5 | MAX30102 present | Part ID reads `0x15` |

## Before you start

Check these three in `src/main.cpp`:

| Setting | Check |
|---|---|
| `SDA_PIN` / `SCL_PIN` | Against your own board's pinout. S3 boards differ |
| `R_SHUNT_OHMS` | The marking on the INA226's black resistor. Ours reads `R050` = **0.05** |
| `R_LOAD_OHMS` | The resistor you are using as the known load in stage 3 |

## Stage 3 is the one that matters

Stage 3 wires a resistor of **known value** as the load and checks the measured
current against Ohm's law. If it disagrees, stop and find out why.

Every energy figure in this study rests on the current monitor being correct.
Verifying it against a resistor costs ten minutes. Discovering three months of
energy measurements were wrong costs three months.

## Averaging

The firmware sets the INA226 to **128 averages** — the steady-state setting, for
mean current. `INA226_CFG_FAST` (1 average, 140 µs) is defined alongside it for
catching WiFi transmit peaks later.

Numbers taken at different averaging settings are not comparable. Record the
setting next to every measurement.

## No libraries

Every sensor is accessed through raw I2C registers. Nothing here can break
because a library changed version, and the register maps are in the datasheets
if you want to check what the code is doing.
