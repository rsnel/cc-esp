# Working on cc-esp

Instructions for Claude sessions on this repository.

## Context

* Owner: Rik Snel. This is the Ah counter for a tap from his LiFePO4 home
  battery. Read `README.md`, `docs/plan.md` and `docs/measurement.md` first.
* Sister project: rsnel/faradfahrrad (home trainer controller). The CS5460A
  driver, MQTT console, Home Assistant discovery, OTA and the breadboard and
  schematic scripts come from there. Clone it read-only when needed.

## Conventions

* Push directly to `main`. Commit and push at every checkpoint, not only at the
  end, with the test status in the commit message (what was checked and how,
  and what was not). A new session must be able to continue from the
  repository alone.
* Documentation in English for this repository (Fa(hr)rad's docs are in Dutch;
  ask Rik if unsure). Code comments may be Dutch or English; keep to whatever
  the file already uses.
* Code style follows Rik's C style as in rsnel/faradfahrrad: tabs, K&R braces,
  short comments, no needless abstraction.
* `include/secrets.h` is gitignored (WiFi, MQTT and OTA passwords); keep a
  `secrets.h.example`. Never commit secrets, never paste passwords back.
* Datasheets: links only (`docs/datasheets.md`), no PDFs in the repository.
* License: GPLv3, SPDX headers as in the Fa(hr)rad.

## Breadboard and schematic drawings

Rik wants breadboard designs like the ones made for the Fa(hr)rad:

* Generated SVGs from Python scripts in `scripts/`, committed together with the
  SVG. Schematic with schemdraw (`pip install schemdraw`), breadboard drawn
  directly as SVG.
* The breadboard script contains the expected netlist and fails unless the
  breadboard wiring forms exactly those nets and no hole is used twice. See
  `scripts/breadboard_dumpload.py` in rsnel/faradfahrrad for the approach.
* Prefer a half-size breadboard (30 rows) when it fits. Rails: say in the
  drawing which rail carries what.
* Render to PNG (cairosvg) and look at the result before committing; fix
  overlapping labels.
* Send the finished SVG to Rik so he can see it in the side panel.

## Checking code

* PlatformIO may not be able to reach its registry from the sandbox. Then
  check with `g++ -fsyntax-only -Wall -Wextra` against small stub headers and
  say so in the commit message.
* Nothing counts as tested on hardware until Rik reports it.
