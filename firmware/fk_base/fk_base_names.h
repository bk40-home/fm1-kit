/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kris (bk40-home) */
/* fk_base: the names that a Dinghy app and fm1-base both have. On the device the app is one compile unit with
 * fm1-base's own files (base/device/unity.c), and one of them, main_fm1.c with the timer interrupt and the main loop,
 * comes AFTER the app. So each name is renamed for the app here, and given back at the end of fk_base_app.c.
 *
 * A name added here MUST be added to fk_base_app.c's #undef list too (tests/run.sh checks the two lists). Without that
 * the platform's files change with it: on 30 Dec 2026 its interrupt counted our fm1_ms, and plat_ms() stood still.
 * No #pragma once: the app may include it again (the same #defines, no change). */
#define fm1_ms fkb_ms
#define fm1_in fkb_in
#define fm1_ticks fkb_ticks
#define fm1_enc_take fkb_enc_take
#define fm1_input_edges fkb_input_edges
#define fm1_led_key fkb_led_key
#define fm1_led_key_glow fkb_led_key_glow
#define app_sysex fkb_app_sysex                  /* (the app's own, static void; fm1-base's returns whether it took it) */
