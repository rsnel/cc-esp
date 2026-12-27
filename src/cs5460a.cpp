// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
#include <SPI.h>
#include "config.h"
#include "cs5460a.h"

/* commands */
#define CMD_SYNC0	0xFE
#define CMD_SYNC1	0xFF
#define CMD_START_CONT	0xE8
#define CMD_HALT	0xA0	/* power-up/halt */
#define CMD_CAL_IOFF	0xC9	/* calibrate: current, DC, offset */
#define CMD_WRITE	0x40

/* registers */
#define REG_CONFIG	0
#define REG_IDCOFF	1
#define REG_VDCOFF	3
#define REG_CYCLE_COUNT	5
#define REG_PULSE_RATE	6	/* Hz, lsb 1/32 */
#define REG_E		10
#define REG_IRMS	11
#define REG_VRMS	12
#define REG_STATUS	15
#define REG_CONTROL	28

/* config bits; IHPF (5) and VHPF (6) stay 0: DC */
#define CFG_K1		(1UL << 0)
#define CFG_RESET	(1UL << 7)
#define CFG_GI_50X	(1UL << 16)

/* control bits */
#define CTL_MECH	(1UL << 6)	/* 128 ms pulses: positive on EOUT,
					 * negative on EDIR; max. 7.8/s */

#define ST_DRDY		(1UL << 23)

#define CYCLE_TIMEOUT_MS	(3000UL + CS_CYCLE_COUNT/4UL)

static const SPISettings cs_spi(CS_SPI_HZ, MSBFIRST, SPI_MODE0);

float CS5460A::sfrac(uint32_t r)
{
	return (int32_t)(r << 8)/2147483648.f;
}

uint32_t CS5460A::sreg(float f)
{
	int32_t v = (int32_t)(f*8388608.f);

	if (v > 0x7FFFFF) v = 0x7FFFFF;
	if (v < -0x800000) v = -0x800000;
	return (uint32_t)v & 0xFFFFFF;
}

void CS5460A::cmd(uint8_t c)
{
	SPI.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	SPI.transfer(c);
	digitalWrite(cs, HIGH);
	SPI.endTransaction();
}

uint32_t CS5460A::read(uint8_t reg)
{
	uint32_t v;

	SPI.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	SPI.transfer(reg << 1);
	v = (uint32_t)SPI.transfer(CMD_SYNC0) << 16;
	v |= (uint32_t)SPI.transfer(CMD_SYNC0) << 8;
	v |= SPI.transfer(CMD_SYNC0);
	digitalWrite(cs, HIGH);
	SPI.endTransaction();
	return v;
}

void CS5460A::write(uint8_t reg, uint32_t val)
{
	SPI.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	SPI.transfer(CMD_WRITE | (reg << 1));
	SPI.transfer(val >> 16);
	SPI.transfer(val >> 8);
	SPI.transfer(val);
	digitalWrite(cs, HIGH);
	SPI.endTransaction();
}

bool CS5460A::begin()
{
	int i;
	uint32_t v = 0;

	ok = false;
	vrms = irms = e = NAN;
	digitalWrite(cs, HIGH);
	pinMode(cs, OUTPUT);

	/* resynchronise the serial port */
	SPI.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	for (i = 0; i < 3; i++) SPI.transfer(CMD_SYNC1);
	SPI.transfer(CMD_SYNC0);
	digitalWrite(cs, HIGH);
	SPI.endTransaction();

	/* software reset; config must read 000001 afterwards */
	write(REG_CONFIG, CFG_RESET);
	delay(10);
	for (i = 0; i < 50; i++) {
		v = read(REG_CONFIG);
		if (v == 0x000001) break;
		delay(2);
	}
	if (i == 50) {
		Serial.printf("cs5460a: no reply, config reads %06x "
				"(must be 000001)\n", v);
		return false;
	}

	write(REG_CONFIG, CFG_K1 | (CS_GAIN50 ? CFG_GI_50X : 0));
	write(REG_CONTROL, CTL_MECH);
	write(REG_CYCLE_COUNT, CS_CYCLE_COUNT);
	write(REG_PULSE_RATE, (uint32_t)(pulse_hz*32.f + .5f));
	write(REG_IDCOFF, ioff);
	write(REG_VDCOFF, sreg(vforce));
	write(REG_STATUS, 0xFFFFFF);	/* clear all flags */
	cmd(CMD_HALT);
	cmd(CMD_START_CONT);
	t_cycle = millis();
	first = true;
	ok = true;
	return true;
}

bool CS5460A::poll()
{
	if (!ok) return false;

	status = read(REG_STATUS);
	if (!(status & ST_DRDY)) {
		if (millis() - t_cycle > CYCLE_TIMEOUT_MS) {
			Serial.println("cs5460a: no measurement cycle, "
					"restarting");
			restarts++;
			begin();
		}
		return false;
	}
	/* now and then DRDY is still set after it was cleared: the same cycle
	 * again, do not count it twice */
	if (millis() - t_cycle < CS_CYCLE_COUNT/8UL) {
		write(REG_STATUS, ST_DRDY);
		again++;
		return false;
	}
	t_cycle = millis();
	/* the filters still settle in the first cycle */
	if (first) {
		first = false;
		write(REG_STATUS, status);
		return false;
	}
	irms = read(REG_IRMS)/16777216.f;
	vrms = read(REG_VRMS)/16777216.f;
	/* the register holds the sum over the cycle, divided by 4096 */
	e = sfrac(read(REG_E))*4096.f/CS_CYCLE_COUNT;
	cycles++;
	write(REG_STATUS, status);	/* clear the flags we saw */
	return true;
}

bool CS5460A::calibrate_ioff()
{
	uint32_t t0, r;

	ioff = 0;
	if (!begin()) return false;
	cmd(CMD_HALT);
	delay(10);
	write(REG_STATUS, 0xFFFFFF);
	cmd(CMD_CAL_IOFF);
	t0 = millis();
	while (!(read(REG_STATUS) & ST_DRDY)) {
		if (millis() - t0 > CYCLE_TIMEOUT_MS) {
			Serial.println("cs5460a: calibration timed out");
			begin();
			return false;
		}
		delay(20);
	}
	r = read(REG_IDCOFF);
	ioff = r;
	return begin();		/* writes ioff and vforce again */
}

int CS5460A::spitest(int n)
{
	static const uint32_t pat[] = { 0x0A5A5A, 0x15A5A5, 0x000001,
		0x800000, 0x0F0F0F, 0xF0F0F0 };
	uint32_t p, got;
	int i, good = 0, shown = 0;

	cmd(CMD_HALT);
	for (i = 0; i < n; i++) {
		p = pat[i%(sizeof(pat)/sizeof(pat[0]))];
		write(REG_CYCLE_COUNT, p);
		got = read(REG_CYCLE_COUNT);
		if (got == p) good++;
		else if (shown++ < 3)
			Serial.printf("  wrote %06x, read %06x\n", p, got);
		if (i%50 == 49) yield();
	}
	return good;
}

void CS5460A::dump()
{
	static const char *const name[] = { "config", "I dc offset", "I gain",
		"V dc offset", "V gain", "cycle count", "pulse rate", "I", "V",
		"P", "E", "Irms", "Vrms", "timebase", "power offset",
		"status" };
	int i;

	for (i = 0; i < 16; i++)
		Serial.printf("  %2d %-12s %06x\n", i, name[i], read(i));
	Serial.printf("  %2d %-12s %06x\n", REG_CONTROL, "control",
			read(REG_CONTROL));
}

/* only the bits that mean trouble */
const char *CS5460A::flags(uint32_t s)
{
	static char buf[64];

	snprintf(buf, sizeof(buf), "%s%s%s%s%s%s%s",
			s & (1UL << 17) ? " I-RANGE" : "",
			s & (1UL << 16) ? " V-RANGE" : "",
			s & (1UL << 11) ? " EOUT-RANGE" : "",
			s & (1UL << 4) ? " V-OSC" : "",
			s & (1UL << 3) ? " I-OSC" : "",
			s & (1UL << 2) ? " LOW-SUPPLY" : "",
			s & (1UL << 0) ? "" : " BAD-COMMAND");
	return buf;
}
