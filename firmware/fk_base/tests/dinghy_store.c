/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris (bk40-home) */
/* A Dinghy firmware's own storage code, cut out of its platform.c by run.sh (dinghy_cut.inc), on the test's flash */
#include <stdint.h>
#include <string.h>
#define BOARD_SMK37 0
#define STORE_MAGIC 0x54534554u
#include "store.h"
extern uint8_t flash[];
static int flash_ok = 1;
static void fm1_wdt_feed(void) {}
static int st_read(uint32_t off, void *d, uint32_t n) { memcpy(d, flash + off, n); return 0; }
static int fl_erase4k(uint32_t off, uint32_t *took) { *took = 0; memset(flash + off, 0xFF, 0x1000); return 0; }
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n) { while (n--) flash[off++] &= *s++; return 0; }
#include "dinghy_cut.inc"
#ifdef BLOB_TAIL
int d_tails = 1;
#else
int d_tails = 0;
static int blob_tail_save(uint32_t i, const void *p, uint32_t n) { (void)i; (void)p; (void)n; return -1; }
static int blob_tail_load(uint32_t i, void *p, uint32_t n) { (void)i; (void)p; (void)n; return -1; }
#endif
int d_op(int op, uint32_t i, uint32_t k, void *p, uint32_t n)
{
    switch (op) {
    case 0: return settings_save(p, n); case 1: return settings_load(p, n);
    case 2: return blob_save(i, p, n); case 3: return blob_load(i, p, n);
    case 4: return slot_save(i, p, n); case 5: return slot_load(i, p, n);
    case 6: return slot_sec_save(i, k, p, n); case 7: return slot_sec_load(i, k, p, n);
    case 8: return blob_tail_save(i, p, n); default: return blob_tail_load(i, p, n);
    }
}
