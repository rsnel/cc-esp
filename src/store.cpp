// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
#include <LittleFS.h>
#include <coredecls.h>
#include "config.h"
#include "log.h"
#include "store.h"

#define MAGIC_SET	0x63637331	/* change when struct settings does */
#define MAGIC_TOTAL	0x63637431
#define RTC_OFFSET	64	/* in words; the first 32 are for OTA */

struct settings set = { 0, A_FS_DEFAULT, 0 };

struct total {
	uint32_t magic, crc;
	double ah;
};

struct set_file {
	uint32_t magic, crc;
	struct settings s;
};

static bool read_file(const char *name, void *p, size_t n)
{
	File f = LittleFS.open(name, "r");
	bool good;

	if (!f) return false;
	good = f.read((uint8_t *)p, n) == (int)n;
	f.close();
	return good;
}

/* LittleFS replaces the contents at close(): after a power cut the file is
 * either the old one or the new one */
static bool write_file(const char *name, const void *p, size_t n)
{
	File f = LittleFS.open(name, "w");
	bool good;

	if (!f) {
		logf("store: cannot write %s\n", name);
		return false;
	}
	good = f.write((const uint8_t *)p, n) == n;
	f.close();
	return good;
}

static bool total_ok(const struct total *t)
{
	return t->magic == MAGIC_TOTAL && t->crc == crc32(&t->ah, sizeof(t->ah))
			&& isfinite(t->ah);
}

static struct total make_total(double ah)
{
	struct total t;

	t.magic = MAGIC_TOTAL;
	t.crc = crc32(&ah, sizeof(ah));
	t.ah = ah;
	return t;
}

void store_begin()
{
	struct set_file f;

	if (!LittleFS.begin()) logln("store: no file system");
	if (read_file("/settings", &f, sizeof(f)) && f.magic == MAGIC_SET &&
			f.crc == crc32(&f.s, sizeof(f.s)))
		set = f.s;
	else
		logln("store: no settings in flash, using the defaults");
	set.boots++;
	store_settings();
}

void store_settings()
{
	struct set_file f;

	f.magic = MAGIC_SET;
	f.s = set;
	f.crc = crc32(&f.s, sizeof(f.s));
	write_file("/settings", &f, sizeof(f));
}

double store_total()
{
	struct total t;

	if (ESP.rtcUserMemoryRead(RTC_OFFSET, (uint32_t *)&t, sizeof(t)) &&
			total_ok(&t)) {
		logf("store: total %.4f Ah from RTC memory\n", t.ah);
		return t.ah;
	}
	if (read_file("/total", &t, sizeof(t)) && total_ok(&t)) {
		logf("store: total %.4f Ah from flash\n", t.ah);
		return t.ah;
	}
	logln("store: no total found, starting at 0");
	return 0;
}

void store_total_rtc(double ah)
{
	struct total t = make_total(ah);

	ESP.rtcUserMemoryWrite(RTC_OFFSET, (uint32_t *)&t, sizeof(t));
}

bool store_total_flash(double ah)
{
	struct total t = make_total(ah);

	return write_file("/total", &t, sizeof(t));
}
