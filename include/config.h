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

/* ---- shunt: 75 mV at 250 A ---- */
#define SHUNT_OHM	0.0003f
/* current at full scale; default, 'cal current' replaces it; negative
 * after 'cal reverse' */
#define A_FS_DEFAULT	((CS_GAIN50 ? 0.050f : 0.250f)/SHUNT_OHM)

/* ---- storing the total ----
 * In RTC memory at every change (survives a reset and OTA, not a power cut),
 * and in flash: at most once per SAVE_MIN_MS, when it changed by SAVE_AH, and
 * after SAVE_MAX_MS for smaller changes. */
#define SAVE_MIN_MS	60000UL
#define SAVE_MAX_MS	600000UL
#define SAVE_AH		0.1

/* ---- network ----
 * Address by DHCP, host name NODE_NAME. */
#define NODE_NAME	"cc-esp"
#define MQTT_BROKER	"192.168.4.1"
#define MQTT_PORT	1883
#define PUBLISH_MS	5000UL
