#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Draws the breadboard of the test setup: NodeMCU v3 (LoLin) + CS5460A.
#
#   python3 scripts/breadboard.py > docs/breadboard.svg
#   python3 scripts/breadboard.py --wires > docs/breadboard-wires.svg
#
# With --wires the boards are outlines only: what to lay before they go in.
#
# The script fails unless
#  - the wiring forms exactly the nets in EXPECT,
#  - no hole is used twice,
#  - under the boards no wire crosses or touches another wire, pin or foot, and
#    none passes through a header (its plastic closes off the side).
#
# View: row 1 on the left, a on top (NodeMCU: USB on the left).

import sys

WIRES = "--wires" in sys.argv[1:]
P = 24
NCOL = 60
X0, Y0 = 92, 262
W, H = X0 + 62 * P + 60, 975

# y in 0.1 inch; rails: TM/TP = top minus/plus, BM/BP = bottom minus/plus
RY = {"TM": -5, "TP": -4, "BM": 15, "BP": 16}
for i, r in enumerate("abcdefghij"):
	RY[r] = i if i < 5 else i + 2
RAILCOLS = [c for s in (1, 7, 13, 19, 25, 32, 38, 44, 50, 56)
	    for c in range(s, s + 5)]

RED, ORA, BLK, BLU, GRN, YEL, PUR, WHT, BRN = ("#d32f2f", "#f57c00", "#222",
	"#1e6fd9", "#2e9e44", "#e0b400", "#7b4fc4", "#fafafa", "#7b4a2a")


def split(h):
	n = 2 if h[:2] in ("TM", "TP", "BM", "BP") else 1
	return h[:n], int(h[n:])


def pos(h):
	if isinstance(h, tuple):
		return h
	r, c = split(h)
	return c, RY[r]


def node(h):
	r, c = split(h)
	if len(r) == 2:		# rails are split in the middle
		return r + ("L" if c <= 30 else "R")
	return ("T" if r in "abcde" else "B") + str(c)


# ------------------------------------------------------------------ boards
N = 4		# first column of the NodeMCU
M = 33		# first column of the CS5460A module
MCU_T = ["VIN", "G", "RST", "EN", "3V", "G", "SK", "S0", "SC", "S1", "S2", "S3",
	 "VU", "G", "A0"]
MCU_B = ["3V", "G", "TX", "RX", "D8", "D7", "D6", "D5", "G", "3V", "D4", "D3",
	 "D2", "D1", "D0"]
MOD_T = ["ULK", "MDE", "PON", "EUT", "EIR", "GND", "GND", "VD+"]
MOD_B = ["RST", "CS", "SDI", "SDO", "SLK", "INT", "GND", "VA+"]

pins = {}	# "U1.D5@j11" -> hole
for i, (t, b) in enumerate(zip(MCU_T, MCU_B)):
	pins[f"U1.{t}@a{N + i}"] = f"a{N + i}"
	pins[f"U1.{b}@j{N + i}"] = f"j{N + i}"
for i, (t, b) in enumerate(zip(MOD_T, MOD_B)):
	pins[f"U2.{t}@d{M + i}"] = f"d{M + i}"
	pins[f"U2.{b}@i{M + i}"] = f"i{M + i}"
# outlines (x0, y0, x1, y1) and headers (y, x0, x1), estimated from photos
BODY = {"U1": (N - 4.4, -0.7, N + 18.4, 11.7), "U2": (M - 3, 2.2, M + 10, 11.3)}
HEADERS = [("U1", 0, N - .5, N + 14.5), ("U1", 11, N - .5, N + 14.5),
	   ("U2", 3, M - .5, M + 7.5), ("U2", 10, M - .5, M + 7.5)]
PAD = {"VIN+": (M - 1.6, 5.8), "VIN-": (M - 1.6, 7.4),
       "IIN+": (M + 8.9, 5.8), "IIN-": (M + 8.9, 7.4)}

# ------------------------------------------------------------------ wires
wires = []	# (number, points, colour, description)


def wire(color, desc, *pts):
	wires.append((len(wires) + 1, pts, color, desc))


wire(BLK, "GND to top −", f"b{N + 1}", (3, 1), "TM3")
wire(ORA, "3V3 to top +", f"c{N + 4}", (2, 2), "TP2")
wire(BLK, "GND to bottom −", f"h{N + 1}", (2, 9), "BM2")
wire(ORA, "3V3 to bottom +", f"i{N}", (3, 10), "BP3")
wire(RED, "5 V: VU to VA+", f"c{N + 12}", (M + 11, 2), (M + 11, 7), f"f{M + 7}")
wire(PUR, "D2 to EUT (EOUT)", f"f{N + 12}", (N + 12, 5), (M + 3, 5), f"e{M + 3}")
wire(WHT, "D1 to EIR (EDIR)", f"f{N + 13}", (N + 13, 6), (M + 4, 6), f"e{M + 4}")
wire(YEL, "D0 to CS", f"f{N + 14}", f"f{M + 1}")
wire(BLU, "D5 to SLK", f"g{N + 7}", f"g{M + 4}")
wire(GRN, "D6 to SDO", f"h{N + 6}", f"h{M + 3}")
wire(ORA, "RST to 3V3", f"j{M}", f"BP{M}")
wire(BRN, "D7 to SDI", f"i{N + 5}", (M - 6, 10), (M - 5, 12), (M + 2, 12),
     f"j{M + 2}")
wire(BLK, "MDE to GND", f"a{M + 1}", f"TM{M + 1}")
wire(ORA, "PON to 3V3", f"a{M + 2}", f"TP{M + 2}")
wire(BLK, "GND", f"a{M + 6}", f"TM{M + 6}")
wire(ORA, "VD+ to 3V3", f"a{M + 7}", f"TP{M + 7}")
wire(BLK, "GND", f"j{M + 6}", f"BM{M + 6}")
for rail, col in (("TM", BLK), ("TP", ORA), ("BM", BLK), ("BP", ORA)):
	wire(col, "rail bridge", f"{rail}29", f"{rail}32")
wire(BLK, "GND for VIN", "a28", "TM28")
wire(BLK, "GND for R2", "a51", "TM51")
NFLAT = len(wires)

parts = {"R1": ("TP47", "a47", "R1 1k"), "R2": ("b47", "b51", "R2 10 Ω")}
# leads from the module's screw terminals / pads, over the top
leads = [("VIN+", "b28", BLK), ("VIN-", "d28", BLK),
	 ("IIN+", "c47", GRN), ("IIN-", "c51", BLK)]

# ------------------------------------------------------------------ net check
EXPECT = {
	"GND": {"U1.G@a5", "U1.G@a9", "U1.G@a17", "U1.G@j5", "U1.G@j12",
		"U2.MDE", "U2.GND@d38", "U2.GND@d39", "U2.GND@i39",
		"R2.2", "U2.VIN+", "U2.VIN-", "U2.IIN-"},
	"3V3": {"U1.3V@a8", "U1.3V@j4", "U1.3V@j13", "U2.PON", "U2.VD+", "U2.RST",
		"R1.1"},
	"5V": {"U1.VU", "U2.VA+"},
	"EOUT": {"U1.D2", "U2.EUT"}, "EDIR": {"U1.D1", "U2.EIR"},
	"CS": {"U1.D0", "U2.CS"}, "SCK": {"U1.D5", "U2.SLK"},
	"MISO": {"U1.D6", "U2.SDO"}, "MOSI": {"U1.D7", "U2.SDI"},
	"TEST": {"R1.2", "R2.1", "U2.IIN+"},
}
NC = {"U1.VIN", "U1.RST", "U1.EN", "U1.SK", "U1.S0", "U1.SC", "U1.S1", "U1.S2",
      "U1.S3", "U1.A0", "U1.TX", "U1.RX", "U1.D8", "U1.D4", "U1.D3", "U2.ULK",
      "U2.INT"}


def fail(s):
	sys.exit("breadboard: " + s)


uf = {}


def find(a):
	while uf.setdefault(a, a) != a:
		a = uf[a]
	return a


def union(a, b):
	uf[find(a)] = find(b)


used = {}


def use(h, what):
	r, c = split(h)
	if len(r) == 2 and c not in RAILCOLS or not 1 <= c <= NCOL:
		fail(f"no hole at {h}")
	if h in used:
		fail(f"hole {h} used twice: {used[h]} and {what}")
	used[h] = what


for n, pts, _, d in wires:
	use(pts[0], f"wire {n}")
	use(pts[-1], f"wire {n}")
	union(node(pts[0]), node(pts[-1]))
at = {}		# pin -> node
for p, h in pins.items():
	use(h, p)
	at[p] = node(h)
for r, (a, b, _) in parts.items():
	use(a, r)
	use(b, r)
	at[r + ".1"], at[r + ".2"] = node(a), node(b)
for p, h, _ in leads:
	use(h, p)
	at["U2." + p] = node(h)
# connected inside the boards: all G and all 3V pins, both GND sides
for pre in ("U1.G@", "U1.3V@", "U2.GND@"):
	same = [p for p in at if p.startswith(pre)]
	for p in same[1:]:
		union(at[same[0]], at[p])
count = {}
for p in at:
	k = p.split("@")[0]
	count[k] = count.get(k, 0) + 1
got = {}
for p, nd in at.items():
	k = p.split("@")[0]
	got.setdefault(find(nd), set()).add(p if count[k] > 1 else k)
gotsets = {frozenset(s) for s in got.values()}
want = {frozenset(s) for s in EXPECT.values()} | {frozenset([p]) for p in NC}
if gotsets != want:
	for s in gotsets - want:
		print("unexpected net:", sorted(s), file=sys.stderr)
	for s in want - gotsets:
		print("missing net:", sorted(s), file=sys.stderr)
	fail("wiring does not match the nets")
for rail, pin in (("TM", "U1.G@j5"), ("BM", "U1.G@j5"), ("TP", "U1.3V@j4"),
		  ("BP", "U1.3V@j4")):
	for half in "LR":
		if find(rail + half) != find(at[pin]):
			fail(f"rail {rail}{half} not connected")


# ------------------------------------------------------- room under the boards
def samples(pts):
	pp = [pos(p) for p in pts]
	for (x1, y1), (x2, y2) in zip(pp, pp[1:]):
		k = int(max(abs(x2 - x1), abs(y2 - y1)) * 10) + 1
		for i in range(k + 1):
			yield x1 + (x2 - x1) * i / k, y1 + (y2 - y1) * i / k


def inside(q, b):
	return b[0] <= q[0] <= b[2] and b[1] <= q[1] <= b[3]


flat = [(n, list(samples(p)), p) for n, p, _, _ in wires]
for u, b in BODY.items():
	low = [(n, [q for q in s if inside(q, b)], p) for n, s, p in flat]
	for i, (n1, s1, _) in enumerate(low):
		for n2, s2, _ in low[i + 1:]:
			for q in s1:
				if any(abs(q[0] - r[0]) + abs(q[1] - r[1]) < .85
				       for r in s2):
					fail(f"wires {n1} and {n2} touch under {u} "
					     f"at {q}")
		for h, what in used.items():
			if what == f"wire {n1}" or not inside(pos(h), b):
				continue
			x, y = pos(h)
			if any(abs(q[0] - x) + abs(q[1] - y) < .85 for q in s1):
				fail(f"wire {n1} touches {what} in {h} under {u}")
for u, y, x0, x1 in HEADERS:
	for n, s, _ in flat:
		if any(abs(q[1] - y) < .5 and x0 - .3 < q[0] < x1 + .3 for q in s):
			fail(f"wire {n} runs through a header of {u}")

# ------------------------------------------------------------------ drawing
out = []
FONT = "font-family='DejaVu Sans, Arial, sans-serif'"


def e(s):
	out.append(s)


def X(x):
	return X0 + x * P


def Y(y):
	return Y0 + y * P


def text(x, y, s, size=12, anchor="start", color="#111", weight="normal"):
	s = s.replace("&", "&amp;").replace("<", "&lt;")
	e(f"<text x='{x:.1f}' y='{y:.1f}' font-size='{size}' text-anchor='{anchor}' "
	  f"fill='{color}' font-weight='{weight}' {FONT}>{s}</text>")


def path(pts, col, w=6.5):
	d = "M " + " L ".join(f"{X(x):.1f} {Y(y):.1f}" for x, y in map(pos, pts))
	for c, ww in ((("#777", w + 2),) if col == WHT else ()) + ((col, w),):
		e(f"<path d='{d}' fill='none' stroke='{c}' stroke-width='{ww}' "
		  f"stroke-linecap='round' stroke-linejoin='round'/>")
	for h in (pts[0], pts[-1]):
		x, y = pos(h)
		e(f"<circle cx='{X(x)}' cy='{Y(y)}' r='3.4' fill='#ddd' "
		  f"stroke='#333'/>")


def badge(x, y, n):
	e(f"<circle cx='{X(x):.1f}' cy='{Y(y):.1f}' r='8.5' fill='#fff' "
	  f"stroke='#333'/>")
	text(X(x), Y(y) + 3.8, str(n), 10, "middle", weight="bold")


e(f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{H}' "
  f"viewBox='0 0 {W} {H}'>")
e(f"<rect width='{W}' height='{H}' fill='white'/>")
text(40, 36, "cc-esp: CS5460A test setup, " + ("step 1: wires only, before the "
     "boards go in" if WIRES else "NodeMCU v3 and CS5460A on a full-size "
     "breadboard"), 20, weight="bold")
text(40, 58, "Seen from above, number 1 and USB on the left. If your board "
     "has j on top, read a–j as j–a: the positions count, not the letters.", 12, color="#444")
text(40, 96, "New breakout: first check that VD+ and VA+ are NOT connected on it. "
     "If they are, 5 V reaches the ESP8266.", 13, color=RED, weight="bold")
text(40, 76, "Both + rails carry 3.3 V, both − rails are GND. There is no 5 V "
     "rail: 5 V runs only through wire 5.", 12, color="#444")

# breadboard
e(f"<rect x='{X(-.2)}' y='{Y(-6)}' width='{61.4 * P}' height='{23 * P}' rx='8' "
  f"fill='#f3f1ea' stroke='#c9c4b5' stroke-width='2'/>")
e(f"<rect x='{X(-.2)}' y='{Y(5)}' width='{61.4 * P}' height='{P}' "
  f"fill='#e2ded2'/>")
for r, lab, col, dy in (("TM", "− GND", BLU, -.5), ("TP", "+ 3V3", RED, .5),
			("BM", "− GND", BLU, -.5), ("BP", "+ 3V3", RED, .5)):
	y = Y(RY[r])
	for a, b in ((.6, 29.6), (31.4, 60.4)):
		e(f"<line x1='{X(a)}' x2='{X(b)}' y1='{y + dy * P}' "
		  f"y2='{y + dy * P}' stroke='{col}' stroke-width='1.6'/>")
	text(X(-.5), y + 4, lab, 11, "end", col, "bold")
	for c in RAILCOLS:
		e(f"<rect x='{X(c) - 3}' y='{y - 3}' width='6' height='6' "
		  f"fill='#7d7768'/>")
for r in "abcdefghij":
	text(X(60.8), Y(RY[r]) + 4, r, 10, "middle", "#777")
	for c in range(1, NCOL + 1):
		e(f"<rect x='{X(c) - 3}' y='{Y(RY[r]) - 3}' width='6' height='6' "
		  f"fill='#7d7768'/>")
for c in [1] + list(range(5, NCOL + 1, 5)):
	for y in (-2.2, 13.6):
		text(X(c), Y(y) + 4, str(c), 10, "middle", "#777")

for n, pts, col, d in wires:
	path(pts, col)


# boards
def board(u, fill, title, sub):
	x0, y0, x1, y1 = BODY[u]
	op = 0 if WIRES else .38
	e(f"<rect x='{X(x0)}' y='{Y(y0)}' width='{(x1 - x0) * P}' "
	  f"height='{(y1 - y0) * P}' rx='7' fill='{fill}' fill-opacity='{op}' "
	  f"stroke='{fill}' stroke-width='2' "
	  f"stroke-dasharray='{'7 5' if WIRES else 'none'}'/>")
	return x0, y0, x1, y1


def pinrow(names, c0, y, lab):
	for i, s in enumerate(names):
		x = X(c0 + i)
		e(f"<rect x='{x - 5}' y='{Y(y) - 5}' width='10' height='10' "
		  f"fill='{'none' if WIRES else '#d4af37'}' stroke='#7a5f10' "
		  f"stroke-width='1.6'/>")
		w = 7.0 * len(s) + 3
		ly = Y(y) + lab
		if len(s) > 2:		# keep three-letter names apart
			sz = 8.5
			w = 5.9 * len(s) + 3
		else:
			sz = 10
		e(f"<rect x='{x - w / 2:.1f}' y='{ly - 9:.1f}' width='{w:.1f}' "
		  f"height='12' rx='2' fill='#fff' fill-opacity='.93'/>")
		text(x, ly, s, sz, "middle", weight="bold")


board("U1", "#16324a", "", "")
board("U2", "#1d1d1d", "", "")
pinrow(MCU_T, N, 0, -11)
pinrow(MCU_B, N, 11, 20)
pinrow(MOD_T, M, 3, -11)
pinrow(MOD_B, M, 10, 20)
if not WIRES:
	e(f"<rect x='{X(-1.1)}' y='{Y(4.1)}' width='{2.3 * P}' height='{2.8 * P}' "
	  f"rx='3' fill='#c8c8c8' stroke='#666'/>")
	text(X(.05), Y(5.7), "USB", 12, "middle", weight="bold")
	e(f"<rect x='{X(N + 9.7)}' y='{Y(2.7)}' width='{5.5 * P}' "
	  f"height='{5.6 * P}' rx='3' fill='#dfe3e6' fill-opacity='.35' "
	  f"stroke='#667'/>")
for s, t in (("U1", "NodeMCU v3"), ("U2", "CS5460A")):
	x0, y0, x1, y1 = BODY[s]
	cx = X(N + 4.5) if s == "U1" else X(M + 3.5)
	cy = Y(3.6) if s == "U1" else Y(9) - 4
	if s == "U2":
		cx, cy = X(M + 3.5), Y(y0) - 0
	if s == "U1":
		e(f"<rect x='{cx - 58}' y='{cy - 14}' width='116' height='19' rx='3' "
		  f"fill='#16324a'/>")
		text(cx, cy, t, 14, "middle", "#fff", "bold")
if not WIRES:
	# name of the module on its right side
	x = X(M + 9.4)
	e(f"<rect x='{X(M + 7.7)}' y='{Y(8.35)}' width='{2.25 * P}' height='19' "
	  f"rx='3' fill='#1d1d1d'/>")
	text(X(M + 8.83), Y(8.35) + 13, "CS5460A", 10.5, "middle", "#fff", "bold")

	# resistors
	for r, (a, b, lab) in parts.items():
		(x1, y1), (x2, y2) = pos(a), pos(b)
		e(f"<line x1='{X(x1)}' y1='{Y(y1)}' x2='{X(x2)}' y2='{Y(y2)}' "
		  f"stroke='#8a8a8a' stroke-width='3'/>")
		cx, cy = X((x1 + x2) / 2), Y((y1 + y2) / 2)
		w, h = (14, 40) if x1 == x2 else (46, 14)
		e(f"<rect x='{cx - w / 2}' y='{cy - h / 2}' width='{w}' "
		  f"height='{h}' rx='6' fill='#e8cf9b' stroke='#8a6d3b'/>")
		if x1 == x2:
			text(cx + 14, cy + 4, lab, 12, weight="bold")
		else:
			text(cx, cy - 12, lab, 12, "middle", weight="bold")
	# leads over the top
	for p, h, col in leads:
		(x1, y1), (x2, y2) = PAD[p], pos(h)
		e(f"<path d='M {X(x1)} {Y(y1)} L {X(x2)} {Y(y2)}' stroke='#fff' "
		  f"stroke-width='7'/>")
		e(f"<path d='M {X(x1)} {Y(y1)} L {X(x2)} {Y(y2)}' stroke='{col}' "
		  f"stroke-width='4' stroke-dasharray='9 3'/>")
		e(f"<circle cx='{X(x2)}' cy='{Y(y2)}' r='4.5' fill='{col}' "
		  f"stroke='#fff'/>")
	for p, (x, y) in PAD.items():
		e(f"<circle cx='{X(x)}' cy='{Y(y)}' r='9' fill='#ddd' "
		  f"stroke='#444' stroke-width='2'/>")
		ly = Y(y) - 14 if p.endswith("+") else Y(y) + 22
		e(f"<rect x='{X(x) - 17}' y='{ly - 10}' width='34' height='13' "
		  f"rx='2' fill='#fff' fill-opacity='.93'/>")
		text(X(x), ly, p.replace("-", "−"), 10.5, "middle", weight="bold")

# wire numbers, at a visible spot
SPOT = {1: (3, -2.4), 2: (2, -3), 3: (2, 13), 4: (3, 14.2), 5: (25.5, 2),
	6: (24.2, 5), 7: (25.6, 6), 8: (24.2, 7), 9: (25.6, 8), 10: (24.2, 9),
	11: (33, 14.2), 12: (25.6, 10), 13: (34, -2.9), 14: (35, -3.1),
	15: (39, -2.9), 16: (40, -3.1), 17: (39, 13.2), 18: (30.5, -5),
	19: (30.5, -4), 20: (30.5, 15), 21: (30.5, 16), 22: (28, -2.9),
	23: (51, -2.9)}
for n, *_ in wires:
	badge(*SPOT[n], n)

# list of wires
ty = Y(18.2)
text(40, ty, "Wires, in this order (solid wire, flat on the board)", 14,
     weight="bold")


def nice(h):
	r, c = split(h)
	return {"TM": "top −", "TP": "top +", "BM": "bottom −",
		"BP": "bottom +"}[r] + f" {c}" if len(r) == 2 else h


names = {RED: "red", ORA: "orange", BLK: "black", BLU: "blue", GRN: "green",
	 YEL: "yellow", PUR: "purple", WHT: "white", BRN: "brown"}
rows = 8
for i, (n, pts, col, d) in enumerate(wires):
	x, y = 40 + (i // rows) * 390, ty + 26 + (i % rows) * 21
	e(f"<line x1='{x + 26}' x2='{x + 50}' y1='{y - 4}' y2='{y - 4}' "
	  f"stroke='{'#777' if col == WHT else col}' stroke-width='7' "
	  f"stroke-linecap='round'/>")
	if col == WHT:
		e(f"<line x1='{x + 26}' x2='{x + 50}' y1='{y - 4}' y2='{y - 4}' "
		  f"stroke='#fff' stroke-width='5' stroke-linecap='round'/>")
	text(x + 16, y, str(n), 12, "end", weight="bold")
	a, b = nice(pts[0]), nice(pts[-1])
	if d == "rail bridge":
		b = b.split()[-1]
	text(x + 60, y, f"{a} → {b}", 12, weight="bold")
	text(x + 205, y, d, 12)
x, y = 40 + 3 * 390 - 0, ty
if W > x + 300:
	text(x, y, "After the boards are in", 14, weight="bold")
	for i, s in enumerate((
			"R1 1k: top + 47 → a47", "R2 10 Ω: b47 → b51",
			"VIN+ → b28,  VIN− → d28 (both GND)",
			"IIN+ → c47,  IIN− → c51",
			"This puts about +33 mV on the current input.",
			"Zero: IIN+ to d51.",
			"Reverse: swap c47 and c51.")):
		text(x, y + 26 + i * 21, s, 12)
notes = (
	"Under the NodeMCU nothing may cross: wires leave at the short ends only, "
	"because the plastic of the pin headers closes off the long sides. Wires 5–10 "
	"and 12 lie side by side, 6 and 7 in the centre groove.",
	"Wire 12 crosses over wire 11, outside the module. The outlines of the boards "
	"are estimates; the pin positions are what counts.",
)
for i, s in enumerate(notes):
	text(40, ty + 216 + i * 18, s, 12, color="#444")
e("</svg>")
print("\n".join(out))
