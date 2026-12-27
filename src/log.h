// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
#pragma once
#include <stddef.h>

/* Console output, to the serial port and to a ring buffer for MQTT
 * (cc-esp/console/out); net_loop() takes whole lines out with
 * log_next_line().  So the boot log from before the WiFi arrives too. */
void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void logln(const char *s);

/* next whole line (without \n) in buf, or false if there is none */
bool log_next_line(char *buf, size_t n);
