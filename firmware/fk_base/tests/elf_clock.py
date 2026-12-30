#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris (bk40-home)
"""The device build's own clock, run on a computer: the ELF's timer interrupt, then platform_poll.

  python3 elf_clock.py app/build/NAME.elf PI32V2_ISA

PI32V2_ISA: a checkout of github.com/tidelands/pi32v2-isa (its tools/llvm/sim.py runs the FM-1's code). Python 3.11 on,
or an older one with tomli. fm1-base's simulator does not build the app and main_fm1.c as one unit, so only this sees a
fault such as 30 Dec 2026's: the interrupt counted the app's fm1_ms, plat_ms() stood still, the timed screens froze."""
import struct, sys
try:
    import tomllib  # noqa: F401  (pi32v2-isa needs it)
except ImportError:
    import tomli
    sys.modules["tomllib"] = tomli
if len(sys.argv) != 3:
    sys.exit(__doc__)
sys.path.insert(0, sys.argv[2].rstrip("/") + "/tools/llvm")
from sim import CPU, RETURN  # noqa: E402

d = open(sys.argv[1], "rb").read()
shoff, shnum = struct.unpack_from("<I", d, 32)[0], struct.unpack_from("<H", d, 48)[0]
sec = [struct.unpack_from("<10I", d, shoff + 40 * i) for i in range(shnum)]
sym = {}
for s in sec:
    if s[1] == 2:
        st = sec[s[6]][4]
        for o in range(s[4], s[4] + s[5], 16):
            nm, v = struct.unpack_from("<II", d, o)
            sym.setdefault(d[st + nm:d.index(0, st + nm)].decode(), v)
missing = [n for n in ("fm1_timer5_irq", "platform_poll", "fm1_ms", "fkb_ms") if n not in sym]
if missing:
    sys.exit(f"FAIL: {', '.join(missing)} not in {sys.argv[1]}'s symbols (stripped, or inlined)")
cpu = CPU()
for s in sec:
    if s[1] == 1 and s[2] & 2 and s[5]:
        cpu.mem.write(s[3], d[s[4]:s[4] + s[5]])


def rd(name): return int.from_bytes(cpu.mem.read(sym[name], 4), "little")


def run(name):
    cpu.rets, cpu.pc, n = RETURN, sym[name], 0
    while cpu.pc != RETURN:
        cpu.step()
        n += 1
        if n > 2_000_000:
            sys.exit(f"FAIL: {name} does not return ({cpu.pc:#x})")


T4_CNT, TICKS_MS, t4, bad = 0x10804, 24000, 0, 0
last = None
for ms in range(1, 101):
    for _ in range(10):                          # 10 kHz, as the FM-1's TIMER5
        t4 += TICKS_MS // 10
        cpu.mem.write(T4_CNT, t4.to_bytes(4, "little"))
        run("fm1_timer5_irq")
    run("platform_poll")
    p, a = rd("fm1_ms"), rd("fkb_ms")            # the platform's, the app's
    if a != p or (last is not None and p != last + 1):
        bad += 1
    last = p
print(f"{'FAIL' if bad else 'ok'}: after 100 ms the platform's clock says {rd('fm1_ms')}, the app's {rd('fkb_ms')}")
sys.exit(bad != 0)
