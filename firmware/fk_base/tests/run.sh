#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris (bk40-home)
# fk_base's tests on a computer:
#   FM1_BASE=path     fm1-base, for its real plat.h and touch.h. Default: base/ of the firmware this kit is a submodule of
#   DINGHY="dir .."   Dinghy firmwares (their firmware/ folders): the saved records against each one's own platform.c.
#                     Default: that firmware's, if it has one
set -e
cd "$(dirname "$0")/.."
ROOT=../../../..
FM1_BASE=${FM1_BASE:-$ROOT/base}
[ -f "$FM1_BASE/include/plat.h" ] || { echo "fk_base tests: no fm1-base at $FM1_BASE (FM1_BASE=path)"; exit 1; }
[ -n "$DINGHY" ] || { [ -f "$ROOT/firmware/src/platform.c" ] && DINGHY=$ROOT/firmware; }
OUT=${OUT:-/tmp/fk_base_test}
mkdir -p "$OUT"
CC=${CC:-cc}
F="-std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -DSTORE_MAGIC=0x54534554u -DFM1B_XDATA2=1 -Itests -I$FM1_BASE/include -I$FM1_BASE/lib"

# every rename is given back
a=$(sed -n 's/^#define \([a-z0-9_]*\) fkb_.*/\1/p' fk_base_names.h | sort)
b=$(sed -n 's/^#undef \([a-z0-9_]*\)$/\1/p' fk_base_app.c | sort)
[ -n "$a" ] && [ "$a" = "$b" ] || { echo "FAIL: fk_base_names.h's #defines and fk_base_app.c's #undefs differ"; exit 1; }

$CC $F -o "$OUT/fk_base_test" tests/fk_base_test.c
"$OUT/fk_base_test"

# and the test does see one that is not: the fault of 30 Dec 2026
mkdir -p "$OUT/leak/tests"
cp fk_base.h fk_base_names.h "$OUT/leak/"
cp tests/fk_base_test.c "$OUT/leak/tests/"
grep -v '^#undef fm1_ms$' fk_base_app.c > "$OUT/leak/fk_base_app.c"
if $CC $F -w -o "$OUT/leak/t" "$OUT/leak/tests/fk_base_test.c" 2>/dev/null && "$OUT/leak/t" > /dev/null; then
    echo "FAIL: a leaked fm1_ms passes the test"; exit 1
fi
echo "a leaked name is caught: ok"

for d in $DINGHY; do
    awk '/^static uint32_t crc32\(/{on=1} on&&/^#if BOARD_SMK37/{exit} on' "$d/src/platform.c" > "$OUT/dinghy_cut.inc"
    grep -q slot_sec_save "$OUT/dinghy_cut.inc" || { echo "FAIL: $d/src/platform.c's storage not found"; exit 1; }
    $CC $F -w -I"$OUT" -I"$d/src" -I"$d/hal" -c -o "$OUT/dinghy_store.o" tests/dinghy_store.c
    $CC $F -DDINGHY_STORE -o "$OUT/fk_base_dinghy" tests/fk_base_test.c "$OUT/dinghy_store.o"
    echo "$d:"; "$OUT/fk_base_dinghy"
done
