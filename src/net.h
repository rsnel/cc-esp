/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <Arduino.h>

struct state {
	double ah;		/* total, discharge positive */
	float amp;		/* average over the last period, NAN = unknown */
	bool problem;		/* no valid measurement */
};

typedef void (*cmd_cb_t)(const char *line);

void net_begin(cmd_cb_t cmd, void (*before_ota)());
void net_loop();
bool net_publish(const struct state *st);	/* false: not connected */
void net_status();		/* one line on the console */
