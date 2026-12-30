# fk_base: a Dinghy app on fm1-base

A drop-in module that puts a firmware written for Dinghy (M-Vsynth2, JT-80x0) on
[fm1-base](https://github.com/tidelands/fm1-base). The app keeps its one source and its Dinghy build. In the fm1-base
build this module takes the place of `platform.c` and gives the app the same names on fm1-base's `plat.h`.

GPL-3.0-only. Written against fm1-base `7bc43d4`. fm1-base is beta: run the tests again with each new pin.
FM-1 only: the SMK-37 builds stay on Dinghy.

## Files

| File | What |
|---|---|
| `fk_base_names.h` | The names that the app and fm1-base both have, renamed for the app |
| `fk_base.h` | Keys, knobs, lights, time, MIDI, clock out, Bluetooth, touch, saved data |
| `fk_base_app.c` | What fm1-base calls (`app_render`, `app_frame` ..), and the end of the renames |
| `tests/` | `run.sh` on a computer, `elf_clock.py` on the device build |

## Using it

`app/app.c`, whole:

```c
#define MY_FM1BASE 1                              /* the app's own switch */
#include "../third_party/fm1-kit/firmware/fk_base/fk_base_names.h"   /* first */
#include "../firmware/src/myapp.c"
#define FK_BASE_START() (app_started = 0)         /* app_main's start-up runs again; the second core, if used */
#define FK_BASE_REDRAW() (need_full = 1)          /* the platform cleared the screen: draw all of it */
#define FK_BASE_PANIC() my_all_notes_off()
#define FK_BASE_SYSEX_OURS(p, n) ((n) >= 3u && (p)[0] == 0x7Du && (p)[1] == 0x4Du && (p)[2] == 0x56u)
#include "../third_party/fm1-kit/firmware/fk_base/fk_base_app.c"     /* LAST: never leave it out or move it up */
```

In the app's source, under that switch:

1. `#include ".../fk_base.h"` in place of `platform.c`, after `STORE_MAGIC`.
2. `app_main` is **one pass a call**. Its state is static, its start-up runs once, and it returns. It never loops.
3. A header that includes the app's own `store.h`: `#ifndef FK_BASE` round that line.

`app/app.h`:

| Line | For |
|---|---|
| `#define APP_BLOCK 256u` | The render's block, as Dinghy's |
| `#define APP_CANVAS_PX (240u * 64u)` | Dinghy's canvas: 30 KB, not 67 |
| `#define APP_TOUCH` | `fk_touch_*` |
| `#define APP_BLIT_GAP` | MIDI read during a redraw (`app_idle`, Dinghy's `LCD_IDLE`) |
| `#define APP_USB_CAPTURE` | The USB recording at Dinghy's level |
| `#define APP_TICK_FAST` | `midi_rt_at`, `midi_rt_flush` (clock out) |
| `#define APP_SYSEX` | The app's SysEx, `sysex_send` |
| `#define APP_BLE_AT_BOOT fk_base_ble_at_boot()` | Bluetooth at power-on as the app's settings ask |
| `#define APP_STORE_MAP {0xDC000u, 0xDE000u}` | fm1-base's own two objects, clear of the app's saved data |

`fm1.toml`: `xdata2 = true` (the settings' sector), `ble_stack = "own"`, `ram_layout = "packed"`.

## Saved data

Dinghy's records at Dinghy's addresses, so a bank saved by one build is read by the other, both ways. `tests/run.sh`
checks this byte for byte against the firmware's own `platform.c`.

## What differs from Dinghy

- `fm1_ms` is new at each `platform_poll`, not in between. A wait loop on it never ends.
- A load that fails always leaves the buffer as it was. Dinghy's `slot_load` could leave rubbish.
- `FK_BLE_OFF` also when the radio failed to start.
- Clock out goes to a computer on USB only. While the FM-1 is a USB **host** fm1-base drops it.
- The computer's audio through the FM-1 follows MASTER, and is about 6 dB louder against the synth.

## Tests

```sh
firmware/fk_base/tests/run.sh                    # in a firmware that has base/ and firmware/src/platform.c
FM1_BASE=../fm1-base DINGHY="../M-vance/firmware" firmware/fk_base/tests/run.sh
python3 firmware/fk_base/tests/elf_clock.py app/build/mvsynth2.elf ../pi32v2-isa   # after a device build
```

**Run `elf_clock.py` on every device build that changes `fk_base` or the fm1-base pin.** On 30 Dec 2026 the renames
leaked into fm1-base's timer interrupt. The app's clock stood at 0 and the timed screens froze, and the simulator did
not show it, because it does not build the app and the interrupt as one unit.
