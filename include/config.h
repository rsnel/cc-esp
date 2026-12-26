/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * NodeMCU v3 (ESP8266).  D3 (GPIO0), D4 (GPIO2) and D8 (GPIO15) select the
 * boot mode at power-up: leave them free.
 */
#define PIN_CS		16	/* D0, high at boot: chip deselected */
#define PIN_EDIR	5	/* D1, EIR on the breakout */
#define PIN_EOUT	4	/* D2, EUT on the breakout */
/* SCK D5 (GPIO14), MISO D6 (GPIO12), MOSI D7 (GPIO13): hardware SPI */

#define CS_SPI_HZ	200000	/* slow, as in the Fa(hr)rad: reliable */
#define CS_CYCLE_COUNT	4000	/* samples per cycle, 4000/s: 1 s */
#define CS_GAIN50	1	/* 1 = +-50 mV, 0 = +-250 mV full scale */

#define VFORCE		0.5f	/* forced voltage, fraction of full scale */
#define PULSE_HZ	8.f	/* EOUT rate when v and i are both full scale */
