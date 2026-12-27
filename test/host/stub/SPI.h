/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <cstdint>
#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings { SPISettings(uint32_t, int, int) {} };
struct Spi {
	void begin() {}
	void beginTransaction(const SPISettings &) {}
	void endTransaction() {}
	uint8_t transfer(uint8_t out);
};
extern Spi SPI;
