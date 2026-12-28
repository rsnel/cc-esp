// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
/*
 * Runs src/main.cpp, cs5460a.cpp, store.cpp and log.cpp on a PC against a
 * simulated CS5460A, flash and RTC memory (network left out), in fast time.
 * The simulation follows the datasheet as we understand it and the results
 * Rik measured (V 0.4586, offset 0.582 mV); it does not replace the hardware.
 *
 *   sh test/host/run.sh
 */
#include <vector>
#include "Arduino.h"
#include "SPI.h"
#include "LittleFS.h"
#include "../../include/config.h"
#include "../../src/net.h"
#include "../../src/store.h"

void setup();
void loop();

/* ---- the world ---- */
static double now_ms;
static double true_a;			/* A through the shunt */
static double true_ah;			/* what the total should be */
static const double OFFSET = 0.582/50;	/* of the current channel */
static const double GAIN = 1.012;	/* error of the current channel */
static const double V_OFF = 0.4586 - 0.5;
static bool dead;			/* chip does not answer */
static bool quiet = true;

/* ---- CS5460A ---- */
static uint32_t reg[32];
static bool running, cal;
static double cyc, sum_e, sum_i, sum_i2, acc;	/* energy accumulated for pulses */
static double low_until[2];		/* EOUT, EDIR */

static void (*isr[17])();

static double sfr(uint32_t r) { return (int32_t)(r << 8)/2147483648.; }
static uint32_t frs(double f) { return (uint32_t)(int32_t)lrint(f*8388607) & 0xFFFFFF; }

static void chip_reset()
{
	memset(reg, 0, sizeof(reg));
	reg[0] = 1;
	reg[2] = reg[4] = 0x400000;
	reg[5] = 4000;
	reg[6] = 0xFA000;
	reg[15] = 1;
	running = cal = false;
	acc = cyc = sum_e = sum_i = sum_i2 = 0;
}

/* one millisecond */
static void tick()
{
	double raw, i, v, n;

	now_ms += 1;
	true_ah += true_a/3600e3;
	if (dead || (!running && !cal)) return;
	/* noise: about 1.5 uV in a cycle of one second */
	raw = true_a*SHUNT_OHM/0.05*GAIN + OFFSET +
			2e-3*(rand()/(double)RAND_MAX - .5)*1.7;
	i = raw + (cal ? 0 : sfr(reg[1]));
	if (i > 1) i = 1;
	if (i < -1) i = -1;
	v = V_OFF + sfr(reg[3]);
	cyc += 4;
	sum_e += v*i*4;
	sum_i += i*4;
	sum_i2 += i*i*4;
	if (!cal) acc += v*i*reg[6]/32./1000.;
	/* mechanical mode: 128 ms low, one at a time per pin */
	if (reg[28] & 0x40 && fabs(acc) >= 1) {
		int k = acc < 0;

		if (now_ms > low_until[k] + 1) {
			acc -= k ? -1 : 1;
			low_until[k] = now_ms + 128;
			if (isr[k ? PIN_EDIR : PIN_EOUT])
				isr[k ? PIN_EDIR : PIN_EOUT]();
		}
	}
	n = reg[5];
	if (cyc < n) return;
	if (cal) {
		reg[1] = frs(-sum_i/cyc);
		cal = false;
	} else {
		reg[10] = frs(sum_e/4096);
		reg[11] = (uint32_t)fmin(sqrt(sum_i2/cyc)*16777216, 0xFFFFFF);
		reg[12] = (uint32_t)(fabs(v)*16777216);
	}
	reg[15] |= 1 << 23;
	cyc = sum_e = sum_i = sum_i2 = 0;
}

static std::vector<uint8_t> rx;
static uint32_t shift;

uint8_t Spi::transfer(uint8_t out)
{
	uint8_t c;

	if (dead) return 0;
	rx.push_back(out);
	c = rx[0];
	if (rx.size() == 1) {
		if (c < 0x40) shift = reg[c >> 1];
		else if (c == 0xE8) running = true;
		else if (c == 0xA0) running = false;
		else if (c == 0xC9) { cal = true; cyc = sum_e = sum_i = sum_i2 = 0; }
		return 0xFF;
	}
	if (c < 0x40) {
		uint8_t r = shift >> 16;
		shift <<= 8;
		return r;
	}
	if (c < 0x80 && rx.size() == 4) {
		uint32_t v = rx[1] << 16 | rx[2] << 8 | rx[3];
		int r = (c & 0x3F) >> 1;

		if (r == 0 && v & 0x80) chip_reset();
		else if (r == 15) reg[15] = (reg[15] & ~v) | 1;
		else reg[r] = v;
	}
	return 0;
}

/* ---- the board ---- */
Ser Serial;
Esp ESP;
Spi SPI;
Lfs LittleFS;
std::map<std::string, std::string> flash;
int flash_writes;
static uint32_t rtc[128];

uint32_t millis() { return (uint32_t)now_ms; }
void delay(uint32_t ms) { while (ms--) tick(); }
void digitalWrite(int pin, int v) { if (pin == PIN_CS && v) rx.clear(); }
void attachInterrupt(int pin, void (*fn)(), int) { isr[pin] = fn; }
int Ser::read()
{
	int c;

	if (in.empty()) return -1;
	c = (uint8_t)in[0];
	in.erase(0, 1);
	return c;
}
size_t Ser::write(const uint8_t *p, size_t n)
{
	if (!quiet) fwrite(p, 1, n, stdout);
	return n;
}
bool Esp::rtcUserMemoryRead(uint32_t o, uint32_t *p, size_t n)
{
	memcpy(p, rtc + o, n);
	return true;
}
bool Esp::rtcUserMemoryWrite(uint32_t o, uint32_t *p, size_t n)
{
	memcpy(rtc + o, p, n);
	return true;
}
void Esp::restart() {}

/* ---- network: only remember what was published ---- */
static struct state last;
void net_begin(cmd_cb_t, void (*)()) {}
void net_loop() {}
bool net_publish(const struct state *s) { last = *s; return true; }
void net_status() {}

/* ---- tests ---- */
static int bad;

static void check(const char *what, double got, double want, double tol)
{
	bool good = fabs(got - want) <= tol;

	printf("%-4s %-46s %12.5f  (%.5f +- %g)\n", good ? "ok" : "BAD", what,
			got, want, tol);
	if (!good) bad++;
}

static void run(double s)
{
	double end = now_ms + s*1000;

	while (now_ms < end) loop();
}

/* stop the current, so that pulses and publishing catch up, and compare; a part
 * of a pulse can be left over at the start and at the end */
static void check_total(const char *what, double before, double tol)
{
	double a = true_a;

	true_a = 0;
	run(10);
	check(what, last.ah, true_ah - before, tol);
	true_a = a;
}

static void type(const char *s)
{
	Serial.in += s;
	Serial.in += '\n';
	loop();
}

int main(int argc, char **argv)
{
	double pulse, a, w, before;

	quiet = argc < 2;
	(void)argv;
	chip_reset();
	setup();
	pulse = 166.667/(8*.4586)/3600;	/* Ah */

	run(20);
	check("current without calibration: the offset, A", last.amp,
			OFFSET*166.667, .01);
	type("cal zero");
	run(80);
	check("offset after cal zero, uV", (sfr(set.ioff) + OFFSET)*50e3, 0, .6);
	check("current after cal zero, A", last.amp, 0, .01);

	true_a = 50;
	run(10);
	check("50 A, scale not calibrated yet, A", last.amp, 50*GAIN, .02);
	type("cal current 50");
	run(45);
	check("50 A after cal current, A", last.amp, 50, .01);
	check("problem flag", last.problem, 0, 0);

	type("total set 0");
	before = true_ah;
	run(3600);
	check_total("1 h at 50 A, Ah", before, 2*pulse);
	true_a = -20;
	run(3600);
	check_total("then 1 h at -20 A, Ah", before, 2*pulse);
	true_a = .3;
	run(36000);
	check_total("then 10 h at 0.3 A, Ah", before, 2*pulse);

	true_a = 160;
	w = flash_writes;
	run(3600);
	check_total("then 1 h at 160 A, Ah", before, 2*pulse);
	check("flash writes in that hour, at most 60", flash_writes - w <= 60, 1, 0);

	/* loop blocked for 30 s, as with a slow broker or OTA */
	delay(30000);
	check_total("after a loop blocked for 30 s, Ah", before, 2*pulse);

	true_a = 300;
	run(20);
	check("short circuit: problem flag", last.problem, 1, 0);
	true_a = 0;
	run(20);
	check("and off again", last.problem, 0, 0);

	a = last.ah;
	type("cal reverse");
	true_a = 10;
	run(20);
	check("cal reverse: 10 A reads as, A", last.amp, -10, .01);
	type("cal current 10");
	run(45);
	check("cal current with the wrong sign refused, A", last.amp, -10, .01);
	type("cal reverse");
	run(10);
	(void)a;

	dead = true;
	run(20);
	check("chip gone: problem flag", last.problem, 1, 0);
	dead = false;
	chip_reset();
	run(20);
	check("chip back: problem flag", last.problem, 0, 0);
	check("and the current, A", last.amp, 10, .01);

	/* storage: what would the next boot find? */
	true_a = 0;
	run(700);
	check("RTC memory holds the total, Ah", store_total(), last.ah, 1e-9);
	memset(rtc, 0x5A, sizeof(rtc));
	/* the noise can give a pulse after the last save */
	check("flash holds the total, Ah", store_total(), last.ah, 1.1*pulse);
	flash["/total"][10] ^= 1;
	check("damaged flash is not used, Ah", store_total(), 0, 0);
	w = set.a_fs;
	a = set.ioff;
	set.a_fs = 1;
	set.ioff = 0;
	store_begin();
	check("scale restored, A", set.a_fs, w, 0);
	check("offset restored", set.ioff, a, 0);
	check("boot counter", set.boots, 2, 0);

	printf(bad ? "%d FAILED\n" : "all good\n", bad);
	return bad != 0;
}
