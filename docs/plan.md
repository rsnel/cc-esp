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
battery + ──────────────[fuse]─────────────── tap load (+)
battery − ──[fuse]──┬──[shunt]──────────────── tap load (−)
                    │      │
                    │   IIN−  IIN+
                    │  ┌──────────┐ EOUT/EDIR ┌─────────┐
                    │  │ CS5460A  ├──────────►│  ESP32  │ ── WiFi ── MQTT
                    │  └────┬─────┘  SPI      └────┬────┘
                    │       │ 5 V                  │ 3V3
                    └──[fuse]──[DC-DC 60 V → 5 V]──┘
```

* Low-side shunt in the tap's own minus lead. The CS5460A's ground is the
  battery minus, so nothing in the measurement floats at 50–58 V.
* The voltage channel gets a fixed voltage (method 1: VIN shorted to GND and a
  constant written into the DC offset register), so the energy register is
  proportional to the true average current, with sign.
* EOUT pulses (direction on EDIR) go to the ESP32's hardware pulse counter
  (PCNT), so counting continues whatever the software is doing.
* One DC-DC converter from the battery powers everything.

## Decisions still open

These need Rik's answers before the hardware design is fixed:

1. **Maximum tap current and the kind of load.** This sets the shunt and the
   current gain (gain 50: ±50 mV full scale, gain 10: ±250 mV). Does current
   ever flow back into the bank through the tap (charging)?
2. **Where the tap sits relative to the JK-BMS current sensor.** Downstream,
   the BMS sees the current too, but its SoC is unusable anyway.
3. **Which ESP32 board.** Options: a plain ESP32-S3 dev board (cheap, many
   free pins, fits a breadboard), or another LilyGO T-Display-S3 like the
   Fa(hr)rad, if a local display is wanted. This decides the pinout and the
   breadboard drawing.
4. **Which CS5460A module.** The Fa(hr)rad uses a breakout with the pins
   labelled VIN±, IIN±, EUT (EOUT), EIR (EDIR), etc. Same module again?
5. **Whether method 1 works** (forced voltage via VDCoff). To be tested on the
   Fa(hr)rad first, see "Order of work". If not, method 2 (the board's 3V3,
   divided, and dividing E by the measured V).
6. **MQTT topic names and payload** for the estimator. Proposal below.
7. **Where the device is mounted** and how it gets WiFi there.

## Proposed MQTT interface

Topic base `cc-esp` (or a name Rik prefers):

| Topic | Payload | Notes |
|---|---|---|
| `cc-esp/ah_total` | float, Ah, 4 decimals | running total with sign (discharge positive), retained |
| `cc-esp/current` | float, A | average over the last period |
| `cc-esp/boot` | integer | boot counter from NVS; changes on every restart |
| `cc-esp/status` | `online` / `offline` | MQTT last will |
| `cc-esp/console/...` | text | remote console, as in the Fa(hr)rad |

* Publish every few seconds and whenever the total has changed by a set amount.
* The total is stored in NVS from time to time (wear-aware: for example every
  0.1 Ah of change or every 10 minutes) and restored at boot, so a reboot loses
  at most that last step.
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

Preferred: everything except the shunt and fuses on a half-size breadboard
(30 rows).

## Firmware

A lean variant of the Fa(hr)rad firmware: PlatformIO, Arduino framework
(espressif32 6.x, arduino-esp32 2.0.x). Pieces to carry over from
rsnel/faradfahrrad:

* `src/cs5460a.{h,cpp}`: driver, including `force_voltage()` for method 1,
  offset registers, start/halt and a 200 kHz SPI option for long wires;
* the MQTT console (and `scripts/console.py`), logging, debug switches per
  subsystem;
* Home Assistant discovery, OTA, NVS settings, `secrets.h` (gitignored) with
  `secrets.h.example`.

New:

* PCNT on EOUT with EDIR as the direction input, read often enough that the
  16-bit counter never overflows; the total in Ah as a 64-bit pulse count
  times K;
* calibration commands: current offset at zero current (stored in NVS), K from
  a known current (stored in NVS), the forced voltage value;
* the MQTT interface above.

## Order of work

1. **Test method 1 on the Fa(hr)rad bench.** Build rsnel/faradfahrrad with
   `AH_TEST=1` in `include/config.h` (CS5460A #2, "gen"), short VIN+ and VIN−
   of that module to GND and watch the `ah-test:` console lines:
   the forced voltage should read constant, E should follow a known DC current
   through the shunt, and reversing the current should flip the sign.
2. **Answer the open decisions** above.
3. **Hardware design:** schematic, breadboard drawing with net check, BOM.
4. **Build on the breadboard** and do the first power-up from a lab supply,
   not from the battery.
5. **Firmware skeleton:** WiFi, OTA, MQTT console, NVS, Home Assistant.
6. **Counting:** CS5460A setup, PCNT, calibration commands, the Ah total.
7. **Bench test:** a known current for a known time against a reference meter;
   a long zero-current test (hours) to see the offset drift. 20 mA of residual
   offset is already about 0.5 Ah per day.
8. **Install at the battery** with fuses, then connect the estimator.

## Safety

* The bank can deliver thousands of amperes into a short. Every wire that
  leaves the battery terminals (the tap itself, the measurement leads and the
  DC-DC supply) gets a fuse **right at the battery**, sized for that wire.
* The ESP32's ground is the battery minus. Before connecting a PC over USB,
  check whether the battery minus and the PC ground are at the same potential;
  if not, or if unsure, use a USB isolator or flash over OTA only.
* Shunt connections: Kelvin (sense) leads from the shunt's small screws, not
  from the big current terminals.
