# Power baseline — ESP32-S3

First real power numbers, with **no sensors and no wiring**. The USB power
meter goes between the computer and the board; the firmware holds the board in
four defined states so the meter has time to settle.

## How to run it

1. Plug the USB meter between your computer and the ESP32-S3.
2. Upload this firmware, open the serial monitor at 115200.
3. For each state: wait for `settled - read the meter now`, then write down the
   current in mA.

About two minutes in total.

## The four states

| | State | What the board is doing |
|---|---|---|
| 1 | Idle, radio off | CPU waiting in `delay()` |
| 2 | Busy, radio off | CPU in a tight floating-point loop |
| 3 | WiFi on, idle | Radio up, nothing being sent |
| 4 | WiFi scanning | Radio actually transmitting |

State 1 is your floor. State 2 shows what computation costs. States 3 and 4
show what the radio costs — and the gap between them is the argument for doing
fusion on the device instead of sending raw data away.

## What this measures, honestly

**It is a board-level figure.** The whole devkit — regulator, USB-serial chip,
power LED — not the ESP32-S3 on its own. Quote it that way.

**It is not a substitute for the INA226.** A USB meter updates about once a
second and resolves around 10 mA. It cannot see a WiFi transmit burst and it
cannot measure energy per fusion step.

So why bother? Because when the INA226 is wired up, these four numbers are what
you check it against. An instrument nobody cross-checked is an instrument
nobody should trust.

## Record in the notebook

The four currents, the supply voltage the meter shows, the CPU frequency the
firmware prints, which of the three boards you used, and the firmware commit.
