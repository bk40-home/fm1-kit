/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris (bk40-home). The records' format after Dinghy's platform.c and store.h (GPL-3.0-only) */
/* fk_base: a Dinghy app on fm1-base. The names the app knows its platform by (Dinghy's platform.c), on fm1-base's
 * plat.h, so the app's own code stays one source for both. README.md: how to use it, and what differs.
 *
 * In the app's source, in place of platform.c (STORE_MAGIC defined before it). fk_base_app.c closes it.
 *
 *   keys, knobs, lights   fm1_in.notes / .buttons, fm1_input_edges, fm1_enc_take, fm1_led_key, fm1_led_key_glow
 *   time                  fm1_ms (new at each platform_poll), fm1_ticks (24 MHz)
 *   MIDI                  midi_get (1 USB, 2 TRS, 3 Bluetooth), midi_send, sysex_send; midi_rt_at, midi_rt_flush
 *   Bluetooth             fk_ble_enable, fk_ble_state       (fm1-kit fk_ble's)
 *   touch                 fk_touch_*                        (fm1-kit fk_touch's; app.h: APP_TOUCH)
 *   storage               settings_*, blob_*, blob_tail_*, slot_*, slot_sec_*, slot_peek: Dinghy's records at Dinghy's
 *                         places, so what one build saved the other reads
 * All of it main loop only, but midi_rt_at and midi_rt_flush (the render), fm1_ms and fm1_ticks (anywhere). */
#pragma once
#include <stdint.h>
#include "plat.h"                                /* (memcpy: fm1-base's libc.c, in the same unit) */
#ifdef APP_TOUCH
#include "touch.h"
#endif
#include "fk_base_names.h"

#define FK_BASE 1                                /* (this platform: an app's header that has store.h leaves it out then) */
#ifndef STORE_MAGIC
#error "fk_base.h: STORE_MAGIC (the app's own, as its Dinghy build has it) comes before the #include"
#endif
#define FKB_API static __attribute__((unused))   /* (an app may use only some of them) */
#define FKB_BARRIER() __asm__ volatile("" ::: "memory")

/* ---- the panel: Dinghy's ids (FM-1 only; the SMK-37 stays on Dinghy) */
#define BOARD_SMK37 0
enum { BTN_OCT_DOWN, BTN_OCT_UP, BTN_FX, BTN_SEL, BTN_ENV, BTN_LFO, BTN_EDIT, BTN_GLO, BTN_HOME, BTN_SAVE, BTN_ARP,
       BTN_SEQ, BTN_PLAY, BTN_REC, FKB_NBTN };
enum { ENC_SELECT, ENC_ALGORITHM, ENC_KNOB1, ENC_KNOB2, ENC_KNOB3, ENC_KNOB4, ENC_PRESETS, FKB_NENC };
#define FKB_NKEY 27u
#define KEY_LED(k) (14u + (k))
#ifndef FM1_TICKS_PER_US
#define FM1_TICKS_PER_US 24u
#endif
#ifndef HALF_FRAMES
#define HALF_FRAMES APP_BLOCK
#endif
#ifndef FS
#define FS 44100u
#endif
static const uint8_t fkb_btn[FKB_NBTN] = {B_OCTDN, B_OCTUP, B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP,
                                          B_SEQ, B_PLAY, B_REC};
static const uint8_t fkb_enc[FKB_NENC] = {EN_SELECT, EN_ALGO, EN_K1, EN_K2, EN_K3, EN_K4, EN_PRESET};
static struct { uint32_t notes, buttons; } fm1_in;
static volatile uint32_t fm1_ms;
static uint32_t fkb_prev, fkb_led_btn, fkb_led_keys, fkb_dim_btn, fkb_dim_keys;

FKB_API uint32_t fm1_ticks(void) { return plat_ticks24(); }
FKB_API int32_t fm1_enc_take(uint32_t e) { return e < FKB_NENC ? plat_enc(fkb_enc[e]) : 0; }
FKB_API uint32_t fm1_input_edges(uint32_t *released)
{
    const uint32_t b = fm1_in.buttons, pressed = b & ~fkb_prev;
    *released = fkb_prev & ~b;
    fkb_prev = b;
    return pressed;
}
static void fkb_led(uint32_t *btn, uint32_t *keys, uint32_t id, int on)   /* a button's id, or KEY_LED(k) */
{
    uint32_t *w = id < FKB_NBTN ? btn : keys, m;
    if (id >= KEY_LED(FKB_NKEY)) return;
    m = id < FKB_NBTN ? 1u << fkb_btn[id] : 1u << (id - KEY_LED(0u));
    if (on) *w |= m;
    else *w &= ~m;
}
FKB_API void fm1_led_key(uint32_t id, int on) { fkb_led(&fkb_led_btn, &fkb_led_keys, id, on); }
FKB_API void fm1_led_key_glow(uint32_t id, int on) { fkb_led(&fkb_dim_btn, &fkb_dim_keys, id, on); }

FKB_API void platform_poll(void)
{
    uint32_t b = plat_buttons(), i, o = 0;
    for (i = 0; i < FKB_NBTN; i++)
        if (b >> fkb_btn[i] & 1u) o |= 1u << i;
    fm1_in.buttons = o;
    fm1_in.notes = plat_keys();
    fm1_ms = plat_ms();
    plat_lights(fkb_led_btn, fkb_led_keys, fkb_dim_btn, fkb_dim_keys, 1);
}

/* ---- MIDI */
FKB_API int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)   /* 0 none, 1 USB, 2 the TRS jack, 3 Bluetooth */
{
    uint32_t pk;
    int port;
    while (plat_midi_in(&pk, &port)) {
        const uint32_t cin = pk & 0x0Fu, s = pk >> 8 & 0xFFu;
        /* from Bluetooth channel messages and F8 .. FF only, as fk_ble: a SysEx's packets are no messages */
        if (port == PORT_BLE && !(cin >= 0x8u && cin <= 0xEu ? s >> 4 == cin : cin == 0xFu && s >= 0xF8u)) continue;
        *st = (uint8_t)s;
        *d1 = (uint8_t)(pk >> 16);
        *d2 = (uint8_t)(pk >> 24);
        return port == PORT_TRS ? 2 : port == PORT_USB ? 1 : 3;
    }
    return 0;
}
FKB_API void midi_send(uint32_t st, uint32_t d1, uint32_t d2)   /* USB and Bluetooth */
{
    plat_midi_send((st >> 4) | st << 8 | (d1 & 0x7Fu) << 16 | (d2 & 0x7Fu) << 24, TO_USB | TO_BLE);
}
#ifdef APP_SYSEX
FKB_API int sysex_send(const uint8_t *frame, uint32_t n) { return plat_sysex_send(frame, n); }   /* F0 .. F7; 0 sent */
#endif

/* MIDI clock out, as Dinghy's (platform.c, 7 Nov): the render counts the F8s and says how many frames into its block
 * each falls; a block is made in one burst, so each gets a due time, and the 10 kHz tick (app_tick_fast, fk_base_app.c)
 * lets it go then, inside a render too. USB only. app.h: #define APP_TICK_FAST */
#ifdef APP_TICK_FAST
#define FKB_RTQ 8u
#ifdef PLAT_HOST                                 /* (fm1-base's simulator: its counter is the PC's own clock, not its simulated time) */
#define FKB_NOW() (plat_ms() * 1000u * FM1_TICKS_PER_US)
#else
#define FKB_NOW() plat_ticks24()
#endif
#define FKB_TICKS_PER_FRAME (FM1_TICKS_PER_US * 1000000u / FS)   /* 544: 0.04 % short over a block, inaudible */
static volatile uint32_t fkb_block_t0;           /* FKB_NOW when this block's render began */
static uint32_t fkb_rt_at[FKB_RTQ];
static uint8_t fkb_rt_b[FKB_RTQ];
static volatile uint32_t fkb_rt_w, fkb_rt_r, fkb_rt_drop;   /* w, drop: the render; r: the tick, which outranks it */
FKB_API void midi_rt_at(uint32_t frame, uint8_t b)
{
    const uint32_t w = fkb_rt_w;
    if (w - fkb_rt_r >= FKB_RTQ) return;
    fkb_rt_at[w % FKB_RTQ] = fkb_block_t0 + frame * FKB_TICKS_PER_FRAME;
    fkb_rt_b[w % FKB_RTQ] = b;
    FKB_BARRIER();                               /* the slot before the index */
    fkb_rt_w = w + 1u;
}
FKB_API void midi_rt_flush(void) { fkb_rt_drop = fkb_rt_w; }   /* what still waits is not sent (before a START) */
#endif

/* ---- Bluetooth MIDI: fm1-base's, by fk_ble's names. The start-up runs before the platform is up; what it asks for is
 * kept, and app.h's APP_BLE_AT_BOOT gives it to the platform: #define APP_BLE_AT_BOOT fk_base_ble_at_boot() */
#define FK_BLE 1
enum { FK_BLE_OFF, FK_BLE_ADV, FK_BLE_LINKED };
static uint8_t fkb_up, fkb_ble_want;
FKB_API void fk_ble_enable(int on)
{
    fkb_ble_want = on != 0;
    if (fkb_up) plat_ble_enable(on != 0);
}
FKB_API int fk_ble_state(void)
{
    const int s = plat_ble_state();
    if (s == BLE_OFF || s == BLE_FAILED) return FK_BLE_OFF;
    return plat_ble_connected() ? FK_BLE_LINKED : FK_BLE_ADV;
}

/* ---- velocity and pressure: fm1-base's lib/touch.c, by fk_touch's names (app.h: APP_TOUCH; without it velocity 100, no
 * pressure) */
#define FK_TOUCH_NKEYS FKB_NKEY
#define FK_TOUCH_ANALOG 0x000FFFFFu              /* keys 0..19 (F3..C5) have pressure */
#define FK_TOUCH_CURVE_MIN (-5)
#define FK_TOUCH_CURVE_MAX 5
#ifdef APP_TOUCH
#define FK_TOUCH 1
static uint8_t fkb_last_vel;
FKB_API void fk_touch_enable(int on) { touch_on(on); }
FKB_API int fk_touch_on(void) { return touch_is_on(); }
FKB_API void fk_touch_set(int curve, int sens) { touch_curve(curve); touch_sens(sens); }
FKB_API void fk_touch_poll(void) { if (touch_is_on()) touch_poll(); }
FKB_API uint32_t fk_touch_keys(void) { return touch_is_on() ? touch_keys() : fm1_in.notes; }
FKB_API uint32_t fk_touch_vel(uint32_t k)
{
    if (!touch_is_on() || k >= FK_TOUCH_NKEYS) return 100u;
    return fkb_last_vel = touch_vel(k);
}
FKB_API uint32_t fk_touch_pressure(uint32_t k) { return touch_is_on() && k < FK_TOUCH_NKEYS ? touch_pressure(k) : 0u; }
FKB_API uint32_t fk_touch_channel_pressure(void)   /* the hardest-pressed key */
{
    uint32_t k, p = 0;
    for (k = 0; k < FK_TOUCH_NKEYS; k++)
        if (FK_TOUCH_ANALOG >> k & 1u && fk_touch_pressure(k) > p) p = fk_touch_pressure(k);
    return p;
}
FKB_API uint32_t fk_touch_last_vel(void) { return fkb_last_vel; }
#else
#define FK_TOUCH 0
#define fk_touch_enable(on) ((void)(on))
#define fk_touch_on() 0
#define fk_touch_set(curve, sens) ((void)(curve), (void)(sens))
#define fk_touch_poll() ((void)0)
#define fk_touch_keys() ((uint32_t)fm1_in.notes)
#define fk_touch_vel(k) ((void)(k), 100u)
#define fk_touch_pressure(k) ((void)(k), 0u)
#define fk_touch_channel_pressure() 0u
#define fk_touch_last_vel() 0u
#endif

/* ---- storage: Dinghy's records ([magic][length][crc32] then the bytes) at its FM-1 places (store.h). Each load and
 * save: 0 done, else not. A load that fails leaves p as it was (Dinghy's slot_load did not) */
#if !FM1B_XDATA2
#error "fk_base.h: the settings' sector 0xFC000 needs fm1.toml xdata2 = true"
#endif
#define NBLOB 8u
#define NSLOT 8u
#define SLOT_SECT 4u
#define SETTINGS_AT 0x000FC000u
#define BLOBS_AT 0x000F4000u
#define SLOTS_AT 0x00097000u
#define FKB_SECT 0x1000u
#define FKB_HEAD 12u
#define SECTOR_MAX (FKB_SECT - FKB_HEAD)
#define SLOT_MAX (SLOT_SECT * FKB_SECT - FKB_HEAD)
#define SLOT_MAGIC 0x544F4C53u                   /* "SLOT": a whole slot */
#define SSEC_MAGIC 0x43455353u                   /* "SSEC": one sector of a slot on its own */
#define TAIL_MAGIC 0x4C494154u                   /* "TAIL": a small record behind a blob, in its sector */
#define BLOB_TAIL 116u
#define BLOB_TAIL_MAX (BLOB_TAIL - 8u)
#define BLOB_TAIL_ROOM (SECTOR_MAX - BLOB_TAIL)  /* the longest blob that leaves room for one */
#define BLOB_TAILS 1
_Static_assert(PLAT_DATA_LO <= SLOTS_AT, "fk_base: the app's slot (app_end) runs into the saved slots");
_Static_assert(SLOTS_AT + NSLOT * SLOT_SECT * FKB_SECT <= PLAT_DATA_HI && BLOBS_AT >= PLAT_XDATA1_LO &&
               BLOBS_AT + NBLOB * FKB_SECT <= PLAT_XDATA1_HI && SETTINGS_AT == PLAT_XDATA2_LO, "fk_base: outside the data windows");

static uint32_t fkb_crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return ~c;
}
static int fkb_load(uint32_t at, uint32_t max, uint32_t magic, void *p, uint32_t n)
{
    const uint8_t *s = n <= max ? plat_data(at) : 0;
    uint32_t h[3];
    if (!s) return -1;
    memcpy(h, s, sizeof h);
    if (h[0] != magic || h[1] != n || fkb_crc32(s + FKB_HEAD, n) != h[2]) return -1;
    memcpy(p, s + FKB_HEAD, n);
    return 0;
}
static int fkb_save(uint32_t at, uint32_t sectors, uint32_t magic, const void *p, uint32_t n)   /* p in RAM */
{
    uint32_t h[3] = {magic, n, 0}, k;
    if (n > sectors * FKB_SECT - FKB_HEAD) return -1;
    h[2] = fkb_crc32(p, n);
    for (k = 0; k < sectors; k++)
        if (plat_data_erase(at + k * FKB_SECT)) return -1;
    if (plat_data_write(at + FKB_HEAD, p, n)) return -1;
    return plat_data_write(at, h, sizeof h) ? -1 : 0;   /* the header last: a cut save stays invalid */
}
FKB_API int settings_load(void *p, uint32_t n) { return fkb_load(SETTINGS_AT, SECTOR_MAX, STORE_MAGIC, p, n); }
FKB_API int settings_save(const void *p, uint32_t n) { return fkb_save(SETTINGS_AT, 1u, STORE_MAGIC, p, n); }

#define FKB_BLOB(i) (BLOBS_AT + (i) * FKB_SECT)
FKB_API int blob_load(uint32_t i, void *p, uint32_t n) { return i < NBLOB ? fkb_load(FKB_BLOB(i), SECTOR_MAX, STORE_MAGIC, p, n) : -1; }
FKB_API int blob_save(uint32_t i, const void *p, uint32_t n) { return i < NBLOB ? fkb_save(FKB_BLOB(i), 1u, STORE_MAGIC, p, n) : -1; }
/* blob i's tail: saved after its blob (whose erase clears it), no erase of its own; refused where one is already */
#define FKB_TAIL(i) (FKB_BLOB(i) + FKB_SECT - BLOB_TAIL)
FKB_API int blob_tail_load(uint32_t i, void *p, uint32_t n)
{
    const uint8_t *s = i < NBLOB && n <= BLOB_TAIL_MAX ? plat_data(FKB_TAIL(i)) : 0;
    uint32_t h[2];
    if (!s) return -1;
    memcpy(h, s, sizeof h);
    if (h[0] != (TAIL_MAGIC ^ STORE_MAGIC) || fkb_crc32(s + sizeof h, n) != h[1]) return -1;
    memcpy(p, s + sizeof h, n);
    return 0;
}
FKB_API int blob_tail_save(uint32_t i, const void *p, uint32_t n)
{
    const uint8_t *s = i < NBLOB && n <= BLOB_TAIL_MAX ? plat_data(FKB_TAIL(i)) : 0;
    uint32_t h[2] = {TAIL_MAGIC ^ STORE_MAGIC, 0}, k;
    if (!s) return -1;
    for (k = 0; k < BLOB_TAIL; k++)
        if (s[k] != 0xFFu) return -1;
    h[1] = fkb_crc32(p, n);
    if (plat_data_write(FKB_TAIL(i) + sizeof h, p, n)) return -1;
    return plat_data_write(FKB_TAIL(i), h, sizeof h) ? -1 : 0;
}

#define FKB_SLOT(i) (SLOTS_AT + (i) * SLOT_SECT * FKB_SECT)
FKB_API int slot_load(uint32_t i, void *p, uint32_t n) { return i < NSLOT ? fkb_load(FKB_SLOT(i), SLOT_MAX, SLOT_MAGIC ^ STORE_MAGIC, p, n) : -1; }
FKB_API int slot_save(uint32_t i, const void *p, uint32_t n) { return i < NSLOT ? fkb_save(FKB_SLOT(i), SLOT_SECT, SLOT_MAGIC ^ STORE_MAGIC, p, n) : -1; }
/* n bytes at off of what slot i holds, a glance: no CRC check (what is used comes through slot_load) */
FKB_API int slot_peek(uint32_t i, uint32_t off, void *p, uint32_t n)
{
    const uint8_t *s = i < NSLOT ? plat_data(FKB_SLOT(i)) : 0;
    uint32_t h[2];
    if (!s) return -1;
    memcpy(h, s, sizeof h);
    if (h[0] != (SLOT_MAGIC ^ STORE_MAGIC) || h[1] > SLOT_MAX || off > h[1] || n > h[1] - off) return -1;
    memcpy(p, s + FKB_HEAD + off, n);
    return 0;
}
/* sector k of slot i on its own: one erase a save */
FKB_API int slot_sec_load(uint32_t i, uint32_t k, void *p, uint32_t n)
{
    return i < NSLOT && k < SLOT_SECT ? fkb_load(FKB_SLOT(i) + k * FKB_SECT, SECTOR_MAX, SSEC_MAGIC ^ STORE_MAGIC, p, n) : -1;
}
FKB_API int slot_sec_save(uint32_t i, uint32_t k, const void *p, uint32_t n)
{
    return i < NSLOT && k < SLOT_SECT ? fkb_save(FKB_SLOT(i) + k * FKB_SECT, 1u, SSEC_MAGIC ^ STORE_MAGIC, p, n) : -1;
}

/* ---- what the app supplies, as on Dinghy */
static void app_audio(int32_t *out, uint32_t n);   /* the render: n stereo frames, Q15, out is zero */
static void app_main(void);                        /* here one call: its start-up; each call after it: one pass */
