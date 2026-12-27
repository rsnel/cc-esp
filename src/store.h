/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <Arduino.h>

/* settings and total in flash (LittleFS), total also in RTC memory */
struct settings {
	uint32_t ioff;		/* I offset register of the CS5460A */
	float a_fs;		/* current at full scale, A */
	uint32_t boots;
};

extern struct settings set;

void store_begin();		/* mount, read the settings, count the boot */
void store_settings();
double store_total();		/* total at boot, Ah */
void store_total_rtc(double ah);
bool store_total_flash(double ah);
