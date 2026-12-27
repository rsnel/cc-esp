/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/* just enough Arduino to run the firmware on a PC, see ../sim.cpp */
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using std::isnan; using std::isfinite;
#define IRAM_ATTR
#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define FALLING 2
#define digitalPinToInterrupt(p) (p)
uint32_t millis();
void delay(uint32_t ms);
void digitalWrite(int pin, int v);
inline void pinMode(int, int) {}
inline void yield() {}
inline void noInterrupts() {}
inline void interrupts() {}
void attachInterrupt(int pin, void (*fn)(), int mode);
struct String {
	std::string s;
	const char *c_str() const { return s.c_str(); }
};
struct Ser {
	std::string in;
	void begin(int) {}
	int read();
	size_t write(const uint8_t *p, size_t n);
};
extern Ser Serial;
struct Esp {
	bool rtcUserMemoryRead(uint32_t off, uint32_t *p, size_t n);
	bool rtcUserMemoryWrite(uint32_t off, uint32_t *p, size_t n);
	String getResetReason() { return { "simulated" }; }
	void restart();
};
extern Esp ESP;
