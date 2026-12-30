/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris (bk40-home) */
/* fk_base on a computer, against fm1-base's real plat.h and a stand-in for its device code. The file has the ORDER of
 * fm1-base's unit (base/device/unity.c): the platform's own names, then the app, then main_fm1.c's part, whose timer
 * counts fm1_ms. A rename that is not given back changes that part: the clock test below fails (the fault of 30 Dec).
 * With DINGHY_STORE (run.sh): the records against the code of a real Dinghy firmware's platform.c, both ways. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"

static int checks, failed;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

/* ================ 1. the platform, before the app (unity.c, plat_fm1.c) */
static volatile uint32_t fm1_ms;
static struct { uint32_t notes, buttons; } fm1_in;       /* felucca-bsp's: never what the app reads */
static uint32_t t4;
static uint32_t fm1_ticks(void) { return t4; }
static int32_t fm1_enc_take(uint32_t e) { return (int32_t)e + 100; }
static uint32_t fm1_input_edges(uint32_t *r) { *r = 7; return 7; }
static void fm1_led_key(uint32_t id, int on) { (void)id; (void)on; }

uint32_t plat_ms(void) { return fm1_ms; }
uint32_t plat_ticks24(void) { return t4; }
static uint32_t p_buttons, p_keys, l_b, l_k, l_db, l_dk;
static int32_t p_enc[NE];
uint32_t plat_buttons(void) { return p_buttons; }
uint32_t plat_keys(void) { return p_keys; }
int32_t plat_enc(int r) { int32_t v = p_enc[r]; p_enc[r] = 0; return v; }
void plat_lights(uint32_t b, uint32_t k, uint32_t db, uint32_t dk, int g) { l_b = b; l_k = k; l_db = db; l_dk = dk; (void)g; }
static uint32_t in_pk[16], in_n, in_r, out_pk, out_to, rt_n, rt_pk[16];
static int in_port[16];
int plat_midi_in(uint32_t *pk, int *port) { if (in_r == in_n) return 0; *pk = in_pk[in_r]; *port = in_port[in_r++]; return 1; }
void plat_midi_send(uint32_t pk, uint32_t to) { out_pk = pk; out_to = to; }
int plat_midi_rt(uint32_t pk) { rt_pk[rt_n++ % 16u] = pk; return 1; }
int plat_sysex_send(const uint8_t *f, uint32_t n) { return f[0] == 0xF0u && f[n - 1u] == 0xF7u ? 0 : -1; }
static int ble_st, ble_con, ble_calls;
int plat_ble_state(void) { return ble_st; }
int plat_ble_connected(void) { return ble_con; }
void plat_ble_enable(int on) { ble_st = on ? BLE_READY : BLE_OFF; ble_calls++; }
/* the flash: NOR (bits only clear), fm1-base's windows */
uint8_t flash[0x100000];
static int cut = -1;                                     /* writes left before the power goes */
const uint8_t *plat_data(uint32_t off) { return PLAT_DATA_OK(off, 1u) ? &flash[off] : 0; }
int plat_data_erase(uint32_t off)
{
    if ((off & 0xFFFu) || !PLAT_DATA_OK(off, 0x1000u)) return -1;
    memset(flash + off, 0xFF, 0x1000);
    return 0;
}
int plat_data_write(uint32_t off, const void *s, uint32_t n)
{
    uint32_t i;
    if (!PLAT_DATA_OK(off, n)) return -1;
    if (cut >= 0 && cut-- == 0) { cut = 0; return -1; }
    for (i = 0; i < n; i++) flash[off + i] &= ((const uint8_t *)s)[i];
    return 0;
}
static int t_on;                                         /* lib/touch.c's state calls */
void touch_on(int on) { t_on = on; }
int touch_is_on(void) { return t_on; }
void touch_curve(int c) { (void)c; }
void touch_sens(int s) { (void)s; }
void touch_poll(void) {}
uint32_t touch_keys(void) { return 5u; }
uint8_t touch_vel(uint32_t k) { return (uint8_t)(k + 1u); }
uint8_t touch_pressure(uint32_t k) { return (uint8_t)(k == 3u ? 90u : k == 25u ? 127u : 10u); }
enum { ANN_NOW = 1 };
static const char *said;
static void ann_say(const char *a, const char *b, int now) { said = now ? a : b; }

/* ================ 2. the app, as a firmware's app/app.c includes it */
#include "../fk_base_names.h"
static void app_idle(void);
static void app_sysex(const uint8_t *p, uint32_t n);
#include "../fk_base.h"
static uint32_t a_ms, a_passes, a_edge, a_rel, a_idle, a_started, a_redraw, a_panic, a_sx, a_ble;
static int32_t a_level = 1000;
static void app_idle(void) { a_idle++; }
static void app_sysex(const uint8_t *p, uint32_t n) { a_sx = p[0] | n << 8; }
static void app_audio(int32_t *o, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < 2u * n; i++) o[i] = i & 1u ? -a_level : a_level;
}
static void app_main(void)
{
    if (!a_started) { a_started = 1; fk_ble_enable((int)a_ble); return; }
    platform_poll();
    a_ms = fm1_ms;
    a_edge = fm1_input_edges(&a_rel);
    a_passes++;
}
#define FK_BASE_START() (a_started = 0)
#define FK_BASE_REDRAW() (a_redraw = 1)
#define FK_BASE_PANIC() (a_panic = 1)
#define FK_BASE_SYSEX_OURS(p, n) ((n) >= 3u && (p)[0] == 0x7Du && (p)[1] == 0x4Du && (p)[2] == 0x56u)
#include "../fk_base_app.c"

/* ================ 3. the platform, after the app (main_fm1.c) */
static void timer5_irq(void) { t4 += 24000u; fm1_ms++; fm1_in.notes = 0xAAu; }
static uint32_t main_platform_names(void) { uint32_t r; fm1_led_key(0, 1); return (uint32_t)fm1_enc_take(1) + fm1_input_edges(&r) + (fm1_ticks() == t4); }

/* ================ the checks */
static void t_clock(void)
{
    uint32_t i;
    fm1_ms = 0;
    app_init();
    CHECK(a_started == 1 && a_passes == 0);
    app_ui_init();
    CHECK(a_redraw == 1);
    for (i = 1; i <= 300u; i++) { timer5_irq(); if (i % 16u) app_input_only(); else app_frame(); CHECK(a_ms == i); }
    CHECK(plat_ms() == 300u && a_passes == 300u);
    CHECK(main_platform_names() == 101u + 7u + 1u);       /* the platform's own again, all of them */
}
static void t_panel(void)
{
    static const uint8_t B[14] = {B_OCTDN, B_OCTUP, B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC};
    static const uint8_t E[7] = {EN_SELECT, EN_ALGO, EN_K1, EN_K2, EN_K3, EN_K4, EN_PRESET};
    uint32_t i;
    p_buttons = 0; app_input_only();
    for (i = 0; i < 14u; i++) {
        p_buttons = 1u << B[i]; app_input_only(); CHECK(a_edge == 1u << i);
        app_input_only(); CHECK(a_edge == 0 && a_rel == 0);
        p_buttons = 0; app_input_only(); CHECK(a_rel == 1u << i);
        fkb_led_key(i, 1); fkb_led_key_glow(i, 1); platform_poll(); CHECK(l_b == 1u << B[i] && l_db == 1u << B[i] && !l_k);
        fkb_led_key(i, 0); fkb_led_key_glow(i, 0); platform_poll(); CHECK(!l_b && !l_db);
    }
    for (i = 0; i < 7u; i++) { p_enc[E[i]] = -3 - (int32_t)i; CHECK(fkb_enc_take(i) == -3 - (int32_t)i); CHECK(fkb_enc_take(i) == 0); }
    CHECK(fkb_enc_take(7) == 0);
    p_keys = 1u << 26 | 1u; platform_poll(); CHECK(fkb_in.notes == p_keys); CHECK(fk_touch_keys() == p_keys);
    fkb_led_key(KEY_LED(26), 1); fkb_led_key_glow(KEY_LED(0), 1); fkb_led_key(KEY_LED(27), 1); fkb_led_key(200, 1); platform_poll();
    CHECK(l_k == 1u << 26 && l_dk == 1u && !l_b && !l_db);
}
static void in(uint32_t pk, int port) { if (in_r == in_n) in_r = in_n = 0; in_pk[in_n] = pk; in_port[in_n++] = port; }
static void t_midi(void)
{
    uint8_t s, a, b;
    uint32_t i;
    CHECK(midi_get(&s, &a, &b) == 0);
    in(0x643C9009u, PORT_USB); CHECK(midi_get(&s, &a, &b) == 1 && s == 0x90 && a == 0x3C && b == 0x64);
    in(0x003C800Bu & ~0x3u, PORT_TRS); CHECK(midi_get(&s, &a, &b) == 2 && s == 0x80);
    in(0x01410004u | 0xF000u, PORT_BLE); in(0x0000F705u, PORT_BLE); in(0x40070B0Bu | 0xB000u, PORT_BLE); in(0x0000F80Fu, PORT_BLE);
    CHECK(midi_get(&s, &a, &b) == 3 && s >> 4 == 0xB); CHECK(midi_get(&s, &a, &b) == 3 && s == 0xF8); CHECK(midi_get(&s, &a, &b) == 0);
    midi_send(0x91u, 0x3C, 0x64); CHECK(out_pk == (0x9u | 0x91u << 8 | 0x3Cu << 16 | 0x64u << 24) && out_to == (TO_USB | TO_BLE));
    /* the clock: 2 bytes due in the block, out at their frames and not before */
    rt_n = 0; t4 = 0xFFFF0000u;                          /* (the counter wraps on the way) */
    { static int32_t o[512]; app_render(o, 256, 4096); }
    midi_rt_at(0, 0xFA); midi_rt_at(200, 0xF8);
    app_tick_fast(); CHECK(rt_n == 1 && rt_pk[0] == (0x0Fu | 0xFAu << 8));
    t4 += 200u * 544u - 1u; app_tick_fast(); CHECK(rt_n == 1);
    t4 += 1u; app_tick_fast(); CHECK(rt_n == 2 && rt_pk[1] == (0x0Fu | 0xF8u << 8));
    midi_rt_at(255, 0xF8); midi_rt_flush(); midi_rt_at(0, 0xFA); t4 += 300u * 544u; app_tick_fast();
    CHECK(rt_n == 3 && rt_pk[2] >> 8 == 0xFAu);           /* the old one dropped, START sent */
    for (i = 0; i < 20u; i++) midi_rt_at(0, 0xF8);
    rt_n = 0; t4 += 1000u * 544u; app_tick_fast(); CHECK(rt_n == 8);
}
static void t_sysex_ble_touch(void)
{
    const uint8_t ours[4] = {0x7D, 0x4D, 0x56, 1}, inq[4] = {0x7E, 0x7F, 6, 1}, upd[3] = {0, 0x59, 1}, rd[3] = {0x7D, 0x53, 0}, f[2] = {0xF0, 0xF7};
    a_sx = 0;
    CHECK(app_sysex(upd, 3) == 0 && app_sysex(inq, 4) == 0 && app_sysex(rd, 3) == 0 && app_sysex(ours, 2) == 0 && a_sx == 0);
    CHECK(app_sysex(ours, 4) == 1 && a_sx == (0x7Du | 4u << 8));
    CHECK(sysex_send(f, 2) == 0);
    /* Bluetooth: asked for in the start-up, given to the platform by APP_BLE_AT_BOOT, not called before it is up */
    ble_calls = 0; ble_st = BLE_OFF; a_ble = 1; app_init(); CHECK(ble_calls == 0 && fk_base_ble_at_boot() == 1);
    a_ble = 0; app_init(); CHECK(fk_base_ble_at_boot() == 0);
    app_ui_init(); CHECK(fk_ble_state() == FK_BLE_OFF);
    fk_ble_enable(1); CHECK(ble_calls == 1 && fk_ble_state() == FK_BLE_ADV);
    ble_con = 1; CHECK(fk_ble_state() == FK_BLE_LINKED);
    ble_st = BLE_FAILED; CHECK(fk_ble_state() == FK_BLE_OFF); ble_st = BLE_STARTING; ble_con = 0; CHECK(fk_ble_state() == FK_BLE_ADV);
    CHECK(fk_touch_vel(4) == 100 && fk_touch_pressure(3) == 0 && fk_touch_channel_pressure() == 0 && fk_touch_last_vel() == 0);
    fk_touch_enable(1); CHECK(fk_touch_on() && fk_touch_keys() == 5 && fk_touch_vel(4) == 5 && fk_touch_last_vel() == 5 && fk_touch_vel(27) == 100);
    CHECK(fk_touch_channel_pressure() == 90);             /* (key 25 has no converter: left out) */
    fk_touch_enable(0);
    app_blit_gap(); app_panic(); app_say("a", "b"); CHECK(a_idle == 1 && a_panic == 1 && !strcmp(said, "a"));
}
static void t_sound(void)
{
    static int32_t o[512];
    const int32_t *c;
    a_level = 1000; app_render(o, 256, 4096); CHECK(o[0] == 128000 && o[511] == -128000);
    app_render(o, 256, 2048); CHECK(o[0] == 64000);
    a_level = 40000; app_render(o, 256, 4096); CHECK(o[0] == 32767 * 128 && o[1] == -32767 * 128);
    c = app_usb_capture(o, 256); CHECK(c[0] == 32767 * 256 && c[511] == -32767 * 256);   /* 16-bit full scale, not over */
}
static uint8_t A[SLOT_MAX], R[SLOT_MAX];
static void fill(uint32_t seed) { uint32_t i; srand(seed); for (i = 0; i < sizeof A; i++) A[i] = (uint8_t)rand(); }
static int left_alone(void) { uint32_t i; for (i = 0; i < sizeof R; i++) if (R[i] != 0x5Au) return 0; return 1; }
static void t_store(void)
{
    uint32_t i, k;
    memset(flash, 0xFF, sizeof flash); fill(1); memset(R, 0x5A, sizeof R);
    CHECK(settings_load(R, 100) == -1 && slot_load(0, R, 100) == -1 && blob_tail_load(0, R, 8) == -1 && slot_peek(0, 0, R, 4) == -1 && left_alone());
    CHECK(settings_save(A, 100) == 0 && settings_load(R, 100) == 0 && !memcmp(A, R, 100));
    memset(R, 0x5A, sizeof R); CHECK(settings_load(R, 101) == -1 && left_alone());
    flash[SETTINGS_AT + 50] ^= 1; CHECK(settings_load(R, 100) == -1 && left_alone());   /* a bit gone: refused, p kept */
    CHECK(settings_save(A, SECTOR_MAX) == 0 && settings_save(A, SECTOR_MAX + 1u) == -1);
    for (i = 0; i < NBLOB; i++) CHECK(blob_save(i, A + i, BLOB_TAIL_ROOM) == 0 && blob_tail_save(i, A + 64 + i, BLOB_TAIL_MAX) == 0);
    for (i = 0; i < NBLOB; i++) CHECK(blob_load(i, R, BLOB_TAIL_ROOM) == 0 && !memcmp(R, A + i, BLOB_TAIL_ROOM) && blob_tail_load(i, R, BLOB_TAIL_MAX) == 0 && !memcmp(R, A + 64 + i, BLOB_TAIL_MAX));
    CHECK(blob_tail_save(0, A, 8) == -1);                 /* one is there: only the blob's erase clears it */
    CHECK(blob_save(0, A, SECTOR_MAX) == 0 && blob_tail_save(0, A, 8) == -1 && blob_load(0, R, SECTOR_MAX) == 0);
    CHECK(blob_save(NBLOB, A, 8) == -1 && blob_load(NBLOB, R, 8) == -1 && blob_tail_save(NBLOB, A, 8) == -1 && blob_tail_save(1, A, BLOB_TAIL_MAX + 1u) == -1);
    for (i = 0; i < NSLOT; i++) CHECK(slot_save(i, A + i, SLOT_MAX - 8u) == 0);
    for (i = 0; i < NSLOT; i++) CHECK(slot_load(i, R, SLOT_MAX - 8u) == 0 && !memcmp(R, A + i, SLOT_MAX - 8u));
    CHECK(slot_peek(2, 5000, R, 16) == 0 && !memcmp(R, A + 5002, 16) && slot_peek(2, SLOT_MAX - 8u, R, 1) == -1);
    CHECK(slot_save(NSLOT, A, 8) == -1 && slot_save(0, A, SLOT_MAX + 1u) == -1);
    for (k = 0; k < SLOT_SECT; k++) CHECK(slot_sec_save(3, k, A + k, 4000) == 0);
    for (k = 0; k < SLOT_SECT; k++) CHECK(slot_sec_load(3, k, R, 4000) == 0 && !memcmp(R, A + k, 4000));
    CHECK(slot_load(3, R, SLOT_MAX - 8u) == -1 && slot_load(2, R, SLOT_MAX - 8u) == 0 && slot_load(4, R, SLOT_MAX - 8u) == 0);
    CHECK(slot_sec_save(3, SLOT_SECT, A, 8) == -1);
    CHECK(settings_load(R, SECTOR_MAX) == 0);             /* the settings next door untouched by all of it */
    cut = 1; CHECK(settings_save(A, 200) != 0); cut = -1; CHECK(settings_load(R, 200) == -1);   /* the power went before the header */
}
#ifdef DINGHY_STORE
int d_op(int op, uint32_t i, uint32_t k, void *p, uint32_t n);   /* dinghy_store.c: a Dinghy platform.c's own code */
extern int d_tails;
static int b_op(int op, uint32_t i, uint32_t k, void *p, uint32_t n)
{
    switch (op) {
    case 0: return settings_save(p, n); case 1: return settings_load(p, n);
    case 2: return blob_save(i, p, n); case 3: return blob_load(i, p, n);
    case 4: return slot_save(i, p, n); case 5: return slot_load(i, p, n);
    case 6: return slot_sec_save(i, k, p, n); case 7: return slot_sec_load(i, k, p, n);
    case 8: return blob_tail_save(i, p, n); default: return blob_tail_load(i, p, n);
    }
}
static void t_dinghy(void)
{
    static uint8_t img[2][sizeof flash];
    uint32_t r, w, op;
    for (r = 0; r < 60u; r++) {
        const uint32_t i = r % 8u, k = r % 4u;
        for (op = 0; op < (d_tails ? 10u : 8u); op += 2u) {
            const uint32_t max = op == 4u ? SLOT_MAX : op == 8u ? BLOB_TAIL_MAX : op == 2u ? BLOB_TAIL_ROOM : SECTOR_MAX, n = 1u + (uint32_t)rand() % max;
            if (op == 8u) for (w = 0; w < 2u; w++) memset(img[w] + BLOBS_AT + i * 0x1000u + 0x1000u - BLOB_TAIL, 0xFF, BLOB_TAIL);
            fill(r * 16u + op);
            for (w = 0; w < 2u; w++) {                    /* w writes, the other reads */
                memcpy(flash, img[w], sizeof flash);
                CHECK((w ? d_op : b_op)((int)op, i, k, A, n) == 0);
                memset(R, 0, sizeof R);
                CHECK((w ? b_op : d_op)((int)op + 1, i, k, R, n) == 0 && !memcmp(R, A, n));
                memcpy(img[w], flash, sizeof flash);
            }
            CHECK(!memcmp(img[0], img[1], sizeof flash));   /* and the flash the same, byte for byte */
        }
    }
    printf("records: as Dinghy's platform.c, both ways%s\n", d_tails ? ", tails too" : " (that firmware has no tails)");
}
#endif
int main(void)
{
    t_clock(); t_panel(); t_midi(); t_sysex_ble_touch(); t_sound(); t_store();
#ifdef DINGHY_STORE
    memset(flash, 0xFF, sizeof flash); t_dinghy();
#endif
    printf("fk_base: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
