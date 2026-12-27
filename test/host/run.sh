#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
# sh test/host/run.sh [-v]	(-v: with the console output of the firmware)
cd "$(dirname "$0")" || exit 1
out=$(mktemp) || exit 1
g++ -std=gnu++17 -O2 -w -Istub -I../../include -o "$out" sim.cpp \
	../../src/main.cpp ../../src/cs5460a.cpp ../../src/store.cpp \
	../../src/log.cpp && "$out" "$@"
rc=$?
rm -f "$out"
exit $rc
