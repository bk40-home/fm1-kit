/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris (bk40-home) */
/* fk_base's end: what fm1-base calls (plat.h, "the app"), given to a Dinghy app. The LAST line of the firmware's
 * app/app.c, after the app's source: it also gives fm1-base its own names back (fk_base_names.h). Left out, the build
 * does not link (no app_render).
 *
 * Before it, the firmware's app.c may define:
 *   FK_BASE_START()          at a start, before app_main's start-up: the app's "started" flag cleared, the second core
 *   FK_BASE_REDRAW()         the platform is up: draw the whole screen at the next pass
 *   FK_BASE_PANIC()          all sound off
 *   FK_BASE_IDLE()           between two strips of a redraw (app.h: APP_BLIT_GAP). Default: app_idle(), as Dinghy's LCD_IDLE
 *   FK_BASE_SYSEX_OURS(p, n) needed with APP_SYSEX: is the frame (the bytes between F0 and F7) the app's? Say so for its
 *                            own only: a frame taken here never reaches the updater, and an install would stop */
#undef fm1_ms
#undef fm1_in
#undef fm1_ticks
#undef fm1_enc_take
#undef fm1_input_edges
#undef fm1_led_key
#undef fm1_led_key_glow
#undef app_sysex

#ifndef FK_BASE_START
#define FK_BASE_START() ((void)0)
#endif
#ifndef FK_BASE_REDRAW
#define FK_BASE_REDRAW() ((void)0)
#endif
#ifndef FK_BASE_PANIC
#define FK_BASE_PANIC() ((void)0)
#endif
#ifndef FK_BASE_IDLE
#define FK_BASE_IDLE() app_idle()
#endif

void app_init(void)                              /* before the audio: the app's start-up, its settings loaded */
{
    fkb_up = 0;
    fkb_prev = fkb_led_btn = fkb_led_keys = fkb_dim_btn = fkb_dim_keys = 0;
#ifdef APP_TICK_FAST
    fkb_rt_drop = fkb_rt_w;
#endif
    FK_BASE_START();
    platform_poll();
    app_main();
}
int fk_base_ble_at_boot(void) { return fkb_ble_want; }
void app_ui_init(void)
{
    fkb_up = 1;
    FK_BASE_REDRAW();
}
void app_frame(void) { app_main(); }
void app_input_only(void) { app_main(); }        /* (Dinghy's loop ran free: every pass is one of the app's) */
void app_panic(void) { FK_BASE_PANIC(); }
void app_say(const char *a, const char *b) { ann_say(a, b, ANN_NOW); }
#ifdef APP_BLIT_GAP
void app_blit_gap(void) { FK_BASE_IDLE(); }
#endif

#ifdef APP_SYSEX
#ifndef FK_BASE_SYSEX_OURS
#error "fk_base_app.c: APP_SYSEX needs FK_BASE_SYSEX_OURS(p, n), the app's own frames and no others"
#endif
int app_sysex(const uint8_t *p, uint32_t n)
{
    if (!(FK_BASE_SYSEX_OURS(p, n))) return 0;
    fkb_app_sysex(p, n);
    return 1;
}
#endif

#ifdef APP_TICK_FAST
void app_tick_fast(void)                         /* 10 kHz, inside a render too: the clock's bytes that are due */
{
    const uint32_t t = FKB_NOW();
    uint32_t r = fkb_rt_r;
    while (r != fkb_rt_w && (int32_t)(t - fkb_rt_at[r % FKB_RTQ]) >= 0) {
        if ((int32_t)(r - fkb_rt_drop) >= 0) (void)plat_midi_rt(0x0Fu | (uint32_t)fkb_rt_b[r % FKB_RTQ] << 8);
        r++;
    }
    fkb_rt_r = r;
}
#endif

/* the app makes Q15. Dinghy sends that to the speaker at Q15 << 7 and to USB as it is; fm1-base takes 24 bits for both,
 * so the speaker's are x 128 here and the recording's (app.h: APP_USB_CAPTURE) twice those: both levels as on Dinghy */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
#ifdef APP_TICK_FAST
    fkb_block_t0 = FKB_NOW();
#endif
    for (i = 0; i < 2u * n; i++) lr[i] = 0;
    app_audio(lr, n);
    for (i = 0; i < 2u * n; i++) {
        const int32_t v = (lr[i] * (int32_t)master_q12) >> 12;
        lr[i] = (v > 32767 ? 32767 : v < -32767 ? -32767 : v) * 128;
    }
}
#ifdef APP_USB_CAPTURE
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n)
{
    static int32_t cap[2u * APP_BLOCK] PLAT_POOL;
    uint32_t i;
    for (i = 0; i < 2u * n; i++) cap[i] = lr[i] * 2;
    return cap;
}
#endif
