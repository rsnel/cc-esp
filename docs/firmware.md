# Firmware

`src/main.cpp`: counts the Ah of the tap and publishes them over MQTT.

## Building and flashing

1. `cp include/secrets.h.example include/secrets.h` and fill in the WiFi, OTA and
   MQTT passwords.
2. Check the network part of `include/config.h`: the broker (`192.168.4.1`, as in
   the Fa(hr)rad) and the host name. The address comes from DHCP.
3. First time over USB: `pio run -e nodemcu -t upload -t monitor`
4. After that over WiFi: `CC_ESP_OTA_PASSWORD=... pio run -e ota -t upload`. If the
   name `cc-esp.iot.snel.it` does not exist: add `--upload-port <ip>`.

   The ESP then connects back to the PC on **TCP 3233**. If the upload stops at
   `Waiting for device...`, that connection is blocked: by the firewall of the
   PC, or by the router between the IoT network and the PC. The console shows
   `ota: failed, cannot reach the PC`.

## Counting

* The total comes from the pulses of the CS5460A (mechanical counter mode, 128 ms
  wide, EOUT and EDIR each on an interrupt), so nothing is lost while the
  software waits for WiFi, the broker or flash. One pulse is about 12.6 mAh; what
  is left over stays in the chip.
* The energy register, once per second, gives the current, and a second total
  since boot as a check (`status`).
* Lost: what flows while the ESP8266 restarts (a few seconds), and at most the
  last minute or 0.1 Ah, whichever is more, in a power cut.

| where | when written | survives |
|---|---|---|
| RTC memory | every pulse | reset, crash, OTA |
| flash (LittleFS) | after 0.1 Ah but at most once a minute; smaller changes after 10 minutes; before OTA and `restart` | power cut |

## Console

Over USB, or over MQTT with `python3 scripts/console.py`.

| command | |
|---|---|
| `status` | total, current, chip, network |
| `watch` | a line per second, on/off |
| `regs` | registers of the CS5460A |
| `total set <Ah>` | set the total |
| `cal zero` | measure the offset (1 minute); no current through the shunt, warmed up |
| `cal zero off` | forget the offset |
| `cal current <A>` | set the scale from a known, steady current (30 s) |
| `cal scale <A>` | set the current at full scale (nominal 166.667 A) |
| `cal reverse` | swap the sign |
| `cal show` | offset, scale and direction |
| `restart` | save and restart |

The calibration is kept in flash. The offset from the test program is not: do
`cal zero` again.

## Calibrating with the shunt

1. Everything connected, loads off, warmed up (half an hour or more): `cal zero`. The electronics' own
   current must not flow through the shunt at that moment: with 0 V on the load
   side, feed them from USB with the DC-DC converter disconnected.
2. 0 V on the load side of the shunt: `cal reverse`, once.
3. A steady load of at least 4 A, better 20 A or more, measured with a good
   meter: `cal current <A>`, discharge positive.

## MQTT

| topic | payload |
|---|---|
| `cc-esp/ah_total` | Ah, discharge positive, retained |
| `cc-esp/current` | A, average over 5 s; not sent without a measurement |
| `cc-esp/problem` | `ON` without a valid measurement or beyond ±50 mV, retained |
| `cc-esp/boot` | boot counter, retained |
| `cc-esp/wifi_signal` | dBm |
| `cc-esp/status` | `online` / `offline` (last will), retained |
| `cc-esp/console/in`, `/out` | console |

Every 5 s. Home Assistant finds the sensors by itself (MQTT discovery).

## Testing without hardware

`sh test/host/run.sh` runs the counting, calibration and storage on a PC against a
simulated CS5460A, flash and RTC memory. The network part is not in it.
