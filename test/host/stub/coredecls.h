/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <cstdint>
#include <cstddef>
inline uint32_t crc32(const void *p, size_t n)
{
	const uint8_t *b = (const uint8_t *)p;
	uint32_t c = 0xffffffff;

	while (n--) {
		c ^= *b++;
		for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0);
	}
	return c;
}
