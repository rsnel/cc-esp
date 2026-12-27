/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <map>
#include <string>
#include <cstring>
#include <cstdint>
extern std::map<std::string, std::string> flash;
extern int flash_writes;
struct File {
	std::string name, buf;
	bool open = false, wr = false;
	explicit operator bool() const { return open; }
	int read(uint8_t *p, size_t n) {
		if (buf.size() < n) n = buf.size();
		memcpy(p, buf.data(), n);
		return n;
	}
	size_t write(const uint8_t *p, size_t n) {
		buf.append((const char *)p, n);
		return n;
	}
	void close() {
		if (!wr) return;
		flash[name] = buf;
		flash_writes++;
	}
};
struct Lfs {
	bool begin() { return true; }
	File open(const char *name, const char *mode) {
		File f;
		f.name = name;
		f.wr = *mode == 'w';
		f.open = f.wr || flash.count(name);
		if (!f.wr && f.open) f.buf = flash[name];
		return f;
	}
};
extern Lfs LittleFS;
