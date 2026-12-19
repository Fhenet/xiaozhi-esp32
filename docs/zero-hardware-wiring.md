# ZERO ESP32-S3 — hardware wiring

This document records the current proposed wiring for the ZERO board. It is a wiring reference, not proof of a successful hardware test or firmware build.

## Main modules

| Module / signal | ESP32-S3 / supply |
|---|---|
| INMP441 VDD | 3V3 |
| INMP441 GND | Common GND |
| INMP441 SCK | GPIO42 |
| INMP441 WS | GPIO40 |
| INMP441 SD | GPIO41 |
| INMP441 L/R | GND (left channel) |
| MAX98357A VIN | 5V |
| MAX98357A GND | Common GND |
| MAX98357A BCLK | GPIO47 |
| MAX98357A LRC | GPIO18 |
| MAX98357A DIN | GPIO21 |
| MAX98357A SD/EN | 3V3 (enabled) |
| KY-040 + | 3V3 |
| KY-040 GND | Common GND |
| KY-040 CLK | GPIO4 |
| KY-040 DT | GPIO5 |
| KY-040 SW | GPIO7 (switch signal; firmware use not yet integrated) |
| PL9823 DIN | GPIO6 |
| PL9823 GND | Common GND |
| PL9823 VCC | **Do not connect until the exact LED/module voltage specification is confirmed.** |
| External momentary pushbutton, leg 1 | GPIO14 |
| External momentary pushbutton, leg 2 | Common GND |
| ST7789 MOSI | GPIO11 |
| ST7789 SCLK | GPIO12 |
| ST7789 DC | GPIO9 |
| ST7789 RST | GPIO8 |
| ST7789 CS | Not exposed on the 7-pin display module |
| ST7789 backlight | 3V3 (as currently wired) |

## Shared power distribution

- All module grounds must be connected together (common GND).
- It is acceptable to distribute one GND point to several GND wires using a suitable terminal block, lever connector, or properly soldered and insulated splice.
- A separate 3V3 distribution point can feed multiple 3.3V-compatible modules, provided the total current stays within the ESP32-S3 board regulator's capacity.
- Keep 3V3 and 5V rails separate. Never connect them together.
- The MAX98357A is supplied from 5V in this wiring plan; its SD/EN input is held at 3V3.
- Verify the PL9823's exact pinout and supply-voltage requirement before connecting VCC. Do not assume all four-pin RGB LEDs use the same pinout or voltage.

## Intended controls

- KY-040 rotation adjusts speaker volume only; it must not change Xiaozhi's screen expressions.
- The external two-leg momentary pushbutton is intended to toggle listening: one press starts listening and a second press ends it. GPIO14 is reserved for it in `config.h`; the button event handler still needs to be implemented and tested.
- BOOT remains the board's boot/programming button and is not replaced physically.

## Firmware status and cautions

- The microphone and speaker I2S pins are declared in `config.h`; actual audio operation still requires hardware testing.
- GPIO14 is reserved for the external button, but reserving the pin does not by itself activate the button in firmware.
- The KY-040 A/B pins are used by the rotary encoder implementation; SW is documented on GPIO7 but its click behavior is not yet wired into the board code.
- The PL9823 data pin is GPIO6. Its driver timing, color order, and power requirements must be validated with the actual LED.
