# cc-esp: coulomb counter for a battery tap

A small ESP32 + CS5460A Ah counter ("coulomb counter") for a tap from Rik's
LiFePO4 home battery bank (16s, 10 batteries in parallel, three SMA Sunny
Island 6.0 inverters).

The Sunny Islands measure their own Ah, and the SoC estimator (`batsoc`,
PHP/MariaDB) uses those values. Anything taken from the bank outside the
inverters is invisible to them, so the tap gets its own counter. It publishes a
running Ah total over MQTT, and the estimator adds it as an extra discharge
term.

Status: **planning**. Nothing is built yet.

* [docs/plan.md](docs/plan.md): what we are going to build, the decisions still
  open, and the order of work.
* [docs/measurement.md](docs/measurement.md): how the CS5460A counts Ah
  (energy register with a fixed voltage, EOUT pulses into the ESP32 pulse
  counter), copied from the Fa(hr)rad repository where the idea started.
* [CLAUDE.md](CLAUDE.md): working conventions for this repository.

Related: [rsnel/faradfahrrad](https://github.com/rsnel/faradfahrrad), a home
trainer controller with the same CS5460A driver, MQTT console, Home Assistant
discovery and breadboard drawing scripts. Much of this project starts from
there.

License: GPLv3 (to be added with the first code).
