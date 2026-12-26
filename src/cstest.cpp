// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
/*
 * Breadboard test: can the ESP8266 talk to the CS5460A, does the forced
 * voltage work (docs/measurement.md, method 1), and do the EOUT pulses agree
 * with the energy register?  Wiring: docs/hardware.md.
 */
#include <Arduino.h>
#include <SPI.h>
#include "config.h"
#include "cs5460a.h"

#define IFS_MV	(CS_GAIN50 ? 50.f : 250.f)	/* full scale, datasheet */

static CS5460A chip(PIN_CS);

/* EOUT: low during a pulse.  EDIR goes low with it if the energy is
 * negative, and stays high otherwise. */
static volatile int32_t pulses;		/* net */
static volatile uint32_t n_pos, n_neg, t_low, width_us;

static void IRAM_ATTR eout_isr()
{
	uint32_t in = GPI, now = micros();

	if (in & (1UL << PIN_EOUT)) {
		width_us = now - t_low;
		return;
	}
	t_low = now;
	if (in & (1UL << PIN_EDIR)) {
		pulses = pulses + 1;
		n_pos = n_pos + 1;
	} else {
		pulses = pulses - 1;
		n_neg = n_neg + 1;
	}
}

static double e_sum;	/* mV*s at the current input, from E */
static uint32_t t_zero;
static bool paused;

static void zero()
{
	noInterrupts();
	pulses = 0;
	n_pos = n_neg = 0;
	interrupts();
	e_sum = 0;
	t_zero = millis();
}

static void help()
{
	Serial.println("commands:\n"
		"  t         SPI test, 1000 times\n"
		"  c         calibrate the current offset (IIN+ at GND!)\n"
		"  n         forget that calibration\n"
		"  v <x>     forced voltage, -0.9..0.9 of full scale\n"
		"  f <hz>    pulse rate at full scale, 0.1..1000\n"
		"  z         zero the totals\n"
		"  r         show the registers\n"
		"  p         pause / continue the measurement lines\n"
		"  s         start again (reset the chip)\n"
		"  h         this help");
}

static void hints()
{
	Serial.println(
		"  000000: no power (VD+ 3V3, VA+ 5V), or SDO (D6) loose\n"
		"  ffffff: SDO (D6) loose or stuck high\n"
		"  other:  RST not at 3V3, or SLK/SDI/CS (D5/D7/D0) swapped\n"
		"  trying again every 3 s");
}

static bool start()
{
	int good;

	if (!chip.begin()) {
		hints();
		return false;
	}
	good = chip.spitest(1000);
	Serial.printf("SPI test: %d/1000 correct%s\n", good,
			good == 1000 ? "" : "   <-- NOT OK");
	if (!chip.begin()) {
		hints();
		return false;
	}
	Serial.printf("chip running: forced voltage %.3f, pulse rate %.2f Hz, "
			"I offset %.5f\n", chip.vforce, chip.pulse_hz,
			CS5460A::sfrac(chip.ioff));
	zero();
	return true;
}

static void measure()
{
	int32_t p;
	uint32_t np, nn, w;
	float mv, t = (millis() - t_zero)/1000.f;
	double p_mvs;

	/* E = v*i with v known: gives the average i, with its sign */
	mv = chip.e/chip.vforce*IFS_MV;
	e_sum += mv*(CS_CYCLE_COUNT/4000.);

	noInterrupts();
	p = pulses;
	np = n_pos;
	nn = n_neg;
	w = width_us;
	interrupts();
	/* pulse_hz pulses per second at v = i = 1 */
	p_mvs = p*(double)IFS_MV/(chip.pulse_hz*chip.vforce);

	if (paused) return;
	Serial.printf("%6.0f s  V %.4f  Irms %7.3f mV  Iavg %+8.3f mV | "
			"pulses +%u -%u (%u us)  total E %+.1f  EOUT %+.1f "
			"mVs%s\n", t, chip.vrms, chip.irms*IFS_MV, mv, np, nn,
			w, e_sum, p_mvs, CS5460A::flags(chip.status));
}

static void command(const char *s)
{
	float x = atof(s + 1);

	switch (s[0]) {
	case 't':
	case 's':
		start();
		break;
	case 'c':
		if (chip.calibrate_ioff())
			Serial.printf("I offset %.5f of full scale "
					"(%.3f mV)\n",
					CS5460A::sfrac(chip.ioff),
					CS5460A::sfrac(chip.ioff)*IFS_MV);
		zero();
		break;
	case 'n':
		chip.ioff = 0;
		start();
		break;
	case 'v':
		if (fabsf(x) < 0.01f || fabsf(x) > 0.9f) help();
		else {
			chip.vforce = x;
			start();
		}
		break;
	case 'f':
		if (x < 0.1f || x > 1000.f) help();
		else {
			chip.pulse_hz = x;
			start();
		}
		break;
	case 'z':
		zero();
		break;
	case 'r':
		chip.dump();
		break;
	case 'p':
		paused = !paused;
		break;
	default:
		help();
	}
}

static void console()
{
	static char buf[32];
	static unsigned int n;
	int c;

	while ((c = Serial.read()) >= 0) {
		if (c != '\r' && c != '\n') {
			if (n < sizeof(buf) - 1) buf[n++] = c;
			continue;
		}
		buf[n] = 0;
		if (n) command(buf);
		n = 0;
	}
}

void setup()
{
	/* deselect the chip before the SPI pins start to move */
	digitalWrite(PIN_CS, HIGH);
	pinMode(PIN_CS, OUTPUT);
	pinMode(PIN_EOUT, INPUT);
	pinMode(PIN_EDIR, INPUT);
	Serial.begin(115200);
	delay(300);
	Serial.println("\n\ncc-esp: CS5460A test, h = help");
	chip.vforce = VFORCE;
	chip.pulse_hz = PULSE_HZ;
	SPI.begin();
	attachInterrupt(digitalPinToInterrupt(PIN_EOUT), eout_isr, CHANGE);
	start();
}

void loop()
{
	static uint32_t retry;

	console();
	if (chip.poll()) measure();
	if (!chip.ok && millis() - retry > 3000) {
		retry = millis();
		start();
	}
	delay(5);
}
