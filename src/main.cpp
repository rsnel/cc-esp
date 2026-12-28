// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
/*
 * cc-esp: counts the Ah of a tap from the home battery.
 *
 * The total comes from the pulses of the CS5460A, counted in interrupts:
 * 128 ms wide, EOUT for discharge and EDIR for charge.  The software may be
 * busy (WiFi, flash) without losing any.  The energy register, once per
 * second, gives the current and a second total as a check.
 */
#include <Arduino.h>
#include <SPI.h>
#include "config.h"
#include "cs5460a.h"
#include "log.h"
#include "net.h"
#include "store.h"

#define CAL_CYCLES	30	/* seconds of averaging in 'cal current' */
#define ZERO_CYCLES	60	/* and in 'cal zero' */

static CS5460A chip(PIN_CS);
static volatile uint32_t n_pos, n_neg;

static struct state st = { 0, NAN, true };
static float v_avg = NAN;		/* forced voltage as measured, signed */
static double ah_pulse, ah_e;		/* since boot, from pulses and from E */
static double sum_i;			/* for the published average */
static int n_i;
static float last_i = NAN;		/* last cycle, fraction of full scale */
static bool clipped;			/* in this period */
static double cal_sum;
static int cal_n;			/* cycles to go in 'cal current' */
static float cal_amp;
static int zero_n;			/* cycles to go in 'cal zero' */
static bool watch;

static void cal_show();

static void IRAM_ATTR eout_isr()
{
	n_pos = n_pos + 1;
}

static void IRAM_ATTR edir_isr()
{
	n_neg = n_neg + 1;
}

/* pulses since the last call into the total */
static void count()
{
	static int32_t last;
	int32_t now, d;
	double ah;

	noInterrupts();
	now = n_pos - n_neg;
	interrupts();
	d = now - last;
	/* no voltage yet: leave the pulses for later */
	if (!d || isnan(v_avg)) return;
	last = now;
	/* pulse_hz pulses per second at v = i = 1 */
	ah = d*(double)set.a_fs/(chip.pulse_hz*v_avg)/3600.;
	st.ah += ah;
	ah_pulse += ah;
	store_total_rtc(st.ah);
}

static void save(bool now)
{
	static double saved = NAN;
	static uint32_t t_saved;
	uint32_t dt = millis() - t_saved;
	double d = fabs(st.ah - saved);

	if (isnan(saved)) {		/* just read from flash or RTC */
		saved = st.ah;
		if (!now) return;
	}
	if (!now && !(dt > SAVE_MIN_MS && d >= SAVE_AH) &&
			!(dt > SAVE_MAX_MS && d > 0)) return;
	if (store_total_flash(st.ah)) saved = st.ah;
	t_saved = millis();
}

static void before_ota()
{
	count();
	save(true);
}

static void cal_current_cycle(float i)
{
	float avg;

	cal_sum += i;
	if (--cal_n) return;
	avg = cal_sum/CAL_CYCLES;
	if (avg*cal_amp*set.a_fs <= 0 || fabsf(avg) < .02f || clipped) {
		logf("cal current: refused, input was %+.3f %% of full scale "
				"(at least 2 %%, and the sign must fit: "
				"see 'cal reverse')\n", avg*100);
		return;
	}
	set.a_fs = cal_amp/avg;
	store_settings();
	logf("cal current: full scale is now %.3f A (nominal %.3f A)\n",
			set.a_fs, A_FS_DEFAULT);
}

/* the chip calibrates in a single cycle, so with the noise of one second; the
 * average over a minute takes away what is left */
static void cal_zero_cycle(float i)
{
	float avg;

	cal_sum += i;
	if (--zero_n) return;
	avg = cal_sum/ZERO_CYCLES;
	if (fabsf(avg) > .001f) {
		logf("cal zero: %+.4f A left, is there a current? Not "
				"corrected\n", avg*set.a_fs);
		return;
	}
	count();
	set.ioff = chip.ioff = CS5460A::sreg(CS5460A::sfrac(chip.ioff) - avg);
	store_settings();
	chip.begin();
	logf("cal zero: done, corrected by another %+.4f A\n",
			-avg*set.a_fs);
	cal_show();
}

/* a new cycle from the chip */
static void cycle()
{
	float v = copysignf(chip.vrms, chip.vforce);

	/* the V channel has a constant offset, so not exactly vforce */
	if (fabsf(v - chip.vforce) > .2f) {
		logf("forced voltage reads %.4f instead of %.4f: ignored\n", v,
				chip.vforce);
		last_i = NAN;
		return;
	}
	if (isnan(v_avg)) v_avg = v;
	else v_avg += (v - v_avg)/16;

	last_i = chip.e/v;
	if (chip.irms > .99f) clipped = true;
	sum_i += last_i;
	n_i++;
	ah_e += last_i*(double)set.a_fs*(CS_CYCLE_COUNT/4000.)/3600.;
	if (cal_n) cal_current_cycle(last_i);
	if (zero_n) cal_zero_cycle(last_i);
	if (watch)
		logf("%+9.4f A  %+9.4f %%  V %.4f  EOUT %u  EDIR %u  "
				"total %.4f Ah%s\n", last_i*set.a_fs,
				last_i*100, v, n_pos, n_neg, st.ah,
				CS5460A::flags(chip.status));
}

static void status()
{
	logf("total %.4f Ah, current %.4f A%s\n", st.ah, last_i*set.a_fs,
			chip.ok ? CS5460A::flags(chip.status) : "  NO CHIP");
	logf("since boot: pulses %+.4f Ah, energy register %+.4f Ah, "
			"%.4f mAh per pulse\n", ah_pulse, ah_e,
			1000*set.a_fs/(chip.pulse_hz*v_avg)/3600.);
	logf("boot %u, up %lu s, last reset: %s\n", set.boots, millis()/1000,
			ESP.getResetReason().c_str());
	logf("chip: %u cycles, %u restarts, %u seen twice, V %.4f\n",
			chip.cycles, chip.restarts, chip.again, v_avg);
	net_status();
}

static void cal_show()
{
	logf("full scale %.4f A (nominal %.4f A), I offset %.6f of full scale "
			"(%.4f A)\n", set.a_fs, A_FS_DEFAULT,
			CS5460A::sfrac(set.ioff),
			CS5460A::sfrac(set.ioff)*set.a_fs);
	logf("discharge is positive if %s\n", set.a_fs > 0 ?
			"IIN+ is on the load side of the shunt (normal)" :
			"IIN+ is on the battery side of the shunt (reversed)");
}

static void help()
{
	logln("?                    this help");
	logln("status               total, current, chip, network");
	logln("watch                a line per second on/off");
	logln("regs                 registers of the CS5460A");
	logln("total set <Ah>       set the total");
	logln("cal zero             offset (1 min); no current through the shunt!");
	logln("cal zero off         forget the offset");
	logln("cal current <A>      scale from a known, steady current (30 s)");
	logln("cal scale <A>        set the current at full scale");
	logln("cal reverse          swap the sign of the current");
	logln("cal show             offset and scale");
	logln("restart              restart the ESP8266");
}

/* number after the given command, or false */
static bool arg(const char *s, const char *cmd, float *x)
{
	size_t n = strlen(cmd);
	char *end;

	if (strncmp(s, cmd, n) || s[n] != ' ') return false;
	*x = strtod(s + n, &end);
	return end != s + n && !*end && isfinite(*x);
}

static void command(const char *s)
{
	float x;

	if (!strcmp(s, "status")) status();
	else if (!strcmp(s, "watch")) watch = !watch;
	else if (!strcmp(s, "regs")) chip.dump();
	else if (!strcmp(s, "cal show")) cal_show();
	else if (cal_n + zero_n && !strncmp(s, "cal ", 4))
		logln("a calibration is running, wait for it");
	else if (!strcmp(s, "cal zero")) {
		count();
		if (!chip.calibrate_ioff()) {
			logln("cal zero: failed, the old offset stays");
			chip.ioff = set.ioff;
			chip.begin();
			return;
		}
		set.ioff = chip.ioff;
		store_settings();
		cal_sum = 0;
		zero_n = ZERO_CYCLES;
		logf("cal zero: averaging for %d s\n", ZERO_CYCLES);
	} else if (!strcmp(s, "cal zero off")) {
		count();
		set.ioff = chip.ioff = 0;
		store_settings();
		chip.begin();
		cal_show();
	} else if (arg(s, "cal current", &x) && x != 0) {
		cal_sum = 0;
		clipped = false;
		cal_amp = x;
		cal_n = CAL_CYCLES;
		logf("cal current: averaging for %d s\n", CAL_CYCLES);
	} else if (arg(s, "cal scale", &x) && x > 0) {
		count();
		set.a_fs = copysignf(x, set.a_fs);	/* sign: cal reverse */
		store_settings();
		cal_show();
	} else if (!strcmp(s, "cal reverse")) {
		count();
		set.a_fs = -set.a_fs;
		store_settings();
		cal_show();
	} else if (arg(s, "total set", &x)) {
		count();
		st.ah = x;
		store_total_rtc(st.ah);
		save(true);
		logf("total %.4f Ah\n", st.ah);
	} else if (!strcmp(s, "restart")) {
		before_ota();
		ESP.restart();
	} else help();
}

static void console()
{
	static char buf[64];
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
	logln("\n");
	logf("cc-esp, built %s %s, reset: %s\n", __DATE__, __TIME__,
			ESP.getResetReason().c_str());

	store_begin();
	st.ah = store_total();
	cal_show();

	SPI.begin();
	chip.vforce = VFORCE;
	chip.pulse_hz = PULSE_HZ;
	chip.ioff = set.ioff;
	chip.begin();
	attachInterrupt(digitalPinToInterrupt(PIN_EOUT), eout_isr, FALLING);
	attachInterrupt(digitalPinToInterrupt(PIN_EDIR), edir_isr, FALLING);

	net_begin(command, before_ota);
}

void loop()
{
	static uint32_t t_try, t_pub;

	console();
	if (chip.poll()) cycle();
	if (!chip.ok && millis() - t_try > 5000) {
		t_try = millis();
		chip.begin();
	}
	count();
	save(false);

	if (millis() - t_pub >= PUBLISH_MS) {
		t_pub = millis();
		st.amp = n_i ? sum_i/n_i*set.a_fs : NAN;
		st.problem = !n_i || clipped;
		sum_i = 0;
		n_i = 0;
		clipped = false;
		net_publish(&st);
	}
	net_loop();
	delay(5);
}
