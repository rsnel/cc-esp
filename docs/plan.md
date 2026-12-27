# Plan

What we are going to build, what still has to be decided, and in which order.
The measurement principle itself is in [measurement.md](measurement.md).

## Goal

Count the charge (Ah, with sign) that flows through one tap from the LiFePO4
battery bank, without losing any of it across reboots, WiFi trouble or OTA
updates, and hand a running total to the SoC estimator over MQTT.

* **Battery:** 16s LiFePO4, 10 batteries in parallel, roughly 40–58 V. Three
  SMA Sunny Island 6.0 inverters, a JK-BMS on their CAN bus.
* **What is counted:** only the tap's current. Energy is not needed.
* **Consumer:** the `batsoc` SoC estimator (PHP, MariaDB on Debian), which
  already uses the Sunny Islands' own Ah figures. Also Home Assistant, for
  viewing.

## The system in one picture

```
battery + ──┬──[fuse]────────────────────────── tap load (+)
            │
            └──[fuse]──[DC-DC 60 V → 5 V]── 5 V for the electronics
                              │ −
battery − ────────[shunt]─────┴──────────────── tap load (−) = 0 V
                   │   │      │
                IIN+   IIN−   GND
                 ┌──────────┐ EOUT/EDIR ┌─────────┐
                 │ CS5460A  ├──────────►│ ESP8266 │ ── WiFi ── MQTT
                 └────┬─────┘  SPI      └─────────┘
```

* **0 V of the electronics is the load side of the shunt** (Rik, 2026-12-27), so
  the loads and the electronics share their ground. IIN− goes to 0 V and IIN+ to
  the battery side, which is then at most 50 mV *below* 0 V while discharging
  (the chip allows 250 mV). The sign is reversed by that: `cal reverse` in the
  firmware makes discharge positive again.
* **Exactly one connection to 0 V:** the electronics, the DC-DC converter's minus
  and everything else grounded go to the load side. Anything that also touches
  battery minus bypasses the shunt.

* **Fuses in the plus leads only, at the battery.** A blown fuse in the minus
  lead would let the load pull that lead, and with it the ground of the
  electronics (and a PC on USB), up to about 50 V.
* **The meter's own consumption is counted too:** the converter's minus is on the
  load side of the shunt.

* Low-side shunt in the tap's own minus lead, with the CS5460A's ground on the
  load side of it, so nothing in the measurement floats at 50–58 V.
* The voltage channel gets a fixed voltage (method 1: VIN shorted to GND and a
  constant written into the DC offset register), so the energy register is
  proportional to the true average current, with sign.
* Pulses in mechanical counter mode are counted in an interrupt: 128 ms wide, on
  EOUT for positive and on EDIR for negative energy, at most 7.8 per second.
* One DC-DC converter from the battery powers everything.

## Board and pinout

Decided on 2026-12-26: an old **NodeMCU v3 (ESP8266)** and the **same CS5460A
breakout** as in the Fa(hr)rad, on one full-size breadboard. Layout:
[breadboard.svg](breadboard.svg), see [hardware.md](hardware.md).

| CS5460A | NodeMCU | GPIO | why |
|---|---|---|---|
| SLK (SCLK) | D5 | 14 | hardware SPI |
| SDO | D6 | 12 | hardware SPI |
| SDI | D7 | 13 | hardware SPI |
| CS | D0 | 16 | high at boot, so the chip stays deselected |
| EUT (EOUT) | D2 | 4 | interrupt, no boot function |
| EIR (EDIR) | D1 | 5 | no boot function |

D3, D4 and D8 stay free: their level at power-up selects the boot mode.

Counting in an interrupt: the ESP8266 has no hardware pulse counter, and WiFi or a
flash write can delay an interrupt. In mechanical counter mode the pulses last
128 ms and each direction has its own pin, so neither gets lost (in normal mode
they were 31 µs). The energy register, read every second, is the cross-check.
Pulses during a reboot are lost (an ESP32's counter
would lose them too).

## Decisions still open

These need Rik's answers before the hardware design is fixed:

1. **Decided (2026-12-27): shunt 75 mV at 250 A (0.3 mΩ), gain 50** (±50 mV, so
   up to 166 A). Rik: the tap only goes above 160 A in a short circuit, which is
   the fuse's job; the counter then clips for a moment. Series resistors in
   both sense leads limit the current into the chip in that case. For scale:
   1 µV of offset is 3.3 mA, or 0.08 Ah per day.
   Still open: the kind of load, the fuse, and whether current can flow back
   into the battery through the tap (the counter handles both directions).
2. **Where the tap sits relative to the JK-BMS current sensor.** Downstream,
   the BMS sees the current too, but its SoC is unusable anyway.
3. **Method 1 works** (2026-12-27, see the results in
   [hardware.md](hardware.md)).
4. **MQTT topic names and payload** for the estimator: built as proposed below,
   easy to change.
5. **Where the device is mounted** and how it gets WiFi there.

## Proposed MQTT interface

Topic base `cc-esp` (or a name Rik prefers):

| Topic | Payload | Notes |
|---|---|---|
| `cc-esp/ah_total` | float, Ah, 4 decimals | running total with sign (discharge positive), retained |
| `cc-esp/current` | float, A | average over the last period |
| `cc-esp/boot` | integer | boot counter from flash; changes on every restart |
| `cc-esp/status` | `online` / `offline` | MQTT last will |
| `cc-esp/console/...` | text | remote console, as in the Fa(hr)rad |

* Publish every few seconds and whenever the total has changed by a set amount.
* The total is stored in flash (at most once a minute) and in RTC memory, see
  [firmware.md](firmware.md).
* The estimator works with differences between messages. If the total goes
  down while `boot` changed, it takes the new value as a fresh start. A lost
  message loses nothing.
* Home Assistant: MQTT discovery, `state_class: total` (current can flow both
  ways) and a current sensor.

## Hardware design deliverables

Made the same way as in the Fa(hr)rad repository, as generated drawings in the
repository:

* `docs/schematic.svg`: schematic, drawn with schemdraw
  (`scripts/schematic.py`).
* `docs/breadboard.svg`: breadboard layout, hole by hole
  (`scripts/breadboard.py`). The script holds a netlist of what the schematic
  connects and **checks that the breadboard wiring forms exactly those nets**,
  and that no hole is used twice. It fails otherwise. Starting point:
  `scripts/breadboard_dumpload.py` in rsnel/faradfahrrad.
* `docs/bom.md`: parts list with quantities, example part numbers, and the
  breadboard and wiring.
* `docs/hardware.md`: pinout, wiring, the fuses and grounding, and how to
  calibrate.

Everything except the shunt, the fuses and the DC-DC converter goes on one
full-size breadboard.

## Firmware

Written, see [firmware.md](firmware.md).

## Order of work

1. **Build the test setup** ([hardware.md](hardware.md)) and run the test
   program (`src/cstest.cpp`): SPI, method 1, EOUT/EDIR. It runs from USB with
   a small test voltage instead of a shunt, so no battery is involved.
2. **Answer the open decisions** above.
3. **Hardware design:** schematic, breadboard drawing with net check, BOM.
4. **Build on the breadboard** and do the first power-up from a lab supply,
   not from the battery.
5. **Firmware skeleton:** WiFi, OTA, MQTT console, settings in flash, Home
   Assistant.
6. **Counting:** CS5460A setup, EOUT interrupt, calibration commands, the Ah total.
7. **Bench test:** a known current for a known time against a reference meter;
   a long zero-current test (hours) to see the offset drift. 20 mA of residual
   offset is already about 0.5 Ah per day.
8. **Install at the battery** with fuses, then connect the estimator.

## Safety

* The bank can deliver thousands of amperes into a short. Every wire that
  leaves the battery plus (the tap itself and the DC-DC supply) gets a fuse
  **right at the battery**, sized for that wire.
* The ESP8266's ground is the battery minus. Before connecting a PC over USB,
  check whether the battery minus and the PC ground are at the same potential;
  if not, or if unsure, use a USB isolator or flash over OTA only.
* Shunt connections: Kelvin (sense) leads from the shunt's small screws, not
  from the big current terminals.
