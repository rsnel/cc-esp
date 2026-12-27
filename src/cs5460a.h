/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Small driver for the Cirrus CS5460A as a charge counter, from the one in
 * rsnel/faradfahrrad.  High-pass filters off (DC), and a fixed voltage via
 * the DC offset register, so energy is proportional to the current.
 *
 * All values are fractions of full scale (-1..1).
 */
#include <Arduino.h>

class CS5460A {
public:
	explicit CS5460A(int cs) : cs(cs) {}

	bool begin();		/* reset, set up and start; false: no reply */
	bool poll();		/* true if a new cycle has been read */
	bool calibrate_ioff();	/* current offset; input must be at 0 V */
	int spitest(int n);	/* write/read back n times, number correct;
				 * begin() is needed afterwards */
	void dump();		/* registers on the console */
	uint32_t read(uint8_t reg);
	void write(uint8_t reg, uint32_t val);

	/* settings, written by begin() */
	float vforce = 0.5f;
	float pulse_hz = 8.f;
	uint32_t ioff = 0;	/* offset register, two's complement */

	/* last cycle */
	float vrms = NAN, irms = NAN;	/* 0..1 */
	float e = NAN;		/* average of v*i, signed */
	uint32_t status = 0;
	uint32_t cycles = 0, restarts = 0;
	uint32_t again = 0;	/* DRDY seen twice for one cycle */
	bool ok = false;

	static float sfrac(uint32_t r);	/* signed register to -1..1 */
	static uint32_t sreg(float f);	/* and back */
	static const char *flags(uint32_t status);

private:
	void cmd(uint8_t c);

	int cs;
	uint32_t t_cycle = 0;
	bool first = true;
};
